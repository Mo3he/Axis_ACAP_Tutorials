#include "picture_measure.h"

#include <cmath>
#include <cstdio>
#include <opencv2/imgproc.hpp>
#include <syslog.h>

static constexpr int STEADY_SECONDS = 2;

PictureMeasure::PictureMeasure(App& app, std::string instance) : app_(app), instance_(std::move(instance)) {}

void PictureMeasure::analyze(const Frame& frame, const Settings& settings) {
    // 1. Wrap the frame in cv::Mat images, as in lesson 1: nothing is copied.
    //    Y is the gray picture; UV holds the color, half as wide and high.
    uint8_t* data = const_cast<uint8_t*>(frame.data);
    cv::Mat gray(frame.height, frame.width, CV_8UC1, data, frame.pitch);
    cv::Mat uv(frame.height / 2, frame.width / 2, CV_8UC2, data + static_cast<size_t>(frame.pitch) * frame.height,
               frame.pitch);

    // 2. Measure: the average brightness, the average color of a 40x40 square
    //    in the middle (only that square is turned into color), and the part
    //    of the picture Canny marks as edges.
    brightness_ = std::round(cv::mean(gray)[0]);
    cv::Rect middle((frame.width / 2 - 20) & ~1, (frame.height / 2 - 20) & ~1, 40, 40);
    cv::Mat middle_bgr;
    cv::cvtColorTwoPlane(gray(middle), uv(cv::Rect(middle.x / 2, middle.y / 2, 20, 20)), middle_bgr,
                         cv::COLOR_YUV2BGR_NV12);
    cv::Scalar color = cv::mean(middle_bgr);
    char hex[8];
    std::snprintf(hex, sizeof(hex), "#%02x%02x%02x", static_cast<int>(std::round(color[2])),
                  static_cast<int>(std::round(color[1])), static_cast<int>(std::round(color[0])));
    cv::Mat edges;
    cv::Canny(gray, edges, 50, 150);
    double edge_percent = std::round(1000.0 * cv::countNonZero(edges) / (frame.width * frame.height)) / 10;

    syslog(LOG_INFO, "brightness %3.0f   center %s   edges %4.1f%%", brightness_, hex, edge_percent);
    app_.post(Observation{instance_, "brightness", "Brightness", brightness_, ""});
    app_.post(Observation{instance_, "center_color", "Center color", std::string(hex), ""});
    app_.post(Observation{instance_, "edges", "Edges", edge_percent, "%"});

    // 3. Dark or not, once the answer has lasted STEADY_SECONDS.
    bool dark = brightness_ < settings.number("Measure_DarkBelow", 40, 0, 255);
    steady_   = dark == dark_ ? 0 : steady_ + 1;
    if (steady_ >= STEADY_SECONDS) {
        dark_   = dark;
        steady_ = 0;
        report_state(false);
        syslog(LOG_INFO, "The picture is %s", dark_ ? "dark" : "no longer dark");
    } else if (!announced_) {
        announced_ = true;
        report_state(true);
    }
}

void PictureMeasure::finish() {
    if (dark_) {
        dark_ = false;
        report_state(false);
    }
}

void PictureMeasure::report_state(bool initial) {
    app_.post(StateChange{instance_, "dark", "Picture is dark", dark_, initial,
                          {{"brightness", std::to_string(static_cast<int>(brightness_))}}});
}
