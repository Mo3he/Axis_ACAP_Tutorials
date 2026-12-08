// Brightness and motion (from the Computer vision track, lesson 1): once a
// second, the picture's average brightness, and how much it changed since
// the second before. No library: the pixels are read straight from the frame.
//
// Settings (prefix Scene_):
//   DarkBelow    the "dark" state is on while the brightness is below this
//   MotionAbove  the "motion" state is on while the motion is above this
//
// Reports the readings "brightness" (0 to 255) and "motion", and the states
// "dark", which follows a new answer only once it has lasted two seconds,
// and "motion", which goes on at once and off after three quiet seconds.
#pragma once

#include <array>
#include <string>

#include "pipeline.h"

class SceneMeter final : public Analyzer {
public:
    SceneMeter(App& app, std::string instance);

    std::chrono::milliseconds interval() const override { return std::chrono::seconds(1); }
    void analyze(const Frame& frame, const Settings& settings) override;
    void finish() override;

private:
    // Motion is measured on a coarse grid, so camera noise doesn't count.
    static constexpr int GRID_W = 32;
    static constexpr int GRID_H = 18;
    using Grid                  = std::array<double, GRID_W * GRID_H>;

    static double measure(const Frame& frame, Grid& grid);
    void report_dark(bool initial);
    void report_motion(bool initial);

    App& app_;
    std::string instance_;
    Grid previous_{};
    bool have_previous_ = false;
    double brightness_  = 0;
    double motion_      = 0;
    bool dark_          = false;  // the states the others know about
    bool moving_        = false;
    bool announced_     = false;
    int steady_         = 0;  // seconds the dark answer has differed from dark_
    int quiet_          = 0;  // seconds without motion while moving_
};
