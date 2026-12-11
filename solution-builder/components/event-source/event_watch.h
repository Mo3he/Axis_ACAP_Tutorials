// Watch camera events (from the Industrial track, lesson 6): up to four of
// the camera's own events, such as an input that closed, tampering or a
// failed disk, become states the other parts can use.
//
// Settings (prefix Watch_): Event1 to Event4, each in the lesson's format,
// four fields separated by "|":
//   name | the event's topic | a source filter | the name of its state
// such as
//   Virtual input 1|tns1:Device/tnsaxis:IO/VirtualInput|port:int=1|active
// The source filter is key:type=value, or key:type= for any value, or empty.
// An empty state name means an event without a state, such as tampering,
// which only happens.
//
// Slot N reports the state "eventN", with the event's name and how often it
// happened (or turned on) as data. An event with a state is on while the
// camera says so. An event without one is a pulse: on, then off at once,
// and the count goes up. A slot that changes subscribes again, with no
// restart.
#pragma once

#include <array>
#include <axsdk/axevent.h>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "app.h"

class EventWatch final : public Source {
public:
    EventWatch(App& app, std::string instance);
    ~EventWatch() override;
    EventWatch(const EventWatch&)            = delete;
    EventWatch& operator=(const EventWatch&) = delete;

    void on_settings(const Settings& settings) override;

private:
    static constexpr size_t SLOTS = 4;

    struct Slot {
        EventWatch* owner = nullptr;
        size_t index      = 0;  // from 0: Watch_Event1 is 0
        std::string text;       // the setting in use
        bool used = false;      // the text is a valid event
        std::string name;
        std::vector<std::pair<std::string, std::string>> topic;  // namespace and name, one per level
        std::string source_key, source_value;                    // source_value empty: any source
        AXEventValueType source_type = AX_VALUE_TYPE_STRING;
        std::string state_key;             // empty: the event has no state, it only happens
        std::map<std::string, bool> seen;  // each source's last state, such as port 1 and port 2
        unsigned count          = 0;
        bool active             = false;  // the state last reported
        bool reported           = false;  // the first report has been made
        unsigned reported_count = 0;      // the count in the last report
        guint subscription      = 0;
    };

    void choose(Slot& slot, const std::string& text);
    void clear(Slot& slot);
    void subscribe(Slot& slot);
    void arrived(Slot& slot, const AXEventKeyValueSet* set);
    void report(Slot& slot, bool active, bool initial);
    std::string label_of(const Slot& slot) const;
    static bool parse(const std::string& entry, Slot& slot);
    static std::string source_of(const AXEventKeyValueSet* set, const Slot& slot);
    static void on_event(guint subscription, AXEvent* event, gpointer slot) noexcept;

    App& app_;
    std::string instance_;
    Handle<AXEventHandler, ax_event_handler_free> events_;
    std::array<Slot, SLOTS> slots_;
};
