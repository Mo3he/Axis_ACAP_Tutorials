// Threshold (a rule, from Foundations): watches one number reading and
// reports the state "above" while it is above a level.
//
// Settings (prefix Threshold_):
//   Signal       the reading: "source/name" (such as health/temperature) or
//                its label; empty: the first number that arrives
//   Level        above this, the state turns on
//   Hysteresis   it turns off again only below Level - Hysteresis
//   HoldSeconds  a change must last this long before it counts
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "app.h"

class Threshold final : public Sink {
public:
    Threshold(App& app, const char* instance);
    ~Threshold() override;
    Threshold(const Threshold&)            = delete;
    Threshold& operator=(const Threshold&) = delete;

    void on_message(const Message& message) override;
    void on_settings(const Settings& settings) override;

private:
    struct Reading {
        std::string key;  // source/name
        std::string label;
        double value;
    };

    void choose(const Reading& reading);
    void check(Clock::time_point now);
    void report(bool initial);
    static gboolean on_tick(gpointer self) noexcept;

    App& app_;
    std::string instance_;
    std::string signal_;  // Threshold_Signal
    double level_ = 70, hysteresis_ = 2;
    std::chrono::seconds hold_{5};
    bool configured_ = false;  // the settings have been read once

    std::vector<Reading> readings_;               // every number so far, in the order they first came
    std::string key_;                             // the reading watched, once known
    std::optional<double> value_;                 // its newest value
    bool above_ = false;                          // the state reported
    std::optional<Clock::time_point> changing_;   // since when the value says otherwise
    guint tick_ = 0;
};
