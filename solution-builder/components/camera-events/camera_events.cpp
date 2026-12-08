#include "camera_events.h"

#include <cctype>
#include <syslog.h>

// "color" + "match" -> "ColorMatch": the event's name in the topic.
static std::string event_name(const std::string& source, const std::string& name) {
    std::string out;
    bool upper = true;
    for (char c : source + "_" + name) {
        if (c == '_' || c == '-') {
            upper = true;
        } else {
            out += upper ? static_cast<char>(std::toupper(static_cast<unsigned char>(c))) : c;
            upper = false;
        }
    }
    return out;
}

CameraEvents::CameraEvents(App& app, const std::string& app_name, const std::string& app_label,
                           std::vector<EventSpec> specs)
    : handler_(ax_event_handler_new()) {
    (void)app;
    if (!handler_) {
        throw std::runtime_error("Could not connect to the event system");
    }
    for (EventSpec& spec : specs) {
        // Every event has the same topic path, as in Foundations lesson 3:
        //   tnsaxis:CameraApplicationPlatform / <app> / <event>
        // The "nice names" are what people see in the camera's rule editor.
        std::string name        = event_name(spec.source, spec.name);
        AXEventKeyValueSet* set = ax_event_key_value_set_new();
        ax_event_key_value_set_add_key_value(set, "topic0", "tnsaxis", "CameraApplicationPlatform",
                                             AX_VALUE_TYPE_STRING, nullptr);
        ax_event_key_value_set_add_key_value(set, "topic1", "tnsaxis", app_name.c_str(),
                                             AX_VALUE_TYPE_STRING, nullptr);
        ax_event_key_value_set_add_nice_names(set, "topic1", "tnsaxis", app_name.c_str(),
                                              app_label.c_str(), nullptr);
        ax_event_key_value_set_add_key_value(set, "topic2", "tnsaxis", name.c_str(),
                                             AX_VALUE_TYPE_STRING, nullptr);
        ax_event_key_value_set_add_nice_names(set, "topic2", "tnsaxis", name.c_str(),
                                              spec.label.c_str(), nullptr);
        // Stateful: "active" is the state. The details are data too.
        gboolean off = FALSE;
        ax_event_key_value_set_add_key_value(set, "active", nullptr, &off, AX_VALUE_TYPE_BOOL, nullptr);
        ax_event_key_value_set_mark_as_data(set, "active", nullptr, nullptr);
        for (const std::string& key : spec.data) {
            ax_event_key_value_set_add_key_value(set, key.c_str(), nullptr, "", AX_VALUE_TYPE_STRING,
                                                 nullptr);
            ax_event_key_value_set_mark_as_data(set, key.c_str(), nullptr, nullptr);
        }

        Event event;
        GError* error = nullptr;
        gboolean ok   = ax_event_handler_declare(handler_.get(), set, FALSE, &event.id, on_declared,
                                                 this, &error);
        ax_event_key_value_set_free(set);
        if (!ok) {
            throw_error("Could not declare the event " + name, error);
        }
        syslog(LOG_INFO, "Event: %s (%s)", name.c_str(), spec.label.c_str());
        std::string key = spec.source + "/" + spec.name;
        event.spec      = std::move(spec);
        events_[key]    = std::move(event);
    }
}

CameraEvents::~CameraEvents() {
    for (auto& [key, event] : events_) {
        ax_event_handler_undeclare(handler_.get(), event.id, nullptr);
    }
}

// The camera has finished declaring an event: send what waited for it.
void CameraEvents::on_declared(guint id, gpointer self) noexcept {
    try {
        auto* sink = static_cast<CameraEvents*>(self);
        for (auto& [key, event] : sink->events_) {
            if (event.id == id) {
                event.ready = true;
                if (event.waiting) {
                    sink->send(event, *event.waiting);
                    event.waiting.reset();
                }
            }
        }
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "Events: %s", e.what());
    }
}

void CameraEvents::on_message(const Message& message) {
    const StateChange* state = std::get_if<StateChange>(&message);
    if (!state) {
        return;  // readings aren't events
    }
    auto it = events_.find(state->source + "/" + state->name);
    if (it == events_.end()) {
        return;
    }
    Event& event = it->second;
    if (event.ready) {
        send(event, *state);
    } else {
        event.waiting = *state;  // only the latest one matters
    }
}

void CameraEvents::send(Event& event, const StateChange& state) {
    AXEventKeyValueSet* set = ax_event_key_value_set_new();
    gboolean active         = state.active;
    ax_event_key_value_set_add_key_value(set, "active", nullptr, &active, AX_VALUE_TYPE_BOOL, nullptr);
    for (const std::string& key : event.spec.data) {
        auto value = state.data.find(key);
        ax_event_key_value_set_add_key_value(set, key.c_str(), nullptr,
                                             value != state.data.end() ? value->second.c_str() : "",
                                             AX_VALUE_TYPE_STRING, nullptr);
    }
    AXEvent* ax_event = ax_event_new2(set, nullptr);
    GError* error     = nullptr;
    if (!ax_event_handler_send_event(handler_.get(), event.id, ax_event, &error)) {
        syslog(LOG_WARNING, "Could not send the event %s: %s", event.spec.label.c_str(),
               error ? error->message : "?");
        g_clear_error(&error);
    }
    ax_event_free(ax_event);
    ax_event_key_value_set_free(set);
    event.active = state.active;
}

// The app is stopping: no event may stay "on" after it's gone.
void CameraEvents::finish(Clock::time_point deadline) {
    (void)deadline;
    for (auto& [key, event] : events_) {
        if (event.ready && event.active) {
            send(event, StateChange{event.spec.source, event.spec.name, event.spec.label, false, false, {}});
        }
    }
}
