// Camera events (from Foundations, lesson 3): every on/off state the other
// components report becomes a stateful camera event, e.g. "Color matches".
// The camera's own rules (System -> Events -> Rules) can then act on it:
// record video, switch an output, send an email, with no code of yours.
// Events_Send says which states become events ("*": all); the others are
// not declared, so the rule editor doesn't offer them.
//
// AXIS OS lets a camera rule use only an event with one data field. A state
// with details is therefore two events: "Color matches", with "active" alone,
// for rules, and "Color matches: details", with the details too, for MQTT and
// other apps.
#pragma once

#include <axsdk/axevent.h>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "app.h"

// One state to declare as an event: which component reports it, its name,
// what people see in the rule editor, and the extra details it carries.
struct EventSpec {
    std::string source;
    std::string name;
    std::string label;
    std::vector<std::string> data;
};

class CameraEvents final : public Sink {
public:
    CameraEvents(App& app, const std::string& app_name, const std::string& app_label,
                 std::vector<EventSpec> specs);
    ~CameraEvents() override;
    CameraEvents(const CameraEvents&)            = delete;
    CameraEvents& operator=(const CameraEvents&) = delete;

    void on_message(const Message& message) override;
    void on_settings(const Settings& settings) override;
    void finish(Clock::time_point deadline) override;

private:
    struct Event {
        EventSpec spec;
        guint id      = 0;    // the event with the details, or the only one
        guint rule_id = 0;    // with details: the event with "active" alone
        int declaring = 0;    // declarations the camera hasn't finished
        bool ready    = false;  // the camera has finished declaring
        bool active = false;
        std::optional<StateChange> waiting;  // arrived before the event was ready
    };

    void declare(const EventSpec& spec);
    guint declare_one(const std::string& name, const std::string& label,
                      const std::vector<std::string>& data);
    void send_one(guint id, AXEventKeyValueSet* set, const std::string& label);
    void undeclare_ids(const Event& event);
    void undeclare(const std::string& key);
    void send(Event& event, const StateChange& state);
    static void on_declared(guint id, gpointer self) noexcept;

    Handle<AXEventHandler, ax_event_handler_free> handler_;
    std::string app_name_, app_label_;
    std::vector<EventSpec> specs_;          // every state the app reports
    std::map<std::string, Event> events_;  // "source/name" -> declared event
};
