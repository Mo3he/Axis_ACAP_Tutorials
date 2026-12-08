#include "gauge_reader.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <opencv2/imgproc.hpp>
#include <syslog.h>

static constexpr int STEADY_SECONDS = 2;
// The needle is looked for between these parts of the radius: outside the
// hub in the middle, and inside the numbers and marks at the edge.
static constexpr double RAY_FROM = 0.25;
static constexpr double RAY_TO   = 0.65;
static constexpr int RAY_POINTS  = 30;
// At least this part of the ray must be dark to count as the needle.
static constexpr double MIN_DARK = 0.7;

struct Gauge {
    cv::Point2d center, min, max;  // in pixels
    bool clockwise;
    double min_value, max_value, alarm_above;
};

// "50,50" (percent) to a point in pixels.
static cv::Point2d parse_point(const std::string& text, int width, int height) {
    double x = 50, y = 50;
    std::sscanf(text.c_str(), "%lf,%lf", &x, &y);
    return cv::Point2d(x * width / 100, y * height / 100);
}

static double parse_number(const std::string& text, double fallback) {
    char* end    = nullptr;
    double value = g_ascii_strtod(text.c_str(), &end);
    return end && end != text.c_str() ? value : fallback;
}

static Gauge read_gauge_settings(const Settings& s, int width, int height) {
    return Gauge{parse_point(s.text("Gauge_Center", "50,50"), width, height),
                 parse_point(s.text("Gauge_Min", "35,70"), width, height),
                 parse_point(s.text("Gauge_Max", "65,70"), width, height),
                 s.text("Gauge_Clockwise", "yes") == "yes",
                 parse_number(s.text("Gauge_MinValue", "0"), 0),
                 parse_number(s.text("Gauge_MaxValue", "100"), 100),
                 parse_number(s.text("Gauge_AlarmAbove", "80"), 80)};
}

// The direction from `from` to `to`, in degrees: 0 is right, 90 is down
// (the picture's y grows downwards), so the angle grows clockwise.
static double angle_of(cv::Point2d from, cv::Point2d to) {
    return std::atan2(to.y - from.y, to.x - from.x) * 180 / CV_PI;
}

// Find the needle, as in lesson 3. Returns how far along the scale it
// points, from 0 (the Min mark) to 1 (the Max mark), or -1 if no needle was
// found. `dark_part` tells how much of the best ray was dark.
static double find_needle(const cv::Mat& gray, const Gauge& s, double* dark_part) {
    double radius = (cv::norm(s.min - s.center) + cv::norm(s.max - s.center)) / 2;
    *dark_part    = 0;
    if (radius < 10) {
        return -1;
    }

    // 1. Cut out the gauge, and smooth it a little against noise.
    cv::Rect box(s.center.x - radius, s.center.y - radius, 2 * radius + 1, 2 * radius + 1);
    box &= cv::Rect(0, 0, gray.cols, gray.rows);
    if (box.width < 3 || box.height < 3) {
        return -1;  // the gauge is outside the picture
    }
    cv::Mat gauge;
    cv::GaussianBlur(gray(box), gauge, cv::Size(5, 5), 0);

    // 2. Mark the dark parts: a pixel becomes white (255) when it is darker
    //    than the pixels around it, which keeps working when the light changes.
    int block = std::max(11, static_cast<int>(radius / 2) | 1);
    cv::Mat dark;
    cv::adaptiveThreshold(gauge, dark, 255, cv::ADAPTIVE_THRESH_MEAN_C, cv::THRESH_BINARY_INV, block, 10);

    // 3. Walk from the Min mark to the Max mark, half a degree at a time, and
    //    count the dark points on a ray from the center. The needle is the
    //    ray that is dark nearly all the way.
    cv::Point2d center = s.center - cv::Point2d(box.x, box.y);
    double start       = angle_of(s.center, s.min);
    double direction   = s.clockwise ? 1 : -1;
    double sweep       = std::fmod(direction * (angle_of(s.center, s.max) - start) + 720, 360);
    if (sweep < 1) {
        sweep = 360;
    }
    int best          = 0;
    double first_best = 0, last_best = 0;
    bool in_best_run  = false;
    for (double t = -10; t <= sweep + 10; t += 0.5) {  // 10 degrees past both ends too
        double a  = (start + direction * t) * CV_PI / 180;
        int count = 0;
        for (int i = 0; i < RAY_POINTS; i++) {
            double r = radius * (RAY_FROM + (RAY_TO - RAY_FROM) * i / (RAY_POINTS - 1));
            int x    = cvRound(center.x + r * std::cos(a));
            int y    = cvRound(center.y + r * std::sin(a));
            if (x >= 0 && y >= 0 && x < dark.cols && y < dark.rows && dark.at<uchar>(y, x)) {
                count++;
            }
        }
        // A wide needle gives several best rays side by side: use the middle.
        if (count > best) {
            best        = count;
            first_best  = last_best = t;
            in_best_run = true;
        } else if (count == best && in_best_run) {
            last_best = t;
        } else {
            in_best_run = false;
        }
    }
    *dark_part = static_cast<double>(best) / RAY_POINTS;
    if (*dark_part < MIN_DARK) {
        return -1;
    }
    return std::clamp((first_best + last_best) / 2 / sweep, 0.0, 1.0);
}

GaugeReader::GaugeReader(App& app, std::string instance) : app_(app), instance_(std::move(instance)) {}

void GaugeReader::analyze(const Frame& frame, const Settings& settings) {
    Gauge gauge = read_gauge_settings(settings, frame.width, frame.height);
    // The gauge needs no color: the Y plane is the gray image.
    cv::Mat gray(frame.height, frame.width, CV_8UC1, const_cast<uint8_t*>(frame.data), frame.pitch);
    double dark_part = 0;
    double fraction  = find_needle(gray, gauge, &dark_part);
    if (fraction < 0) {
        syslog(LOG_INFO, "No needle found (best ray %.0f%% dark): check the three points", dark_part * 100);
    } else {
        value_ = gauge.min_value + fraction * (gauge.max_value - gauge.min_value);
        syslog(LOG_INFO, "Needle at %.1f%% of the scale: value %.2f (alarm above %g)", fraction * 100, value_,
               gauge.alarm_above);
        app_.post(Observation{instance_, "value", "Gauge", std::round(value_ * 100) / 100, ""});

        // Follow the answer once it has lasted STEADY_SECONDS.
        bool above = value_ > gauge.alarm_above;
        steady_    = above == above_ ? 0 : steady_ + 1;
        if (steady_ >= STEADY_SECONDS) {
            above_  = above;
            steady_ = 0;
            report_state(false);
            syslog(LOG_INFO, "The gauge is %s %g (%.2f)", above_ ? "above" : "back below", gauge.alarm_above,
                   value_);
            return;
        }
    }
    if (!announced_) {
        announced_ = true;
        report_state(true);
    }
}

void GaugeReader::finish() {
    if (above_) {
        above_ = false;
        report_state(false);
    }
}

void GaugeReader::report_state(bool initial) {
    char value[32];
    std::snprintf(value, sizeof(value), "%.2f", value_);
    app_.post(StateChange{instance_, "above", "Gauge above limit", above_, initial, {{"value", value}}});
}
