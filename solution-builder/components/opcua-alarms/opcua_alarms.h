// OPC UA alarms (from the Industrial track, lesson 7): each on/off state the
// OPC UA server part lets through becomes an alarm in its alarm list, an OPC
// UA OffNormalAlarm under the Camera object:
//
//   - the alarm is active while the state is on, with the message
//     "<label> is on", a severity and the time
//   - it stays on the list until an operator acknowledges it, even after the
//     state went off ("<label> is off")
//
// Alarms are made the first time the state is reported. They use the OPC UA
// server part's server, on the main loop, so the app changes them directly.
//
// Settings (prefix Alarms_):
//   Send      which states become alarms (the route)
//   Severity  the alarms' severity, 1 to 1000
#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "app.h"
#include "opcua_server.h"

// One state that can become an alarm: which part reports it, its name, what
// people call it, and its details (not used here).
struct AlarmStateSpec {
    std::string source;
    std::string name;
    std::string label;
    std::vector<std::string> data;
};

class OpcuaAlarms final : public Sink {
public:
    OpcuaAlarms(App& app, OpcuaServer& opcua, std::vector<AlarmStateSpec> states);
    ~OpcuaAlarms() override;
    OpcuaAlarms(const OpcuaAlarms&)            = delete;
    OpcuaAlarms& operator=(const OpcuaAlarms&) = delete;

    void on_message(const Message& message) override;
    void on_settings(const Settings& settings) override;

private:
    struct Alarm {
        OpcuaAlarms* self = nullptr;
        std::string key;    // "source/name"
        std::string label;
        UA_NodeId condition = UA_NODEID_NULL;
        bool active         = false;
        bool acked          = true;  // nothing to acknowledge yet
    };

    Alarm* make_alarm(const std::string& key, const std::string& label);
    void set_field(Alarm& alarm, const char* field, const void* value, const UA_DataType* type);
    void set_state(Alarm& alarm, const char* state, bool on);
    void set_message(Alarm& alarm, const std::string& message);
    void stamp(Alarm& alarm);
    void raise(Alarm& alarm);
    void end(Alarm& alarm);
    void acknowledged(Alarm& alarm);
    static UA_StatusCode on_acknowledged(UA_Server* server, const UA_NodeId* condition) noexcept;

    OpcuaServer& opcua_;
    std::vector<AlarmStateSpec> states_;
    UA_UInt16 severity_ = 500;
    std::map<std::string, std::unique_ptr<Alarm>> alarms_;  // by "source/name"
};
