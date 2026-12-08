// Camera events (from Foundations, lesson 3): every on/off state the other
// components report becomes a stateful camera event, e.g. "Color matches".
// The camera's own rules (System -> Events -> Rules) can then act on it:
// record video, switch an output, send an email, with no code of yours.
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
    void finish(Clock::time_point deadline) override;

private:
    struct Event {
        EventSpec spec;
        guint id    = 0;
        bool ready  = false;  // the camera has finished declaring it
        bool active = false;
        std::optional<StateChange> waiting;  // arrived before the event was ready
    };

    void send(Event& event, const StateChange& state);
    static void on_declared(guint id, gpointer self) noexcept;

    Handle<AXEventHandler, ax_event_handler_free> handler_;
    std::map<std::string, Event> events_;  // "source/name" -> event
};
