#include "count_and_hold.h"

#include <algorithm>
#include <syslog.h>

CountAndHold::CountAndHold(App& app, std::string instance) : app_(app), instance_(std::move(instance)) {}

// Called once when the rule is added, and again after every settings change.
void CountAndHold::on_settings(const Settings& settings) {
    std::string object = settings.text("Count_Object", "person");
    object.erase(0, object.find_first_not_of(' '));
    object.erase(object.find_last_not_of(' ') + 1);
    if (object.empty()) {
        object = "person";
    }
    float min_confidence = settings.number("Count_MinConfidence", 50, 1, 99) / 100.0f;
    int min_count        = settings.number("Count_MinCount", 1, 1, 50);
    int hold_seconds     = settings.number("Count_HoldSeconds", 3, 0, 600);
    if (announced_ && object == object_ && min_confidence == min_confidence_ && min_count == min_count_ &&
        hold_seconds == hold_seconds_) {
        return;  // another part's settings changed
    }
    object_         = object;
    min_confidence_ = min_confidence;
    min_count_      = min_count;
    hold_seconds_   = hold_seconds;
    syslog(LOG_INFO, "Watching for %s (at least %d, %.0f%% sure, held %d s)", object_.c_str(), min_count_,
           min_confidence_ * 100, hold_seconds_);
    // The state is known from the start: nothing is present yet.
    if (!announced_) {
        announced_ = true;
        report_state(true);
    }
}

void CountAndHold::on_message(const Message& message) {
    // Only what a detector found; not the rule's own messages.
    const Detections* found = std::get_if<Detections>(&message);
    if (!found || found->source == instance_) {
        return;
    }

    // 1. Count the objects of the chosen kind that are sure enough.
    int matching = 0;
    double best  = 0;
    for (const Detection& object : found->objects) {
        if (object.label == object_ && object.score >= min_confidence_) {
            matching++;
            best = std::max(best, object.score);
        }
    }
    count_ = matching;
    app_.post(Observation{instance_, "count", "Objects counted", static_cast<double>(count_), ""});

    // 2. On at once, off only after HoldSeconds without enough of them.
    auto now = Clock::now();
    if (count_ >= min_count_) {
        last_seen_ = now;
        if (!present_) {
            present_ = true;
            report_state(false);
            syslog(LOG_INFO, "%d %s in view (best %.0f%%): present", count_, object_.c_str(), best * 100);
        }
    } else if (present_ && now - last_seen_ > std::chrono::seconds(hold_seconds_)) {
        present_ = false;
        report_state(false);
        syslog(LOG_INFO, "No %s for %d s: not present", object_.c_str(), hold_seconds_);
    }
}

void CountAndHold::report_state(bool initial) {
    app_.post(StateChange{instance_, "present", "Object present", present_, initial,
                          {{"object", object_}, {"count", std::to_string(count_)}}});
}
