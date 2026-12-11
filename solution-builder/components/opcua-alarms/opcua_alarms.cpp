#include "opcua_alarms.h"

#include <syslog.h>

// open62541's helpers take char*, but don't change it.
static char* text(const char* s) {
    return const_cast<char*>(s);
}

OpcuaAlarms::OpcuaAlarms(App& app, OpcuaServer& opcua, std::vector<AlarmStateSpec> states)
    : opcua_(opcua), states_(std::move(states)) {
    (void)app;
    if (!opcua_.server()) {
        syslog(LOG_WARNING, "Alarms: the OPC UA server is not running, so there are no alarms");
    }
    for (const AlarmStateSpec& state : states_) {
        syslog(LOG_INFO, "Alarms: %s/%s (%s) becomes an alarm when it is reported", state.source.c_str(),
               state.name.c_str(), state.label.c_str());
    }
}

OpcuaAlarms::~OpcuaAlarms() {
    // The server may still answer a client, such as an Acknowledge, while it
    // shuts down: no alarm node may point to an alarm that is gone.
    for (const auto& [key, alarm] : alarms_) {
        if (UA_Server* server = opcua_.server()) {
            UA_Server_setNodeContext(server, alarm->condition, nullptr);
        }
        UA_NodeId_clear(&alarm->condition);  // the server made a copy of its ID for us
    }
}

void OpcuaAlarms::on_settings(const Settings& settings) {
    // A state taken off Alarms_Send gets no more messages: its alarm ends
    // now, or it would say "is on" until the app restarts. If it comes back
    // on the list, the app hands over its state, which raises it again.
    Route route(settings.text("Alarms_Send", "*"));
    for (const auto& [key, alarm] : alarms_) {
        if (!route.allows(key)) {
            end(*alarm);
        }
    }
    UA_UInt16 severity = static_cast<UA_UInt16>(settings.number("Alarms_Severity", 500, 1, 1000));
    if (severity == severity_) {
        return;
    }
    severity_ = severity;
    for (const auto& [key, alarm] : alarms_) {
        set_field(*alarm, "Severity", &severity_, &UA_TYPES[UA_TYPES_UINT16]);
    }
    syslog(LOG_INFO, "Alarms: severity %u", severity_);
}

// --- The alarms ---------------------------------------------------------------

// A field of an alarm, such as its Message or Retain.
void OpcuaAlarms::set_field(Alarm& alarm, const char* field, const void* value, const UA_DataType* type) {
    UA_Variant v;
    UA_Variant_setScalar(&v, const_cast<void*>(value), type);
    UA_StatusCode status = UA_Server_setConditionField(opcua_.server(), alarm.condition, &v,
                                                       UA_QUALIFIEDNAME(0, text(field)));
    if (status != UA_STATUSCODE_GOOD) {
        syslog(LOG_WARNING, "Alarms: could not set %s of %s: %s", field, alarm.label.c_str(),
               UA_StatusCode_name(status));
    }
}

// The true or false of a state, such as ActiveState: its Id. The server
// changes the state's text to match, and may send an event, with the time of
// the written value as the event's Time: so the value carries one.
void OpcuaAlarms::set_state(Alarm& alarm, const char* state, bool on) {
    UA_QualifiedName path[2]  = {UA_QUALIFIEDNAME(0, text(state)), UA_QUALIFIEDNAME(0, text("Id"))};
    UA_BrowsePathResult found = UA_Server_browseSimplifiedBrowsePath(opcua_.server(), alarm.condition, 2, path);
    UA_StatusCode status      = found.statusCode;
    if (status == UA_STATUSCODE_GOOD && found.targetsSize > 0) {
        UA_Boolean id = on;
        UA_DataValue value;
        UA_DataValue_init(&value);
        UA_Variant_setScalar(&value.value, &id, &UA_TYPES[UA_TYPES_BOOLEAN]);
        value.hasValue           = true;
        value.sourceTimestamp    = UA_DateTime_now();
        value.hasSourceTimestamp = true;
        status = UA_Server_writeDataValue(opcua_.server(), found.targets[0].targetId.nodeId, value);
    }
    UA_BrowsePathResult_clear(&found);
    if (status != UA_STATUSCODE_GOOD) {
        syslog(LOG_WARNING, "Alarms: could not set %s of %s: %s", state, alarm.label.c_str(),
               UA_StatusCode_name(status));
    }
}

void OpcuaAlarms::set_message(Alarm& alarm, const std::string& message) {
    UA_LocalizedText m = UA_LOCALIZEDTEXT(text("en-US"), text(message.c_str()));
    set_field(alarm, "Message", &m, &UA_TYPES[UA_TYPES_LOCALIZEDTEXT]);
}

// The time of the event about to be sent. The server leaves Time and
// ReceiveTime at 0 (year 1601) unless the app sets them.
void OpcuaAlarms::stamp(Alarm& alarm) {
    UA_DateTime now = UA_DateTime_now();
    set_field(alarm, "Time", &now, &UA_TYPES[UA_TYPES_DATETIME]);
    set_field(alarm, "ReceiveTime", &now, &UA_TYPES[UA_TYPES_DATETIME]);
}

// One OffNormalAlarm for a state, under Camera, enabled, with its severity.
OpcuaAlarms::Alarm* OpcuaAlarms::make_alarm(const std::string& key, const std::string& label) {
    auto alarm   = std::make_unique<Alarm>();
    alarm->self  = this;
    alarm->key   = key;
    alarm->label = label;
    std::string id = "Alarm/" + key;
    UA_StatusCode status = UA_Server_createCondition(
        opcua_.server(), UA_NODEID_STRING(opcua_.ns(), text(id.c_str())),
        UA_NODEID_NUMERIC(0, UA_NS0ID_OFFNORMALALARMTYPE), UA_QUALIFIEDNAME(opcua_.ns(), text(label.c_str())),
        opcua_.camera(), UA_NODEID_NUMERIC(0, UA_NS0ID_HASCOMPONENT), &alarm->condition);
    if (status != UA_STATUSCODE_GOOD) {
        syslog(LOG_WARNING, "Alarms: could not create the alarm for %s: %s", label.c_str(),
               UA_StatusCode_name(status));
        return nullptr;
    }
    UA_Server_setNodeContext(opcua_.server(), alarm->condition, alarm.get());
    set_field(*alarm, "Severity", &severity_, &UA_TYPES[UA_TYPES_UINT16]);
    set_state(*alarm, "EnabledState", true);
    UA_Server_setConditionTwoStateVariableCallback(opcua_.server(), alarm->condition, opcua_.camera(), false,
                                                   on_acknowledged, UA_ENTERING_ACKEDSTATE);
    syslog(LOG_INFO, "Alarms: made the alarm %s (severity %u)", label.c_str(), severity_);
    return (alarms_[key] = std::move(alarm)).get();
}

// The alarm goes active. Retain puts it on the clients' alarm lists, and it
// needs a new acknowledgement. Setting ActiveState true makes the server send
// the event: the alarm, with its time, severity and message.
void OpcuaAlarms::raise(Alarm& alarm) {
    if (alarm.active) {
        return;
    }
    UA_Boolean retain = true;
    set_message(alarm, alarm.label + " is on");
    set_field(alarm, "Retain", &retain, &UA_TYPES[UA_TYPES_BOOLEAN]);
    set_state(alarm, "AckedState", false);
    alarm.acked  = false;
    alarm.active = true;
    stamp(alarm);
    set_state(alarm, "ActiveState", true);
    syslog(LOG_INFO, "Alarms: %s is on", alarm.label.c_str());
}

// The alarm goes inactive. It stays on the lists (Retain) until it has been
// acknowledged. The server sends no event for this change by itself, so the
// app does.
void OpcuaAlarms::end(Alarm& alarm) {
    if (!alarm.active) {
        return;
    }
    UA_Boolean retain = !alarm.acked;
    alarm.active      = false;
    set_state(alarm, "ActiveState", false);
    set_message(alarm, alarm.label + " is off");
    set_field(alarm, "Retain", &retain, &UA_TYPES[UA_TYPES_BOOLEAN]);
    stamp(alarm);
    UA_Server_triggerConditionEvent(opcua_.server(), alarm.condition, opcua_.camera(), nullptr);
    syslog(LOG_INFO, "Alarms: %s is off%s", alarm.label.c_str(), alarm.acked ? "" : ", waiting to be acknowledged");
}

void OpcuaAlarms::on_message(const Message& message) {
    const StateChange* state = std::get_if<StateChange>(&message);
    if (!state || !opcua_.server()) {
        return;
    }
    std::string key = key_of(message);
    auto found      = alarms_.find(key);
    Alarm* alarm    = found != alarms_.end() ? found->second.get() : make_alarm(key, state->label);
    if (!alarm) {
        return;
    }
    // A renamed state (a lamp, an event slot) says its new name; the
    // alarm's browse name stays as it was made.
    alarm->label = state->label;
    if (state->active) {
        raise(*alarm);
    } else {
        end(*alarm);
    }
}

// An operator acknowledged the alarm. The server has set AckedState and the
// message "The alarm was acknowledged", and sends the event after this. If the
// state is already off, the alarm leaves the lists.
void OpcuaAlarms::acknowledged(Alarm& alarm) {
    alarm.acked = true;
    stamp(alarm);
    if (!alarm.active) {
        UA_Boolean retain = false;
        set_field(alarm, "Retain", &retain, &UA_TYPES[UA_TYPES_BOOLEAN]);
    }
    syslog(LOG_INFO, "Alarms: %s acknowledged%s", alarm.label.c_str(), alarm.active ? ", still active" : "");
}

UA_StatusCode OpcuaAlarms::on_acknowledged(UA_Server* server, const UA_NodeId* condition) noexcept {
    try {
        void* context = nullptr;
        UA_Server_getNodeContext(server, *condition, &context);
        if (context) {
            Alarm& alarm = *static_cast<Alarm*>(context);
            alarm.self->acknowledged(alarm);
        }
    } catch (...) {
        syslog(LOG_WARNING, "Alarms: could not handle an acknowledgement");
    }
    return UA_STATUSCODE_GOOD;
}
