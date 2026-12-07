// Color match (from the OpenCV track, lesson 2): is an area's average color
// within Tolerance of a target color?
//
// Settings (prefix Color_):
//   Area       left,top,width,height of the area, in percent of the picture
//   Color      the target color as #rrggbb; empty means "learn it now"
//   Tolerance  how far each of red, green and blue may be from the target
//
// Reports: the readings "seen_color" and "difference", and the state
// "match", which follows a new answer only once it has lasted two seconds.
#pragma once

#include <opencv2/core.hpp>
#include <optional>
#include <string>

#include "pipeline.h"

class ColorMatch final : public Analyzer {
public:
    ColorMatch(App& app, std::string instance);

    std::chrono::milliseconds interval() const override { return std::chrono::seconds(1); }
    void analyze(const Frame& frame, const Settings& settings) override;
    void finish() override;

private:
    void report_state(bool initial, const std::string& seen);

    App& app_;
    std::string instance_;
    std::optional<cv::Scalar> learned_;  // learned, until the setting shows it
    bool matching_  = false;             // the state the others know about
    bool announced_ = false;
    int steady_     = 0;  // seconds the other answer has lasted
};
