// What components tell each other. Every message owns its data (strings are
// copied), so it stays valid after the frame it came from is gone.
#pragma once

#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <variant>
#include <vector>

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

// What an object detector found in one frame. Like a reading, only the
// latest one matters. Positions are fractions of the picture, 0 to 1, from
// its top left corner, so they fit any size the picture is shown at.
struct Detection {
    std::string label;  // e.g. "person"
    double score = 0;   // 0 to 1
    double left = 0, top = 0, width = 0, height = 0;
};

struct Detections {
    std::string source;
    std::string name;   // e.g. "objects"
    std::string label;  // e.g. "Objects"
    std::vector<Detection> objects;
};

using Message = std::variant<Observation, StateChange, Detections>;

inline std::string to_text(const Value& value) {
    if (const bool* b = std::get_if<bool>(&value)) {
        return *b ? "yes" : "no";
    }
    if (const double* d = std::get_if<double>(&value)) {
        char text[32];
        // A whole number in full, such as a counter: %g would make 1234567 into 1.23457e+06.
        const bool whole = std::fabs(*d) < 1e15 && *d == std::trunc(*d);
        std::snprintf(text, sizeof(text), whole ? "%.0f" : "%g", *d);
        return text;
    }
    return std::get<std::string>(value);
}
