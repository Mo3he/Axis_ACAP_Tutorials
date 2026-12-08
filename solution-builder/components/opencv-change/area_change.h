// Area change (from the OpenCV track, lesson 4): notices when an area looks
// different from normal, such as a door left open, a full shelf emptied, or
// a camera that was turned or covered.
//
// Settings (prefix Change_):
//   Area          left,top,width,height of the area, in percent of the picture
//   MinChange     how much of the area must differ, in percent
//   NewReference  yes: save the current view as "normal" (set back to no)
//
// Reports the reading "percent", and the state "changed", which follows a
// new answer only once it has lasted two seconds.
#pragma once

#include <opencv2/core.hpp>
#include <string>

#include "pipeline.h"

class AreaChange final : public Analyzer {
public:
    AreaChange(App& app, std::string instance);

    std::chrono::milliseconds interval() const override { return std::chrono::seconds(1); }
    void analyze(const Frame& frame, const Settings& settings) override;
    void finish() override;

private:
    void report_state(bool initial);

    App& app_;
    std::string instance_;
    cv::Mat reference_;      // the whole gray picture, as it looks when normal
    std::string reference_file_;
    int percent_    = 0;
    bool changed_   = false;  // the state the others know about
    bool announced_ = false;
    int steady_     = 0;
};
