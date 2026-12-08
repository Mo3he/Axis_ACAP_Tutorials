#include "area_change.h"

#include <cstdio>
#include <cstring>
#include <opencv2/imgproc.hpp>
#include <syslog.h>

static constexpr int STEADY_SECONDS = 2;
// A pixel counts as different when its brightness differs this much.
static constexpr int PIXEL_DIFFERENCE = 30;

// "30,30,40,40" (percent) to a rectangle in pixels, as in the color check.
static cv::Rect parse_area(const std::string& text, int width, int height) {
    double x = 30, y = 30, w = 40, h = 40;
    if (std::sscanf(text.c_str(), "%lf,%lf,%lf,%lf", &x, &y, &w, &h) != 4) {
        x = y = 30;
        w = h = 40;
    }
    cv::Rect area(x * width / 100, y * height / 100, w * width / 100, h * height / 100);
    area &= cv::Rect(0, 0, width, height);
    if (area.width < 2 || area.height < 2) {
        area = cv::Rect(width / 2 - 10, height / 2 - 10, 20, 20);
    }
    return area;
}

AreaChange::AreaChange(App& app, std::string instance) : app_(app), instance_(std::move(instance)) {}

void AreaChange::analyze(const Frame& frame, const Settings& settings) {
    // 1. The reference is the whole gray picture, so the area can move later
    //    without a new one. It's kept as raw bytes, named after the view and
    //    the size: another view needs its own reference.
    if (reference_.empty()) {
        reference_.create(frame.height, frame.width, CV_8UC1);
        char name[64];
        std::snprintf(name, sizeof(name), "reference-%s-%dx%d.gray",
                      settings.text("Video_Camera", "1").c_str(), frame.width, frame.height);
        reference_file_ = app_.storage(name);
        gchar* contents = nullptr;
        gsize size      = 0;
        if (g_file_get_contents(reference_file_.c_str(), &contents, &size, nullptr) &&
            size == reference_.total()) {
            std::memcpy(reference_.data, contents, size);
            syslog(LOG_INFO, "Loaded the reference");
        } else {
            reference_.release();
            syslog(LOG_INFO, "No reference yet");
        }
        g_free(contents);
    }

    // 2. Smooth the gray picture, so camera noise doesn't count as a change.
    cv::Mat gray(frame.height, frame.width, CV_8UC1, const_cast<uint8_t*>(frame.data), frame.pitch);
    cv::Mat now;
    cv::GaussianBlur(gray, now, cv::Size(5, 5), 0);

    // 3. Take a new reference when asked, or when there is none.
    bool asked = settings.text("Change_NewReference", "no") == "yes";
    if (asked || reference_.empty()) {
        now.copyTo(reference_);
        GError* error = nullptr;
        if (!g_file_set_contents(reference_file_.c_str(), reinterpret_cast<const gchar*>(reference_.data),
                                 reference_.total(), &error)) {
            syslog(LOG_WARNING, "Could not save %s: %s", reference_file_.c_str(), error->message);
            g_error_free(error);
        }
        if (asked) {
            app_.set_param("Change_NewReference", "no");
        }
        syslog(LOG_INFO, "Saved this view as the reference");
    }

    // 4. Compare inside the area: the difference of each pixel, then white
    //    (255) where it's more than PIXEL_DIFFERENCE, and count.
    cv::Rect area  = parse_area(settings.text("Change_Area", "30,30,40,40"), frame.width, frame.height);
    int min_change = settings.number("Change_MinChange", 20, 1, 100);
    cv::Mat difference, different;
    cv::absdiff(now(area), reference_(area), difference);
    cv::threshold(difference, different, PIXEL_DIFFERENCE, 255, cv::THRESH_BINARY);
    percent_ = 100 * cv::countNonZero(different) / area.area();
    syslog(LOG_INFO, "%d%% of the area differs from the reference (state at %d%%)", percent_, min_change);
    app_.post(Observation{instance_, "percent", "Area changed by", static_cast<double>(percent_), "%"});

    // 5. Follow the answer once it has lasted STEADY_SECONDS.
    bool changed = percent_ >= min_change;
    steady_      = changed == changed_ ? 0 : steady_ + 1;
    if (steady_ >= STEADY_SECONDS) {
        changed_ = changed;
        steady_  = 0;
        report_state(false);
        syslog(LOG_INFO, "The area %s", changed_ ? "changed" : "is back to normal");
    } else if (!announced_) {
        announced_ = true;
        report_state(true);
    }
}

void AreaChange::finish() {
    if (changed_) {
        changed_ = false;
        report_state(false);
    }
}

void AreaChange::report_state(bool initial) {
    app_.post(StateChange{instance_, "changed", "Area changed", changed_, initial,
                          {{"percent", std::to_string(percent_)}}});
}
