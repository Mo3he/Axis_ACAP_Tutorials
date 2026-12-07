#include "color_match.h"

#include <cmath>
#include <cstdio>
#include <opencv2/imgproc.hpp>
#include <syslog.h>

// A new answer must last this many seconds before the state follows it, so a
// hand waved past the area doesn't switch it off and on again.
static constexpr int STEADY_SECONDS = 2;

// "40,40,20,20" (percent) to a rectangle in pixels, inside the picture.
static cv::Rect parse_area(const std::string& text, int width, int height) {
    double x = 40, y = 40, w = 20, h = 20;
    if (std::sscanf(text.c_str(), "%lf,%lf,%lf,%lf", &x, &y, &w, &h) != 4) {
        x = y = 40;
        w = h = 20;
    }
    cv::Rect area(x * width / 100, y * height / 100, w * width / 100, h * height / 100);
    area &= cv::Rect(0, 0, width, height);  // & keeps the part inside the picture
    if (area.width < 2 || area.height < 2) {
        area = cv::Rect(width / 2 - 10, height / 2 - 10, 20, 20);
    }
    return area;
}

static std::optional<cv::Scalar> parse_color(const std::string& text) {
    unsigned r = 0, g = 0, b = 0;
    if (std::sscanf(text.c_str(), "#%02x%02x%02x", &r, &g, &b) != 3) {
        return std::nullopt;
    }
    return cv::Scalar(b, g, r);  // OpenCV keeps colors as blue, green, red
}

static std::string to_hex(const cv::Scalar& bgr) {
    char hex[8];
    std::snprintf(hex, sizeof(hex), "#%02x%02x%02x", static_cast<int>(bgr[2]),
                  static_cast<int>(bgr[1]), static_cast<int>(bgr[0]));
    return hex;
}

ColorMatch::ColorMatch(App& app, std::string instance)
    : app_(app), instance_(std::move(instance)) {}

void ColorMatch::analyze(const Frame& frame, const Settings& settings) {
    // 1. The area's average color. Only the area is turned into color. Its
    //    corners are made even (& ~1), because each U, V pair covers 2x2 pixels.
    cv::Rect a = parse_area(settings.text("Color_Area", "40,40,20,20"), frame.width, frame.height);
    a          = cv::Rect(a.x & ~1, a.y & ~1, a.width & ~1, a.height & ~1);
    uint8_t* data = const_cast<uint8_t*>(frame.data);  // cv::Mat wants non-const; we only read
    cv::Mat gray(frame.height, frame.width, CV_8UC1, data, frame.pitch);
    cv::Mat uv(frame.height / 2, frame.width / 2, CV_8UC2,
               data + static_cast<size_t>(frame.pitch) * frame.height, frame.pitch);
    cv::Mat area_bgr;
    cv::cvtColorTwoPlane(gray(a), uv(cv::Rect(a.x / 2, a.y / 2, a.width / 2, a.height / 2)),
                         area_bgr, cv::COLOR_YUV2BGR_NV12);
    cv::Scalar seen = cv::mean(area_bgr);
    for (int i = 0; i < 3; i++) {
        seen[i] = std::round(seen[i]);  // whole numbers, as in #rrggbb
    }
    std::string seen_hex = to_hex(seen);

    // 2. The target: the setting, or, when it's empty, learn this color and
    //    save it as the setting. Until the saved setting comes back, use the
    //    learned color.
    std::optional<cv::Scalar> target = parse_color(settings.text("Color_Color"));
    if (target) {
        learned_.reset();
    } else {
        if (!learned_) {
            learned_ = seen;
            app_.set_param("Color_Color", seen_hex);
            syslog(LOG_INFO, "Learned the target color %s", seen_hex.c_str());
        }
        target = learned_;
    }

    // 3. Compare: the biggest difference of blue, green and red.
    int tolerance  = settings.number("Color_Tolerance", 30, 1, 255);
    int difference = 0;
    for (int i = 0; i < 3; i++) {
        difference = std::max(difference, static_cast<int>(std::fabs(seen[i] - (*target)[i])));
    }
    bool match = difference <= tolerance;
    app_.post(Observation{instance_, "seen_color", "Seen color", seen_hex, ""});
    app_.post(Observation{instance_, "difference", "Difference", static_cast<double>(difference),
                          ""});

    // 4. Follow the answer once it has lasted STEADY_SECONDS. Report the
    //    starting state once, on the first frame.
    steady_ = match == matching_ ? 0 : steady_ + 1;
    if (steady_ >= STEADY_SECONDS) {
        matching_ = match;
        steady_   = 0;
        report_state(false, seen_hex);
        syslog(LOG_INFO, "The color %s (%s, difference %d)",
               matching_ ? "matches" : "no longer matches", seen_hex.c_str(), difference);
    } else if (!announced_) {
        announced_ = true;
        report_state(true, seen_hex);
    }
}

void ColorMatch::finish() {
    if (matching_) {
        matching_ = false;
        report_state(false, "");
    }
}

void ColorMatch::report_state(bool initial, const std::string& seen) {
    app_.post(StateChange{instance_, "match", "Color matches", matching_, initial,
                          {{"seen_color", seen}}});
}
