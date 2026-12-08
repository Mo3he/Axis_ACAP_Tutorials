#include "scene_meter.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <syslog.h>

static constexpr int STEADY_SECONDS = 2;
// Motion stays on until it has been quiet this long, so one still second
// doesn't switch it off and on again (as the hold time in lesson 4).
static constexpr int QUIET_SECONDS = 3;

SceneMeter::SceneMeter(App& app, std::string instance) : app_(app), instance_(std::move(instance)) {}

// Lesson 1's measure(): average the Y plane (the gray picture) into a small
// grid, and return the average of the whole picture. `pitch` is the number of
// bytes from one row to the next, which can be more than the width.
double SceneMeter::measure(const Frame& frame, Grid& grid) {
    double total = 0;
    for (int gy = 0; gy < GRID_H; gy++) {
        for (int gx = 0; gx < GRID_W; gx++) {
            int x0 = gx * frame.width / GRID_W, x1 = (gx + 1) * frame.width / GRID_W;
            int y0 = gy * frame.height / GRID_H, y1 = (gy + 1) * frame.height / GRID_H;
            uint64_t sum = 0;
            for (int row = y0; row < y1; row++) {
                const uint8_t* line = frame.data + static_cast<size_t>(row) * frame.pitch;
                for (int col = x0; col < x1; col++) {
                    sum += line[col];
                }
            }
            double& block = grid[gy * GRID_W + gx];
            block         = static_cast<double>(sum) / ((x1 - x0) * (y1 - y0));
            total += block;
        }
    }
    return total / (GRID_W * GRID_H);
}

void SceneMeter::analyze(const Frame& frame, const Settings& settings) {
    // 1. Brightness, and motion: how much the blocks changed since last time.
    Grid current;
    brightness_ = measure(frame, current);
    double change = 0;
    if (have_previous_) {
        for (size_t i = 0; i < current.size(); i++) {
            change += std::abs(current[i] - previous_[i]);
        }
        change /= current.size();
    }
    previous_      = current;
    have_previous_ = true;
    motion_        = std::round(change * 10) / 10;

    int motion_above = settings.number("Scene_MotionAbove", 8, 1, 255);
    int dark_below   = settings.number("Scene_DarkBelow", 40, 0, 255);
    syslog(LOG_INFO, "brightness %5.1f / 255   motion %5.1f   %s", brightness_, motion_,
           motion_ > motion_above ? "<-- something moved" : "");
    app_.post(Observation{instance_, "brightness", "Brightness", std::round(brightness_), ""});
    app_.post(Observation{instance_, "motion_level", "Motion level", motion_, ""});

    if (!announced_) {
        announced_ = true;
        report_dark(true);
        report_motion(true);
    }

    // 2. Dark: follow a new answer once it has lasted STEADY_SECONDS.
    bool dark = brightness_ < dark_below;
    steady_   = dark == dark_ ? 0 : steady_ + 1;
    if (steady_ >= STEADY_SECONDS) {
        dark_   = dark;
        steady_ = 0;
        report_dark(false);
        syslog(LOG_INFO, "The picture is %s", dark_ ? "dark" : "light again");
    }

    // 3. Motion: on at once, off after QUIET_SECONDS without any.
    if (motion_ > motion_above) {
        quiet_ = 0;
        if (!moving_) {
            moving_ = true;
            report_motion(false);
            syslog(LOG_INFO, "Motion started");
        }
    } else if (moving_ && ++quiet_ >= QUIET_SECONDS) {
        moving_ = false;
        quiet_  = 0;
        report_motion(false);
        syslog(LOG_INFO, "Motion stopped");
    }
}

void SceneMeter::finish() {
    if (dark_) {
        dark_ = false;
        report_dark(false);
    }
    if (moving_) {
        moving_ = false;
        report_motion(false);
    }
}

void SceneMeter::report_dark(bool initial) {
    app_.post(StateChange{instance_, "dark", "Scene is dark", dark_, initial,
                          {{"brightness", std::to_string(static_cast<int>(std::round(brightness_)))}}});
}

void SceneMeter::report_motion(bool initial) {
    char motion[16];
    std::snprintf(motion, sizeof(motion), "%.1f", motion_);
    app_.post(StateChange{instance_, "motion", "Motion", moving_, initial, {{"motion", motion}}});
}
