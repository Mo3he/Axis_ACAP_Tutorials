// What components tell each other. Every message owns its data (strings are
// copied), so it stays valid after the frame it came from is gone.
#pragma once

#include <cstdio>
#include <map>
#include <string>
#include <variant>

using Value = std::variant<bool, double, std::string>;

// A reading that may change all the time: only the latest one matters.
struct Observation {
    std::string source;  // the component instance, e.g. "color"
    std::string name;    // e.g. "difference"
    std::string label;   // for people, e.g. "Difference"
    Value value;
    std::string unit;
};

// A condition that is on or off, e.g. "the color matches". Every change is
// delivered, in order. `initial` marks the first report after start.
struct StateChange {
    std::string source;
    std::string name;
    std::string label;
    bool active = false;
    bool initial = false;
    std::map<std::string, std::string> data;  // extra details, e.g. the color seen
};

using Message = std::variant<Observation, StateChange>;

inline std::string to_text(const Value& value) {
    if (const bool* b = std::get_if<bool>(&value)) {
        return *b ? "yes" : "no";
    }
    if (const double* d = std::get_if<double>(&value)) {
        char text[32];
        std::snprintf(text, sizeof(text), "%g", *d);
        return text;
    }
    return std::get<std::string>(value);
}
