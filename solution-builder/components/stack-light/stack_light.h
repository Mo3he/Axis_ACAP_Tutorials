// Stack light reader (from Industrial lesson 4): watches the tower of lamps
// on a machine and says which lamp is lit, and whether it blinks.
//
// Settings (prefix Light_):
//   Lamps        each lamp's box, left,top,width,height in percent of the
//                picture, top lamp first, separated by ";" (up to three)
//   Names        the lamps' names, top first: red,amber,green
//   MinContrast  how many times brighter than the others a lit lamp is
//
// Reports the readings "lamp" and "contrast", the states "lamp1" to "lamp3"
// (the lamp is lit) and "blinking". It decides from the last 4 seconds of
// frames, so it reports nothing until it has seen that long.
#pragma once

#include <array>
#include <chrono>
#include <deque>
#include <string>
#include <vector>

#include "pipeline.h"

class StackLight final : public Analyzer {
public:
    static constexpr int MAX_LAMPS = 3;

    StackLight(App& app, std::string instance);

    // Every frame (the pipeline runs at 5 frames a second).
    std::chrono::milliseconds interval() const override { return std::chrono::milliseconds(150); }
    void analyze(const Frame& frame, const Settings& settings) override;
    void finish() override;

private:
    // What one frame shows: each lamp's brightness and color.
    struct Sample {
        Clock::time_point at;
        std::vector<double> brightness;  // 0 to 255, the brightest of red, green and blue
        std::vector<double> hue;         // 0 to 360 degrees
        std::vector<bool> clipped;       // two of red, green and blue at the top: the color is lost
        bool gray = false;               // no lamp has any color: night mode
    };
    struct Decision {
        int lamp        = -1;  // the lit lamp, from 0; -1 for off
        bool blinking   = false;
        double contrast = 0;
        bool gray       = false;
        bool color_ok   = true;
    };

    bool decide(const std::vector<std::string>& names, double min_contrast);
    void report(const std::vector<std::string>& names, bool initial);

    App& app_;
    std::string instance_;
    std::deque<Sample> history_;  // the last few seconds, oldest first
    Decision decided_;
    bool announced_ = false;
    bool too_many_  = false;  // said once that there are more boxes than lamps
    bool few_       = false;
    // What the states said last: -1 unknown, else 0 or 1.
    std::array<int, MAX_LAMPS> lamp_on_{-1, -1, -1};
    std::array<bool, MAX_LAMPS> lamp_blinking_{};
    std::array<std::string, MAX_LAMPS> lamp_name_;
    int blinking_on_ = -1;
    std::string last_lamp_;
    std::string last_said_;
    Clock::time_point last_observed_{};
};
