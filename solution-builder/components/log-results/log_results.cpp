#include "log_results.h"

#include <syslog.h>

LogResults::LogResults(App& app) {
    (void)app;
}

void LogResults::on_settings(const Settings& settings) {
    every_ = settings.number("Log_ReadingsEvery", 10, 0, 3600);
    last_.clear();  // log each reading once more, as the new settings see it
}

void LogResults::on_message(const Message& message) {
    if (const StateChange* state = std::get_if<StateChange>(&message)) {
        std::string details;
        for (const auto& [key, value] : state->data) {
            details += (details.empty() ? " (" : ", ") + key + " " + value;
        }
        if (!details.empty()) {
            details += ")";
        }
        syslog(LOG_INFO, "State: %s %s%s%s", state->label.c_str(), state->active ? "on" : "off",
               details.c_str(), state->initial ? " [at start]" : "");
    } else if (const Observation* reading = std::get_if<Observation>(&message)) {
        if (every_ == 0) {
            return;
        }
        std::string value = to_text(reading->value);
        auto now          = Clock::now();
        Last& last        = last_[reading->source + "/" + reading->name];
        if (value == last.value || now - last.at < std::chrono::seconds(every_)) {
            return;
        }
        last = {value, now};
        syslog(LOG_INFO, "Reading: %s %s%s%s", reading->label.c_str(), value.c_str(),
               reading->unit.empty() ? "" : " ", reading->unit.c_str());
    }
}
