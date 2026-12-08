// Gauge reader (from the OpenCV track, lesson 3): reads a dial gauge, such
// as a pressure or temperature gauge, once a second.
//
// Settings (prefix Gauge_):
//   Center, Min, Max      x,y of the gauge's center, lowest and highest mark,
//                         in percent of the picture
//   Clockwise             yes if the needle goes clockwise from Min to Max
//   MinValue, MaxValue    the values at the Min and Max marks
//   AlarmAbove            the "above limit" state is on above this value
//
// Reports the reading "value", and the state "above", which follows a new
// answer only once it has lasted two seconds.
#pragma once

#include <opencv2/core.hpp>
#include <string>

#include "pipeline.h"

class GaugeReader final : public Analyzer {
public:
    GaugeReader(App& app, std::string instance);

    std::chrono::milliseconds interval() const override { return std::chrono::seconds(1); }
    void analyze(const Frame& frame, const Settings& settings) override;
    void finish() override;

private:
    void report_state(bool initial);

    App& app_;
    std::string instance_;
    double value_   = 0;
    bool above_     = false;  // the state the others know about
    bool announced_ = false;
    int steady_     = 0;
};
