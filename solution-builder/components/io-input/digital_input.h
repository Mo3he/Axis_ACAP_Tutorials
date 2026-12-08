// Digital input (from the Inputs and outputs track, lesson 1): the state of
// one of the camera's input ports, such as a door contact or a button.
//
// Settings (prefix Input_):
//   Port  the input to watch, numbered from 1 as on the camera's web page
//
// Reports the state "active", with the port number as data. It needs no
// video: the camera sends an event when an input changes, and axevent calls
// the app on the main loop.
#pragma once

#include <axsdk/axevent.h>
#include <map>
#include <optional>
#include <string>

#include "app.h"

class DigitalInput final : public Source {
public:
    DigitalInput(App& app, std::string instance);
    ~DigitalInput() override;
    DigitalInput(const DigitalInput&)            = delete;
    DigitalInput& operator=(const DigitalInput&) = delete;

    void on_settings(const Settings& settings) override;

private:
    void changed(int port, bool active);
    void report();
    static void on_event(guint subscription, AXEvent* event, gpointer self) noexcept;
    static gboolean on_check(gpointer self) noexcept;

    App& app_;
    std::string instance_;
    int port_ = 0;                // the input watched, from 1; 0 = settings not read yet
    std::map<int, bool> states_;  // the last state of every input, by port from 1
    bool reported_ = false;       // the first report has been made
    std::optional<bool> sent_;    // the state last reported for port_
    Handle<AXEventHandler, ax_event_handler_free> events_;
    guint subscription_ = 0;
    guint check_        = 0;  // a moment after the start: is the state known?
};
