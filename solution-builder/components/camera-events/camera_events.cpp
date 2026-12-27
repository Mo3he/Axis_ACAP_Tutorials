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
    : handler_(ax_event_handler_new()), app_name_(app_name), app_label_(app_label), specs_(std::move(specs)) {
    (void)app;
    if (!handler_) {
        throw std::runtime_error("Could not connect to the event system");
    }
    // The events are declared in on_settings(), which add_sink() calls at once.
}

// Nothing is undeclared or freed here: with the main loop stopped, that waits
// 2 seconds for each event. The camera removes the events when the app is gone.
CameraEvents::~CameraEvents() {
    static_cast<void>(handler_.release());
}

void CameraEvents::undeclare_ids(const Event& event) {
    ax_event_handler_undeclare(handler_.get(), event.id, nullptr);
    if (event.rule_id) {
        ax_event_handler_undeclare(handler_.get(), event.rule_id, nullptr);
    }
}

// Declare the states Events_Send lets through, and undeclare the others.
void CameraEvents::on_settings(const Settings& settings) {
    Route route(settings.text("Events_Send", "*"));
    for (const EventSpec& spec : specs_) {
        std::string key = spec.source + "/" + spec.name;
        bool wanted     = route.allows(key);
        if (wanted && !events_.contains(key)) {
            declare(spec);
        } else if (!wanted && events_.contains(key)) {
            undeclare(key);
        }
    }
}

void CameraEvents::declare(const EventSpec& spec) {
    std::string name = event_name(spec.source, spec.name);
    Event event;
    event.spec = spec;
    if (spec.data.empty()) {
        event.id = declare_one(name, spec.label, {});
    } else {
        // The camera's rules use the first; the second carries the details.
        event.rule_id = declare_one(name + "Rule", spec.label, {});
        event.id      = declare_one(name, spec.label + ": details", spec.data);
    }
    event.declaring = event.rule_id ? 2 : 1;
    events_[spec.source + "/" + spec.name] = std::move(event);
}

guint CameraEvents::declare_one(const std::string& name, const std::string& label,
                                const std::vector<std::string>& data) {
    // Every event has the same topic path, as in Foundations lesson 3:
    //   tnsaxis:CameraApplicationPlatform / <app> / <event>
    // The "nice names" are what people see in the camera's rule editor.
    AXEventKeyValueSet* set = ax_event_key_value_set_new();
    ax_event_key_value_set_add_key_value(set, "topic0", "tnsaxis", "CameraApplicationPlatform",
                                         AX_VALUE_TYPE_STRING, nullptr);
    ax_event_key_value_set_add_key_value(set, "topic1", "tnsaxis", app_name_.c_str(),
                                         AX_VALUE_TYPE_STRING, nullptr);
    ax_event_key_value_set_add_nice_names(set, "topic1", "tnsaxis", app_name_.c_str(),
                                          app_label_.c_str(), nullptr);
    ax_event_key_value_set_add_key_value(set, "topic2", "tnsaxis", name.c_str(),
                                         AX_VALUE_TYPE_STRING, nullptr);
    ax_event_key_value_set_add_nice_names(set, "topic2", "tnsaxis", name.c_str(),
                                          label.c_str(), nullptr);
    // Stateful: "active" is the state. The details are data too.
    gboolean off = FALSE;
    ax_event_key_value_set_add_key_value(set, "active", nullptr, &off, AX_VALUE_TYPE_BOOL, nullptr);
    ax_event_key_value_set_mark_as_data(set, "active", nullptr, nullptr);
    for (const std::string& key : data) {
        ax_event_key_value_set_add_key_value(set, key.c_str(), nullptr, "", AX_VALUE_TYPE_STRING,
                                             nullptr);
        ax_event_key_value_set_mark_as_data(set, key.c_str(), nullptr, nullptr);
    }

    guint id      = 0;
    GError* error = nullptr;
    gboolean ok =
        ax_event_handler_declare(handler_.get(), set, FALSE, &id, on_declared, this, &error);
    ax_event_key_value_set_free(set);
    if (!ok) {
        throw_error("Could not declare the event " + name, error);
    }
    syslog(LOG_INFO, "Event: %s (%s)", name.c_str(), label.c_str());
    return id;
}

// No longer wanted: off first, if it's on, so no rule stays triggered.
void CameraEvents::undeclare(const std::string& key) {
    Event& event = events_.at(key);
    if (event.ready && event.active) {
        send(event, StateChange{event.spec.source, event.spec.name, event.spec.label, false, false, {}});
    }
    undeclare_ids(event);
    syslog(LOG_INFO, "Event: %s no longer sent", event_name(event.spec.source, event.spec.name).c_str());
    events_.erase(key);
}

// The camera has finished declaring an event: send what waited for it.
void CameraEvents::on_declared(guint id, gpointer self) noexcept {
    try {
        auto* sink = static_cast<CameraEvents*>(self);
        for (auto& [key, event] : sink->events_) {
            if ((event.id == id || event.rule_id == id) && --event.declaring == 0) {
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
    if (event.rule_id) {
        send_one(event.rule_id, set, event.spec.label);
    }
    for (const std::string& key : event.spec.data) {
        auto value = state.data.find(key);
        ax_event_key_value_set_add_key_value(set, key.c_str(), nullptr,
                                             value != state.data.end() ? value->second.c_str() : "",
                                             AX_VALUE_TYPE_STRING, nullptr);
    }
    send_one(event.id, set, event.spec.label);
    ax_event_key_value_set_free(set);
    event.active = state.active;
}

void CameraEvents::send_one(guint id, AXEventKeyValueSet* set, const std::string& label) {
    AXEvent* ax_event = ax_event_new2(set, nullptr);
    GError* error     = nullptr;
    if (!ax_event_handler_send_event(handler_.get(), id, ax_event, &error)) {
        syslog(LOG_WARNING, "Could not send the event %s: %s", label.c_str(),
               error ? error->message : "?");
        g_clear_error(&error);
    }
    ax_event_free(ax_event);
}

// The app is stopping: no event may stay "on" after it's gone.
void CameraEvents::finish(Clock::time_point deadline) {
    (void)deadline;
    for (auto& [key, event] : events_) {
        if (event.ready && event.active) {
            send(event, StateChange{event.spec.source, event.spec.name, event.spec.label, false, false, {}});
        }
    }
    // The main loop sends the events, so give it a turn for these last ones.
    while (g_main_context_iteration(nullptr, FALSE)) {
    }
}
