// Log (Foundations, lessons 1 and 5): writes the results to the app's log,
// where cam.sh logs and the camera's web interface show them. Handy while
// you build: you see what every part reports, without any other output.
//
// Settings (prefix Log_):
//   ReadingsEvery  seconds between log lines for each reading; 0: none
//
// Every state change is logged at once; readings at most every
// ReadingsEvery seconds each, and only when they changed (or the settings
// did).
#pragma once

#include <map>
#include <string>

#include "app.h"

class LogResults final : public Sink {
public:
    explicit LogResults(App& app);

    void on_message(const Message& message) override;
    void on_settings(const Settings& settings) override;

private:
    struct Last {
        std::string value;
        Clock::time_point at;
    };
    int every_ = 10;
    std::map<std::string, Last> last_;  // "source/name" -> last logged reading
};
