// Picture measurements (from the OpenCV track, lesson 1): once a second, the
// picture's brightness, the color in its middle, and how much of it is
// edges (the outlines of things: a covered or out-of-focus camera has few).
//
// Settings (prefix Measure_):
//   DarkBelow  the "dark" state is on while the brightness is below this
//
// Reports the readings "brightness" (0 to 255), "center_color" (#rrggbb) and
// "edges" (%), and the state "dark", which follows a new answer only once it
// has lasted two seconds.
#pragma once

#include <string>

#include "pipeline.h"

class PictureMeasure final : public Analyzer {
public:
    PictureMeasure(App& app, std::string instance);

    std::chrono::milliseconds interval() const override { return std::chrono::seconds(1); }
    void analyze(const Frame& frame, const Settings& settings) override;
    void finish() override;

private:
    void report_state(bool initial);

    App& app_;
    std::string instance_;
    double brightness_ = 0;
    bool dark_         = false;  // the state the others know about
    bool announced_    = false;
    int steady_        = 0;
};
