// Count and hold (from the Computer vision track, lesson 4): a rule. It
// counts the objects of one kind that an object detector finds, and turns
// the count into a state: "Object present", on while enough of them are in
// view. Detectors flicker, so the state goes on at once, but off only after
// the objects have been gone for a while.
//
// Settings (prefix Count_):
//   Object         which kind of object to count, such as "person"
//   MinConfidence  how sure, in percent, the detector must be to count one
//   MinCount       how many must be in view for "present"
//   HoldSeconds    how long they must be gone before "present" goes off
//
// Reports the reading "count" and the state "present", with the object and
// the count as details.
#pragma once

#include <string>

#include "app.h"

class CountAndHold final : public Sink {
public:
    CountAndHold(App& app, std::string instance);

    void on_message(const Message& message) override;
    void on_settings(const Settings& settings) override;

private:
    void report_state(bool initial);

    App& app_;
    std::string instance_;
    std::string object_   = "person";
    float min_confidence_ = 0.5f;
    int min_count_        = 1;
    int hold_seconds_     = 3;
    bool present_         = false;  // the state the others know about
    bool announced_       = false;
    int count_            = 0;
    Clock::time_point last_seen_;  // when there were last enough of them
};
