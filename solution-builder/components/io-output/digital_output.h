// Digital output (from the Inputs and outputs track, lessons 2 and 3):
// switches one of the camera's output ports, such as a relay, with one of
// the on/off states the other parts report.
//
// Settings (prefix Output_):
//   Port     the output to switch, numbered from 1 as on the camera's web page
//   Follows  the state: "source/name" (such as color/match) or its label;
//            empty: the first state in the list
//   Mode     follow (active while the state is on), invert (while it is off),
//            or pulse (active for PulseMs each time the state turns on)
//   PulseMs  how long a pulse lasts
//
// The app has no direct access to the ports: it asks the camera with VAPIX,
// the I/O port management API on 127.0.0.12, with a service account the
// camera gives it over D-Bus.
#pragma once

#include <chrono>
#include <curl/curl.h>
#include <jansson.h>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "app.h"

// One state the output can follow: which part reports it, its name, what
// people call it, and its details (not used here).
struct OutputStateSpec {
    std::string source;
    std::string name;
    std::string label;
    std::vector<std::string> data;
};

class DigitalOutput final : public Sink {
public:
    DigitalOutput(App& app, const std::string& app_name, std::vector<OutputStateSpec> states);
    ~DigitalOutput() override;
    DigitalOutput(const DigitalOutput&)            = delete;
    DigitalOutput& operator=(const DigitalOutput&) = delete;

    void on_message(const Message& message) override;
    void on_settings(const Settings& settings) override;
    void finish(Clock::time_point deadline) override;

private:
    enum class Mode { follow, invert, pulse };
    using Json = Handle<json_t, json_decref>;

    Json port_api(Json request, std::chrono::milliseconds timeout);
    bool find_port();
    bool set_output(bool active, std::chrono::milliseconds timeout);
    void pulse();
    void apply(bool turned_on);

    std::vector<OutputStateSpec> states_;
    std::string credentials_;  // "user:password", kept in memory only
    Handle<CURL, curl_easy_cleanup> curl_;
    Handle<curl_slist, curl_slist_free_all> headers_;

    // The settings in use.
    bool configured_ = false;
    int port_        = 0;
    std::string follows_;
    Mode mode_    = Mode::follow;
    int pulse_ms_ = 1000;

    std::string key_;    // "source/name" of the state followed; empty: none
    std::string label_;  // its label, for the log
    bool usable_ = false;          // the port exists and is an output
    std::string on_state_ = "closed", off_state_ = "open";  // circuit states: active, normal
    std::map<std::string, bool> known_;  // the last value of every state, by "source/name"
    std::optional<bool> output_;         // what the app last set the output to
};
