#include "stack_light.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <glib.h>
#include <opencv2/imgproc.hpp>
#include <sstream>
#include <syslog.h>

static constexpr auto WINDOW      = std::chrono::seconds(4);  // what it decides from: enough for a slow blink
static constexpr auto MIN_SPAN    = std::chrono::milliseconds(3500);
static constexpr auto RECENT      = std::chrono::seconds(1);
static constexpr auto OBSERVE_EVERY = std::chrono::seconds(1);

static std::vector<std::string> split(const std::string& s, char separator) {
    std::vector<std::string> parts;
    std::stringstream stream(s);
    std::string part;
    while (std::getline(stream, part, separator)) {
        parts.push_back(part);
    }
    return parts;
}

// The brightness and hue of a lamp's box. Only the box is turned into color.
static void measure(const cv::Mat& gray, const cv::Mat& uv, cv::Rect box, double* brightness, double* hue,
                    double* saturation, bool* clipped) {
    box.x &= ~1;  // even corners: each U, V pair covers 2x2 pixels
    box.y &= ~1;
    box.width &= ~1;
    box.height &= ~1;
    cv::Mat bgr;
    cv::cvtColorTwoPlane(gray(box), uv(cv::Rect(box.x / 2, box.y / 2, box.width / 2, box.height / 2)), bgr,
                         cv::COLOR_YUV2BGR_NV12);
    cv::Scalar mean = cv::mean(bgr);
    *brightness     = std::max({mean[0], mean[1], mean[2]});

    // Pixels too bright for the camera: when two of a pixel's channels reach
    // the top, a red lamp looks yellow there, and any lamp white. One alone
    // keeps the hue. The color is taken from the other pixels; with most of
    // the lamp clipped, it can't be told.
    std::vector<cv::Mat> channels;
    cv::split(bgr, channels);
    cv::Mat high     = (channels[0] >= 250) / 255 + (channels[1] >= 250) / 255 + (channels[2] >= 250) / 255;
    cv::Mat fine     = high < 2;  // 255 where the pixel isn't clipped
    *clipped         = cv::countNonZero(fine) < static_cast<int>(bgr.total()) / 2;
    cv::Scalar color = cv::countNonZero(fine) ? cv::mean(bgr, fine) : mean;

    // The color as hue, saturation and value; OpenCV gives the hue in degrees
    // for a picture of floats.
    cv::Mat3f pixel(1, 1, cv::Vec3f(color[0] / 255, color[1] / 255, color[2] / 255));
    cv::Mat3f hsv;
    cv::cvtColor(pixel, hsv, cv::COLOR_BGR2HSV);
    *hue        = hsv(0, 0)[0];
    *saturation = hsv(0, 0)[1];  // 0 is gray, 1 a pure color
}

// The lamp that is clearly brightest in one frame, or -1: none stands out,
// so all are off.
static int lit_lamp(const std::vector<double>& brightness, double min_contrast, double* contrast) {
    *contrast = 0;
    if (brightness.size() < 2) {
        return -1;
    }
    size_t best = std::max_element(brightness.begin(), brightness.end()) - brightness.begin();
    double next = 0;
    for (size_t i = 0; i < brightness.size(); i++) {
        if (i != best) {
            next = std::max(next, brightness[i]);
        }
    }
    *contrast = brightness[best] / std::max(next, 1.0);
    return *contrast >= min_contrast ? static_cast<int>(best) : -1;
}

// The hues a lamp of this name may have, as a camera sees it, in degrees; a
// range that goes past 360 starts again at 0. Wide on purpose: a bright red
// lamp looks orange to a camera, and the exposure moves it more. The check is
// for a clearly wrong color, such as boxes in the wrong order, not a shade.
struct HueRange {
    const char* name;
    double from, to;
};
static const HueRange HUES[] = {
    {"red", 330, 400},  {"orange", 15, 60}, {"amber", 25, 70}, {"yellow", 40, 80},
    {"green", 75, 170}, {"blue", 180, 260}, {"white", 0, 360},  // white has no hue to check
};

// Does the lamp's color fit its name? Names the app doesn't know always fit.
static bool color_fits(const std::string& name, double hue) {
    for (const HueRange& range : HUES) {
        if (name == range.name) {
            return (hue >= range.from && hue <= range.to) || (hue + 360 >= range.from && hue + 360 <= range.to);
        }
    }
    return true;
}

StackLight::StackLight(App& app, std::string instance) : app_(app), instance_(std::move(instance)) {}

void StackLight::analyze(const Frame& frame, const Settings& settings) {
    // 1. The settings: the lamps' boxes (in percent), their names, the contrast.
    std::vector<cv::Rect2d> boxes;
    for (const std::string& text : split(settings.text("Light_Lamps", "45,15,10,18;45,38,10,18;45,61,10,18"), ';')) {
        double l, t, w, h;
        if (std::sscanf(text.c_str(), "%lf,%lf,%lf,%lf", &l, &t, &w, &h) == 4 && std::isfinite(l) &&
            std::isfinite(t) && std::isfinite(w) && std::isfinite(h)) {
            // In percent: anything else, such as 1e12, would overflow the box.
            auto percent = [](double v) { return std::clamp(v, 0.0, 100.0); };
            boxes.emplace_back(percent(l), percent(t), percent(w), percent(h));
        }
    }
    if (boxes.size() > MAX_LAMPS) {
        if (!too_many_) {
            too_many_ = true;
            syslog(LOG_WARNING, "Light_Lamps has %zu boxes: only the first %d are used", boxes.size(), MAX_LAMPS);
        }
        boxes.resize(MAX_LAMPS);
    } else {
        too_many_ = false;
    }
    if (boxes.size() < 2) {
        if (!few_) {
            few_ = true;
            syslog(LOG_WARNING, "Light_Lamps needs at least two boxes to tell which lamp is lit");
        }
    } else {
        few_ = false;
    }
    // A name for every lamp the states know, not only for every box:
    // report() goes through all of them.
    std::vector<std::string> names = split(settings.text("Light_Names", "red,amber,green"), ',');
    for (std::string& name : names) {
        name.erase(0, name.find_first_not_of(" \t"));  // "red, amber": the name is "amber", not " amber"
        name.erase(name.find_last_not_of(" \t") + 1);
    }
    for (size_t i = names.size(); i < static_cast<size_t>(MAX_LAMPS); i++) {
        names.push_back("lamp " + std::to_string(i + 1));
    }
    double min_contrast = std::max(1.05, g_ascii_strtod(settings.text("Light_MinContrast", "1.5").c_str(), nullptr));

    // 2. What this frame shows. Frames from before a change of the number of
    //    lamps no longer fit.
    uint8_t* data = const_cast<uint8_t*>(frame.data);  // cv::Mat wants non-const; we only read
    cv::Mat gray(frame.height, frame.width, CV_8UC1, data, frame.pitch);
    cv::Mat uv(frame.height / 2, frame.width / 2, CV_8UC2, data + static_cast<size_t>(frame.pitch) * frame.height,
               frame.pitch);
    Sample sample;
    sample.at = frame.at;
    double most_color = 0;
    const cv::Rect picture(0, 0, frame.width, frame.height);
    for (const cv::Rect2d& percent : boxes) {
        cv::Rect box(cvRound(percent.x * frame.width / 100), cvRound(percent.y * frame.height / 100),
                     cvRound(percent.width * frame.width / 100), cvRound(percent.height * frame.height / 100));
        box &= picture;  // keep it inside the picture
        double brightness = 0, hue = 0, saturation = 0;
        bool clipped = false;
        if (box.width >= 2 && box.height >= 2) {
            measure(gray, uv, box, &brightness, &hue, &saturation, &clipped);
        }
        most_color = std::max(most_color, saturation);
        sample.brightness.push_back(brightness);
        sample.hue.push_back(hue);
        sample.clipped.push_back(clipped);
    }
    sample.gray = most_color < 0.05;
    if (!history_.empty() && history_.back().brightness.size() != sample.brightness.size()) {
        history_.clear();
        if (decided_.lamp >= static_cast<int>(boxes.size())) {
            decided_.lamp = -1;  // its box is gone
        }
    }
    history_.push_back(std::move(sample));
    while (history_.back().at - history_.front().at > WINDOW) {
        history_.pop_front();
    }

    // 3. Decide, and tell what changed.
    if (!decide(names, min_contrast)) {
        return;
    }
    std::string said = std::string(decided_.lamp >= 0 ? names[decided_.lamp] : "off") +
                       (decided_.lamp >= 0 ? (decided_.blinking ? ", blinking" : ", steady") : "");
    if (said != last_said_) {
        last_said_ = said;
        syslog(LOG_INFO, "Stack light: %s", said.c_str());
    }
    report(names, !announced_);
    announced_ = true;
}

// From the last 4 seconds of frames: which lamp, steady or blinking. Returns
// false until there are enough frames. When the frames disagree, the earlier
// decision stands.
bool StackLight::decide(const std::vector<std::string>& names, double min_contrast) {
    if (history_.back().at - history_.front().at < MIN_SPAN) {
        return false;
    }
    std::vector<int> lit;
    std::vector<int> times_lit(history_.back().brightness.size(), 0);
    double contrast = 0;
    for (const Sample& s : history_) {
        lit.push_back(lit_lamp(s.brightness, min_contrast, &contrast));
        if (lit.back() >= 0) {
            times_lit[lit.back()]++;
        }
    }
    int changes = 0;
    for (size_t i = 1; i < lit.size(); i++) {
        changes += lit[i] != lit[i - 1];
    }
    int lamps_seen = 0, seen = -1;
    for (size_t i = 0; i < times_lit.size(); i++) {
        if (times_lit[i] > 0) {
            lamps_seen++;
            seen = static_cast<int>(i);
        }
    }
    // The last second: all the same?
    bool recent_same = true;
    for (size_t i = 0; i < lit.size(); i++) {
        if (history_.back().at - history_[i].at <= RECENT) {
            recent_same = recent_same && lit[i] == lit.back();
        }
    }

    Decision d;
    if (lamps_seen == 1 && changes >= 2) {
        d.lamp     = seen;  // on, off, on: one lamp, blinking
        d.blinking = true;
    } else if (recent_same) {
        d.lamp = lit.back();  // steady for a second: a lamp, or off
    } else {
        return true;  // changing, or unclear: keep what was decided
    }

    // The color check. Only from frames where the lamp is lit but not
    // clipped (see measure()), and only from the best-lit of those, within
    // 80% of their best contrast: a frame that catches a blinking lamp half
    // on has a washed-out color. With no such frame, the app can't tell, so
    // it doesn't say the color is wrong.
    if (d.lamp >= 0) {
        std::vector<std::pair<double, double>> seen_frames;  // contrast and hue
        double best = 0;
        for (size_t i = 0; i < lit.size(); i++) {
            if (lit[i] == d.lamp) {
                double c = 0;
                lit_lamp(history_[i].brightness, min_contrast, &c);
                d.contrast = std::max(d.contrast, c);
                if (!history_[i].clipped[d.lamp]) {
                    seen_frames.emplace_back(c, history_[i].hue[d.lamp]);
                    best = std::max(best, c);
                }
            }
        }
        double x = 0, y = 0;
        for (const auto& [c, hue] : seen_frames) {
            if (c >= 0.8 * best) {
                x += std::cos(hue * CV_PI / 180);  // hue goes round, so average it as an angle
                y += std::sin(hue * CV_PI / 180);
            }
        }
        double hue = std::fmod(std::atan2(y, x) * 180 / CV_PI + 360, 360);
        d.color_ok = seen_frames.empty() || color_fits(names[d.lamp], hue);
        if (!d.color_ok && decided_.color_ok) {
            syslog(LOG_WARNING, "The %s lamp looks the wrong color (hue %.0f degrees): check the lamp boxes",
                   names[d.lamp].c_str(), hue);
        }
    }

    // In black and white, the lamps look much alike and their colors are
    // gone: whatever it decides, it can't vouch for it.
    d.gray = std::all_of(history_.begin(), history_.end(), [](const Sample& s) { return s.gray; });
    if (d.gray) {
        d.color_ok = true;  // not wrong: unknown
        if (!decided_.gray) {
            syslog(LOG_WARNING, "The picture has no color: is the camera in night mode? The values are uncertain");
        }
    }
    decided_ = d;
    return true;
}

void StackLight::report(const std::vector<std::string>& names, bool initial) {
    const Decision& d = decided_;
    std::string lamp  = d.lamp >= 0 ? names[d.lamp] : "off";

    // The readings: when the lamp changes, and otherwise once a second.
    Clock::time_point now = Clock::now();
    if (initial || lamp != last_lamp_ || now - last_observed_ >= OBSERVE_EVERY) {
        last_observed_ = now;
        last_lamp_    = lamp;
        app_.post(Observation{instance_, "lamp", "Lit lamp", lamp, ""});
        app_.post(Observation{instance_, "contrast", "Contrast", std::round(d.contrast * 10) / 10, ""});
    }

    // The states: a lamp's state is on while it is the lit one. It says again
    // when its blinking or its name changes while it is on.
    for (int i = 0; i < MAX_LAMPS; i++) {
        int on = d.lamp == i;
        if (on == lamp_on_[i] && !(on && (d.blinking != lamp_blinking_[i] || names[i] != lamp_name_[i]))) {
            continue;
        }
        lamp_on_[i]       = on;
        lamp_blinking_[i] = d.blinking;
        lamp_name_[i]     = names[i];
        static const char* const LABELS[] = {"Top lamp lit", "Middle lamp lit", "Bottom lamp lit"};
        std::string label = names[i].empty() ? LABELS[i] : names[i] + " lit";
        app_.post(StateChange{instance_, "lamp" + std::to_string(i + 1), label, on == 1, initial,
                              {{"name", names[i]}, {"blinking", d.blinking && on ? "yes" : "no"}}});
    }
    int blinking = d.blinking;
    if (blinking != blinking_on_) {
        blinking_on_ = blinking;
        app_.post(StateChange{instance_, "blinking", "Lamp blinking", d.blinking, initial, {}});
    }
}

void StackLight::finish() {
    for (int i = 0; i < MAX_LAMPS; i++) {
        if (lamp_on_[i] == 1) {
            lamp_on_[i] = 0;
            app_.post(StateChange{instance_, "lamp" + std::to_string(i + 1), lamp_name_[i] + " lit", false, false,
                                  {{"name", lamp_name_[i]}, {"blinking", "no"}}});
        }
    }
    if (blinking_on_ == 1) {
        blinking_on_ = 0;
        app_.post(StateChange{instance_, "blinking", "Lamp blinking", false, false, {}});
    }
}
