#include "event_watch.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>
#include <syslog.h>

static std::vector<std::string> split(const std::string& text, char separator) {
    std::vector<std::string> parts;
    std::stringstream stream(text);
    std::string part;
    while (std::getline(stream, part, separator)) {
        parts.push_back(part);
    }
    return parts;
}

EventWatch::EventWatch(App& app, std::string instance)
    : app_(app), instance_(std::move(instance)), events_(ax_event_handler_new()) {
    if (!events_) {
        throw std::runtime_error("Could not connect to the event system");
    }
    for (size_t i = 0; i < SLOTS; i++) {
        slots_[i].owner = this;
        slots_[i].index = i;
    }
}

EventWatch::~EventWatch() {
    for (Slot& slot : slots_) {
        if (slot.subscription) {
            ax_event_handler_unsubscribe(events_.get(), slot.subscription, nullptr);
        }
    }
}

void EventWatch::on_settings(const Settings& settings) {
    for (Slot& slot : slots_) {
        std::string text = settings.text("Watch_Event" + std::to_string(slot.index + 1));
        text.erase(0, text.find_first_not_of(" \t"));
        text.erase(text.find_last_not_of(" \t") + 1);
        if (text != slot.text) {
            choose(slot, text);
        }
    }
}

// "Virtual input 1|tns1:Device/tnsaxis:IO/VirtualInput|port:int=1|active" into
// a slot. A topic level without a namespace has its parent's, as in the
// camera's own list: VirtualInput is tnsaxis, like IO.
bool EventWatch::parse(const std::string& entry, Slot& slot) {
    std::vector<std::string> fields = split(entry, '|');
    fields.resize(4);
    slot.name = fields[0];
    std::string ns;
    for (const std::string& level : split(fields[1], '/')) {
        size_t colon = level.find(':');
        if (colon != std::string::npos) {
            ns = level.substr(0, colon);
        }
        std::string name = colon == std::string::npos ? level : level.substr(colon + 1);
        if (ns.empty() || name.empty()) {
            return false;
        }
        slot.topic.emplace_back(ns, name);
    }
    if (slot.topic.empty()) {
        return false;
    }
    if (!fields[2].empty()) {
        size_t colon = fields[2].find(':'), equals = fields[2].find('=');
        if (colon == std::string::npos || equals == std::string::npos || equals < colon) {
            return false;
        }
        slot.source_key   = fields[2].substr(0, colon);
        std::string type  = fields[2].substr(colon + 1, equals - colon - 1);
        slot.source_value = fields[2].substr(equals + 1);
        slot.source_type  = type == "int"      ? AX_VALUE_TYPE_INT
                            : type == "bool"   ? AX_VALUE_TYPE_BOOL
                            : type == "double" ? AX_VALUE_TYPE_DOUBLE
                                               : AX_VALUE_TYPE_STRING;
    }
    slot.state_key = fields[3];
    return true;
}

std::string EventWatch::label_of(const Slot& slot) const {
    return slot.name.empty() ? "Camera event " + std::to_string(slot.index + 1) : slot.name;
}

// A slot's setting changed: stop watching the old event, watch the new one.
void EventWatch::choose(Slot& slot, const std::string& text) {
    clear(slot);
    slot.text = text;
    if (text.empty()) {
        return;
    }
    if (!parse(text, slot)) {
        syslog(LOG_WARNING, "Watch: skipping '%s': not name|topic|source|state", text.c_str());
        clear(slot);
        slot.text = text;  // the same text isn't parsed again
        return;
    }
    slot.used = true;
    std::string source = slot.source_key.empty()     ? ""
                         : slot.source_value.empty() ? ", any " + slot.source_key
                                                     : ", " + slot.source_key + " " + slot.source_value;
    syslog(LOG_INFO, "Watch: event%zu = %s (%s%s)", slot.index + 1, label_of(slot).c_str(),
           slot.state_key.empty() ? "count only" : "state and count", source.c_str());
    subscribe(slot);
    if (slot.state_key.empty()) {
        report(slot, false, true);  // a pulse is off until it happens
    }
}

void EventWatch::clear(Slot& slot) {
    if (slot.subscription) {
        GError* error = nullptr;
        if (!ax_event_handler_unsubscribe(events_.get(), slot.subscription, &error)) {
            syslog(LOG_WARNING, "Watch: could not unsubscribe: %s", error ? error->message : "?");
            g_clear_error(&error);
        }
    }
    if (slot.used && slot.active) {
        report(slot, false, false);
    }
    Slot fresh;
    fresh.owner = this;
    fresh.index = slot.index;
    slot        = std::move(fresh);
}

void EventWatch::subscribe(Slot& slot) {
    AXEventKeyValueSet* set = ax_event_key_value_set_new();
    for (size_t i = 0; i < slot.topic.size(); i++) {
        std::string key = "topic" + std::to_string(i);
        ax_event_key_value_set_add_key_value(set, key.c_str(), slot.topic[i].first.c_str(),
                                             slot.topic[i].second.c_str(), AX_VALUE_TYPE_STRING, nullptr);
    }
    // Only one source, such as port 1, when the filter has a value.
    if (!slot.source_key.empty() && !slot.source_value.empty()) {
        const char* key   = slot.source_key.c_str();
        const char* value = slot.source_value.c_str();
        gint number       = std::atoi(value);
        gboolean flag     = slot.source_value == "1" || slot.source_value == "true";
        gdouble real      = g_ascii_strtod(value, nullptr);
        switch (slot.source_type) {
            case AX_VALUE_TYPE_INT:
                ax_event_key_value_set_add_key_value(set, key, nullptr, &number, AX_VALUE_TYPE_INT, nullptr);
                break;
            case AX_VALUE_TYPE_BOOL:
                ax_event_key_value_set_add_key_value(set, key, nullptr, &flag, AX_VALUE_TYPE_BOOL, nullptr);
                break;
            case AX_VALUE_TYPE_DOUBLE:
                ax_event_key_value_set_add_key_value(set, key, nullptr, &real, AX_VALUE_TYPE_DOUBLE, nullptr);
                break;
            default:
                ax_event_key_value_set_add_key_value(set, key, nullptr, value, AX_VALUE_TYPE_STRING, nullptr);
        }
    }
    GError* error = nullptr;
    if (!ax_event_handler_subscribe(events_.get(), set, &slot.subscription, on_event, &slot, &error)) {
        syslog(LOG_WARNING, "Watch: could not subscribe to %s: %s", label_of(slot).c_str(),
               error ? error->message : "?");
        g_clear_error(&error);
        slot.subscription = 0;
    }
    ax_event_key_value_set_free(set);
}

// The source of an event that arrived, as text, such as "1" for port 1.
std::string EventWatch::source_of(const AXEventKeyValueSet* set, const Slot& slot) {
    if (slot.source_key.empty()) {
        return "";
    }
    const char* key = slot.source_key.c_str();
    switch (slot.source_type) {
        case AX_VALUE_TYPE_INT: {
            gint value = 0;
            ax_event_key_value_set_get_integer(set, key, nullptr, &value, nullptr);
            return std::to_string(value);
        }
        case AX_VALUE_TYPE_BOOL: {
            gboolean value = FALSE;
            ax_event_key_value_set_get_boolean(set, key, nullptr, &value, nullptr);
            return value ? "1" : "0";
        }
        default: {
            gchar* value = nullptr;
            ax_event_key_value_set_get_string(set, key, nullptr, &value, nullptr);
            std::string text = value ? value : "";
            g_free(value);
            return text;
        }
    }
}

// axevent calls this on the main loop.
void EventWatch::on_event(guint, AXEvent* event, gpointer data) noexcept {
    Slot& slot = *static_cast<Slot*>(data);
    try {
        slot.owner->arrived(slot, ax_event_get_key_value_set(event));
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "Watch: %s", e.what());
    }
    ax_event_free(event);
}

void EventWatch::arrived(Slot& slot, const AXEventKeyValueSet* set) {
    std::string source = source_of(set, slot);
    std::string from   = source.empty() ? "" : " (" + slot.source_key + " " + source + ")";

    if (slot.state_key.empty()) {
        // No state: it happened. Count it, and pulse the state.
        slot.count++;
        syslog(LOG_INFO, "Watch: %s%s happened: count %u", label_of(slot).c_str(), from.c_str(), slot.count);
        report(slot, true, false);
        report(slot, false, false);
        return;
    }
    gboolean on = FALSE;
    gint number = 0;
    if (!ax_event_key_value_set_get_boolean(set, slot.state_key.c_str(), nullptr, &on, nullptr) &&
        ax_event_key_value_set_get_integer(set, slot.state_key.c_str(), nullptr, &number, nullptr)) {
        on = number != 0;
    }
    // The first report from a source is its state at the moment the app
    // subscribed, not a change: it isn't counted.
    auto before         = slot.seen.find(source);
    bool first          = before == slot.seen.end();
    bool was_on         = !first && before->second;
    slot.seen[source]   = on;
    if (on && !was_on && !first) {
        slot.count++;
    }
    // Log changes, and a first report only when it's on: with any source,
    // every source reports at the start, such as 64 virtual inputs.
    if (first ? on : on != was_on) {
        syslog(LOG_INFO, "Watch: %s%s is %s: count %u", label_of(slot).c_str(), from.c_str(), on ? "on" : "off",
               slot.count);
    }
    // With any source, the event is on while any of them is. Another source
    // turning on while it is on changes only the count: that is reported too.
    bool any = std::any_of(slot.seen.begin(), slot.seen.end(), [](const auto& s) { return s.second; });
    if (!slot.reported || any != slot.active || slot.count != slot.reported_count) {
        report(slot, any, !slot.reported);
    }
}

void EventWatch::report(Slot& slot, bool active, bool initial) {
    slot.active         = active;
    slot.reported       = true;
    slot.reported_count = slot.count;
    app_.post(StateChange{instance_, "event" + std::to_string(slot.index + 1), label_of(slot), active, initial,
                          {{"name", label_of(slot)}, {"count", std::to_string(slot.count)}}});
}
