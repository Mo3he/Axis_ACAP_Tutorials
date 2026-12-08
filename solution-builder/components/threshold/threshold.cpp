#include "threshold.h"

#include <cstdio>
#include <cstdlib>
#include <syslog.h>

Threshold::Threshold(App& app, const char* instance) : app_(app), instance_(instance) {
    report(true);  // off, until a reading says otherwise
    // Once a second: a change that has lasted long enough counts, even when
    // no new reading arrives.
    tick_ = g_timeout_add_seconds(1, on_tick, this);
}

Threshold::~Threshold() {
    g_source_remove(tick_);
}

// A decimal number, such as "70" or "1.5"; the fallback if it isn't one.
static double decimal(const Settings& settings, std::string_view name, double fallback) {
    std::string text = settings.text(name);
    char* end        = nullptr;
    double value     = g_ascii_strtod(text.c_str(), &end);
    if (text.empty() || *end != '\0') {
        syslog(LOG_WARNING, "%.*s '%s' is not a number, using %g", static_cast<int>(name.size()),
               name.data(), text.c_str(), fallback);
        return fallback;
    }
    return value;
}

void Threshold::on_settings(const Settings& settings) {
    std::string signal = settings.text("Threshold_Signal");
    double level       = decimal(settings, "Threshold_Level", 70);
    double hysteresis  = decimal(settings, "Threshold_Hysteresis", 2);
    std::chrono::seconds hold(settings.number("Threshold_HoldSeconds", 5, 0, 3600));
    if (configured_ && signal == signal_ && level == level_ && hysteresis == hysteresis_ && hold == hold_) {
        return;  // another part's settings changed
    }
    configured_ = true;
    if (signal != signal_) {
        key_.clear();  // find it again in the next readings
        value_.reset();
    }
    signal_     = signal;
    level_      = level;
    hysteresis_ = hysteresis;
    hold_       = hold;
    changing_.reset();  // new rules: wait the hold time again
    syslog(LOG_INFO, "Threshold: %s above %g (off below %g, after %lld s)",
           signal_.empty() ? "the first number" : signal_.c_str(), level_, level_ - hysteresis_,
           static_cast<long long>(hold_.count()));
}

void Threshold::on_message(const Message& message) {
    const Observation* reading = std::get_if<Observation>(&message);
    const double* number = reading ? std::get_if<double>(&reading->value) : nullptr;
    if (!number) {
        return;  // states, text and detections: not for this rule
    }
    std::string key = reading->source + "/" + reading->name;
    if (key_.empty() && (signal_.empty() || key == signal_ || reading->label == signal_)) {
        key_ = key;
        syslog(LOG_INFO, "Threshold: watching %s (%s)", reading->label.c_str(), key_.c_str());
    }
    if (key == key_) {
        value_ = *number;
        check(Clock::now());
    }
}

// Hysteresis: on above Level, off again only below Level - Hysteresis, so a
// value that wobbles around the level doesn't switch the state on and off.
// Hold: the value must say "change" for HoldSeconds before it counts.
void Threshold::check(Clock::time_point now) {
    if (!value_) {
        return;
    }
    bool want = above_ ? *value_ >= level_ - hysteresis_ : *value_ > level_;
    if (want == above_) {
        changing_.reset();
        return;
    }
    if (!changing_) {
        changing_ = now;
    }
    if (now - *changing_ >= hold_) {
        above_ = want;
        changing_.reset();
        report(false);
    }
}

void Threshold::report(bool initial) {
    char value[32] = "";
    if (value_) {
        std::snprintf(value, sizeof(value), "%g", *value_);
    }
    if (!initial) {
        syslog(LOG_INFO, "Threshold: %s is %s (%s)", key_.c_str(), above_ ? "above" : "below", value);
    }
    app_.post(StateChange{instance_, "above", "Above threshold", above_, initial, {{"value", value}}});
}

gboolean Threshold::on_tick(gpointer self) noexcept {
    try {
        static_cast<Threshold*>(self)->check(Clock::now());
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "Threshold: %s", e.what());
    }
    return G_SOURCE_CONTINUE;
}
