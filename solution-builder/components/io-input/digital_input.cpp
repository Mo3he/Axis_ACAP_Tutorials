#include "digital_input.h"

#include <syslog.h>

DigitalInput::DigitalInput(App& app, std::string instance)
    : app_(app), instance_(std::move(instance)), events_(ax_event_handler_new()) {
    if (!events_) {
        throw std::runtime_error("Could not connect to the event system");
    }
    // The camera's own "Digital input port" event, for every input:
    //   topic  tns1:Device / tnsaxis:IO / tnsaxis:Port
    //   port   which input, counted from 0 (the web page's input 1 is 0)
    //   state  true while the input is active
    // A key with no value (nullptr) matches any value. Taking every port means
    // a new Input_Port needs no new subscription.
    AXEventKeyValueSet* set = ax_event_key_value_set_new();
    GError* error           = nullptr;
    bool ok =
        ax_event_key_value_set_add_key_value(set, "topic0", "tns1", "Device", AX_VALUE_TYPE_STRING, &error) &&
        ax_event_key_value_set_add_key_value(set, "topic1", "tnsaxis", "IO", AX_VALUE_TYPE_STRING, &error) &&
        ax_event_key_value_set_add_key_value(set, "topic2", "tnsaxis", "Port", AX_VALUE_TYPE_STRING, &error) &&
        ax_event_key_value_set_add_key_value(set, "port", nullptr, nullptr, AX_VALUE_TYPE_INT, &error) &&
        ax_event_key_value_set_add_key_value(set, "state", nullptr, nullptr, AX_VALUE_TYPE_BOOL, &error) &&
        ax_event_handler_subscribe(events_.get(), set, &subscription_, on_event, this, &error);
    ax_event_key_value_set_free(set);
    if (!ok) {
        throw_error("Could not subscribe to the input events", error);
    }
    check_ = g_timeout_add_seconds(3, on_check, this);
}

DigitalInput::~DigitalInput() {
    if (check_) {
        g_source_remove(check_);
    }
}

// The states arrive a moment after the subscription. If the watched input's
// hasn't come by now, say so once.
gboolean DigitalInput::on_check(gpointer self) noexcept {
    auto* input   = static_cast<DigitalInput*>(self);
    input->check_ = 0;
    if (!input->sent_) {
        syslog(LOG_INFO, "Input %d: no state yet; it shows when the input changes", input->port_);
    }
    return G_SOURCE_REMOVE;
}

void DigitalInput::on_settings(const Settings& settings) {
    int port = settings.number("Input_Port", 1, 1, 64);
    if (port == port_) {
        return;  // another part's settings changed
    }
    port_ = port;
    sent_.reset();
    syslog(LOG_INFO, "Input: watching input %d", port_);
    report();
}

// axevent calls this on the main loop, for every input. The event is
// stateful: right after the subscription, the camera sends the current state
// of every input, then each change.
void DigitalInput::on_event(guint subscription, AXEvent* event, gpointer self) noexcept {
    (void)subscription;
    try {
        const AXEventKeyValueSet* set = ax_event_get_key_value_set(event);
        gint port                     = -1;
        gboolean active               = FALSE;
        GError* error                 = nullptr;
        if (ax_event_key_value_set_get_integer(set, "port", nullptr, &port, &error) &&
            ax_event_key_value_set_get_boolean(set, "state", nullptr, &active, &error)) {
            static_cast<DigitalInput*>(self)->changed(port + 1, active);  // people count from 1
        } else {
            syslog(LOG_WARNING, "Input: unexpected event: %s", error ? error->message : "?");
            g_clear_error(&error);
        }
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "Input: %s", e.what());
    }
    ax_event_free(event);
}

void DigitalInput::changed(int port, bool active) {
    if (port < 1) {
        return;  // -1 is "any port" in the event list, never a real input
    }
    states_[port] = active;
    if (port == port_) {
        report();
    }
}

// Reports the watched input's state, once per change. The first report after
// the start is marked `initial`.
void DigitalInput::report() {
    auto it = states_.find(port_);
    if (it == states_.end()) {
        if (!check_) {  // after the start: the camera has sent the states it knows
            syslog(LOG_INFO, "Input %d: no state yet; it shows when the input changes", port_);
        }
        return;
    }
    if (sent_ == it->second) {
        return;
    }
    sent_ = it->second;
    syslog(LOG_INFO, "Input %d: %s", port_, it->second ? "active" : "inactive");
    app_.post(StateChange{instance_, "active", "Input active", it->second, !reported_,
                          {{"port", std::to_string(port_)}}});
    reported_ = true;
}
