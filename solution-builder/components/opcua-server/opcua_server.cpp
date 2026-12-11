#include "opcua_server.h"

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <open62541/server_config_default.h>
#include <stdexcept>
#include <syslog.h>

#define NAMESPACE "https://axis.mohome.net/Axis_ACAP_Tutorial_Industrial"

// A client's write shows in the settings within this time, or it failed.
static constexpr auto WRITE_SHOWS_WITHIN = std::chrono::seconds(5);

// open62541's helpers take char*, but don't change it.
static char* text(const char* s) {
    return const_cast<char*>(s);
}

static UA_LocalizedText localized(const std::string& s) {
    return UA_LOCALIZEDTEXT(text("en-US"), text(s.c_str()));
}

// open62541 logs through a UA_Logger. This one sends its warnings and errors
// to the app's log, formatted with open62541's own formatter.
static void log_to_syslog(void*, UA_LogLevel level, UA_LogCategory, const char* msg, va_list args) noexcept {
    if (level < UA_LOGLEVEL_WARNING) {
        return;
    }
    UA_String line = UA_STRING_NULL;
    UA_String_vformat(&line, msg, args);
    syslog(level >= UA_LOGLEVEL_ERROR ? LOG_ERR : LOG_WARNING, "open62541: %.*s", static_cast<int>(line.length),
           reinterpret_cast<const char*>(line.data));
    UA_String_clear(&line);
}

// A setting that holds a whole number, or nothing.
static std::optional<int> integer_setting(const Settings& settings, const std::string& name) {
    const char* none = "\x1f";  // no setting has this value
    std::string value = settings.text(name, none);
    char* end         = nullptr;
    long number       = std::strtol(value.c_str(), &end, 10);
    if (value == none || value.empty() || *end != '\0' || number < INT32_MIN || number > INT32_MAX) {
        return std::nullopt;
    }
    return static_cast<int>(number);
}

OpcuaServer::OpcuaServer(App& app, std::vector<UaSignal> signals) : app_(app), signals_(std::move(signals)) {
    logger_.log = log_to_syslog;
    start(app_.settings()->number("Opcua_Port", 4840, 1024, 65535));
    timer_ = g_timeout_add(50, on_iterate, this);
}

OpcuaServer::~OpcuaServer() {
    if (timer_) {
        g_source_remove(timer_);
    }
    if (server_) {
        UA_Server_run_shutdown(server_);
        UA_Server_delete(server_);
    }
}

// Starts the server with every result as a variable. If the port is in use,
// the app keeps running, so a new Opcua_Port fixes it.
void OpcuaServer::start(int port) {
    port_ = port;
    UA_ServerConfig config;
    memset(&config, 0, sizeof(config));
    config.logging = &logger_;
    UA_ServerConfig_setMinimal(&config, static_cast<UA_UInt16>(port), nullptr);
    server_ = UA_Server_newWithConfig(&config);
    if (!server_) {
        throw std::runtime_error("Could not create the OPC UA server");
    }
    ns_ = UA_Server_addNamespace(server_, NAMESPACE);

    // The Camera object is an event notifier, under the Server object, so
    // clients that subscribe to events there get the alarms.
    UA_ObjectAttributes camera = UA_ObjectAttributes_default;
    camera.displayName         = localized("Camera");
    camera.description         = localized("The Axis camera this app runs on");
    camera.eventNotifier       = UA_EVENTNOTIFIER_SUBSCRIBE_TO_EVENT;
    camera_                    = UA_NODEID_STRING(ns_, text("Camera"));
    UA_Server_addObjectNode(server_, camera_, UA_NODEID_NUMERIC(0, UA_NS0ID_OBJECTSFOLDER),
                            UA_NODEID_NUMERIC(0, UA_NS0ID_ORGANIZES), UA_QUALIFIEDNAME(ns_, text("Camera")),
                            UA_NODEID_NUMERIC(0, UA_NS0ID_BASEOBJECTTYPE), camera, nullptr, nullptr);
    UA_Server_addReference(server_, UA_NODEID_NUMERIC(0, UA_NS0ID_SERVER), UA_NODEID_NUMERIC(0, UA_NS0ID_HASNOTIFIER),
                           UA_EXPANDEDNODEID_STRING(ns_, text("Camera")), true);
    add_variables();

    UA_StatusCode status = UA_Server_run_startup(server_);
    if (status != UA_STATUSCODE_GOOD) {
        syslog(LOG_ERR, "Could not start the OPC UA server on port %d: %s. Set Opcua_Port to another number.", port,
               UA_StatusCode_name(status));
        UA_Server_delete(server_);  // it never started, so there's nothing to shut down
        server_ = nullptr;
        variables_.clear();
        return;
    }
    syslog(LOG_INFO, "OPC UA server at opc.tcp://<camera>:%d, namespace %s", port, NAMESPACE);
}

// Camera/<source>/<name>: the folders and variables for the results. The
// order and the node IDs are fixed here, so they never move.
void OpcuaServer::add_variables() {
    std::vector<std::string> folders;
    for (const UaSignal& signal : signals_) {
        if (std::find(folders.begin(), folders.end(), signal.source) == folders.end()) {
            folders.push_back(signal.source);
            UA_ObjectAttributes folder = UA_ObjectAttributes_default;
            folder.displayName         = localized(signal.source);
            std::string id             = "Camera/" + signal.source;
            UA_Server_addObjectNode(server_, node_id(id), camera_,
                                    UA_NODEID_NUMERIC(0, UA_NS0ID_ORGANIZES),
                                    UA_QUALIFIEDNAME(ns_, text(signal.source.c_str())),
                                    UA_NODEID_NUMERIC(0, UA_NS0ID_FOLDERTYPE), folder, nullptr, nullptr);
        }
        const bool state = signal.kind == "state";
        const bool words = signal.kind == "string";
        const UA_DataType* type = state ? &UA_TYPES[UA_TYPES_BOOLEAN] : words ? &UA_TYPES[UA_TYPES_STRING]
                                                                              : &UA_TYPES[UA_TYPES_DOUBLE];
        std::string description = state ? signal.label + ": true while it is on"
                                        : signal.label + (signal.unit.empty() ? "" : ", in " + signal.unit);
        UA_VariableAttributes attributes = UA_VariableAttributes_default;
        attributes.displayName           = localized(signal.label);
        attributes.description           = localized(description);
        attributes.dataType              = type->typeId;
        attributes.valueRank             = UA_VALUERANK_SCALAR;
        attributes.accessLevel           = UA_ACCESSLEVELMASK_READ;
        UA_Double number                 = 0;
        UA_Boolean flag                  = false;
        UA_String empty                  = UA_STRING_NULL;
        UA_Variant_setScalar(&attributes.value, state ? static_cast<void*>(&flag)
                                                      : words ? static_cast<void*>(&empty) : &number, type);
        std::string key    = signal.source + "/" + signal.name;
        std::string node   = "Camera/" + key;
        std::string folder = "Camera/" + signal.source;
        UA_NodeId id       = node_id(node);
        UA_StatusCode status = UA_Server_addVariableNode(
            server_, id, node_id(folder),
            UA_NODEID_NUMERIC(0, UA_NS0ID_HASCOMPONENT), UA_QUALIFIEDNAME(ns_, text(signal.name.c_str())),
            UA_NODEID_NUMERIC(0, UA_NS0ID_BASEDATAVARIABLETYPE), attributes, nullptr, nullptr);
        if (status != UA_STATUSCODE_GOOD) {
            syslog(LOG_WARNING, "OPC UA: could not add %s: %s", key.c_str(), UA_StatusCode_name(status));
            continue;
        }
        // No value yet: a client sees that, not a made-up 0.
        UA_DataValue waiting;
        UA_DataValue_init(&waiting);
        waiting.value     = attributes.value;
        waiting.hasValue  = true;
        waiting.hasStatus = true;
        waiting.status    = UA_STATUSCODE_BADWAITINGFORINITIALDATA;
        UA_Server_writeDataValue(server_, id, waiting);
        variables_[key] = {node, signal.kind};
        syslog(LOG_INFO, "OPC UA: Camera/%s = %s (%s%s%s)", key.c_str(), signal.label.c_str(),
               state ? "Boolean" : words ? "String" : "Double", signal.unit.empty() ? "" : ", ", signal.unit.c_str());
    }
}

// Writes a value with the time it was made; the status becomes Good.
void OpcuaServer::write(const UA_NodeId& id, const UA_Variant& value) {
    UA_DataValue data;
    UA_DataValue_init(&data);
    data.value              = value;  // UA_Server_writeDataValue copies it
    data.hasValue           = true;
    data.sourceTimestamp    = UA_DateTime_now();
    data.hasSourceTimestamp = true;
    UA_StatusCode status    = UA_Server_writeDataValue(server_, id, data);
    if (status != UA_STATUSCODE_GOOD) {
        syslog(LOG_WARNING, "OPC UA: could not write a value: %s", UA_StatusCode_name(status));
    }
}

void OpcuaServer::on_message(const Message& message) {
    if (!server_) {
        return;
    }
    auto found = variables_.find(key_of(message));
    if (found == variables_.end()) {
        return;
    }
    UA_Variant value;
    UA_Variant_init(&value);
    UA_Double number  = 0;
    UA_Boolean flag   = false;
    UA_String words   = UA_STRING_NULL;
    std::string saved;
    if (const Observation* reading = std::get_if<Observation>(&message)) {
        if (found->second.kind == "number" && std::holds_alternative<double>(reading->value)) {
            number = std::get<double>(reading->value);
            UA_Variant_setScalar(&value, &number, &UA_TYPES[UA_TYPES_DOUBLE]);
        } else if (found->second.kind == "string" && std::holds_alternative<std::string>(reading->value)) {
            saved = std::get<std::string>(reading->value);
            words = UA_STRING(text(saved.c_str()));
            UA_Variant_setScalar(&value, &words, &UA_TYPES[UA_TYPES_STRING]);
        }
    } else if (const StateChange* state = std::get_if<StateChange>(&message)) {
        if (found->second.kind == "state") {
            flag = state->active;
            UA_Variant_setScalar(&value, &flag, &UA_TYPES[UA_TYPES_BOOLEAN]);
        }
    }
    if (value.type) {
        write(node_id(found->second.node), value);
    }
}

void OpcuaServer::on_settings(const Settings& settings) {
    int port = settings.number("Opcua_Port", 4840, 1024, 65535);
    if (port != port_ && !restarting_) {
        // The port is part of the server's configuration: start again.
        restarting_ = true;
        app_.exit("OPC UA port changed to " + std::to_string(port) + ", restarting", EXIT_SUCCESS);
    }
    pending_.clear();
    sync_writable(settings);

    // A result taken off Opcua_Send gets no more values: it goes back to
    // Bad_WaitingForInitialData, so clients don't take its last value as
    // current. If it comes back on the list, the app hands over a state
    // again at once; a reading comes with its next value.
    Route route(settings.text("Opcua_Send", "*"));
    for (auto& [key, variable] : variables_) {
        bool routed = route.allows(key);
        if (!routed && variable.routed && server_) {
            UA_NodeId id = node_id(variable.node);
            UA_Variant last;
            UA_Variant_init(&last);
            if (UA_Server_readValue(server_, id, &last) == UA_STATUSCODE_GOOD) {  // not when it has no value yet
                UA_DataValue stale;
                UA_DataValue_init(&stale);
                stale.value     = last;
                stale.hasValue  = true;
                stale.hasStatus = true;
                stale.status    = UA_STATUSCODE_BADWAITINGFORINITIALDATA;
                UA_Server_writeDataValue(server_, id, stale);
            }
            UA_Variant_clear(&last);
        }
        variable.routed = routed;
    }
}

// --- Settings a client may change -----------------------------------------------

// The Settings folder holds a variable for each setting in Opcua_Writable
// that holds a whole number; one that left the list goes away.
void OpcuaServer::sync_writable(const Settings& settings) {
    if (!server_) {
        return;
    }
    std::vector<std::string> wanted;
    std::string list = settings.text("Opcua_Writable");
    for (size_t start = 0; start <= list.size();) {
        size_t comma     = std::min(list.find(',', start), list.size());
        std::string name = list.substr(start, comma - start);
        name.erase(0, name.find_first_not_of(' '));
        name.erase(name.find_last_not_of(' ') + 1);
        if (!name.empty() && std::find(wanted.begin(), wanted.end(), name) == wanted.end()) {
            wanted.push_back(name);
        }
        start = comma + 1;
    }
    for (auto it = writable_.begin(); it != writable_.end();) {
        if (std::find(wanted.begin(), wanted.end(), it->first) == wanted.end()) {
            UA_Server_deleteNode(server_, node_id("Camera/Settings/" + it->first), true);
            syslog(LOG_INFO, "OPC UA: %s is no longer writable", it->first.c_str());
            it = writable_.erase(it);
        } else {
            ++it;
        }
    }
    for (const std::string& name : wanted) {
        if (writable_.count(name)) {
            continue;
        }
        std::optional<int> current = integer_setting(settings, name);
        if (!current) {
            syslog(LOG_WARNING, "OPC UA: %s is not a whole-number setting, so it is not writable", name.c_str());
            continue;
        }
        if (writable_.empty()) {
            UA_ObjectAttributes folder = UA_ObjectAttributes_default;
            folder.displayName         = localized("Settings");
            folder.description         = localized("Settings of the app that a client may change");
            UA_Server_addObjectNode(server_, node_id("Camera/Settings"), camera_,
                                    UA_NODEID_NUMERIC(0, UA_NS0ID_ORGANIZES), UA_QUALIFIEDNAME(ns_, text("Settings")),
                                    UA_NODEID_NUMERIC(0, UA_NS0ID_FOLDERTYPE), folder, nullptr, nullptr);
        }
        UA_Int32 value                   = *current;
        UA_VariableAttributes attributes = UA_VariableAttributes_default;
        attributes.displayName           = localized(name);
        attributes.description           = localized("The app's setting " + name + ", a whole number");
        attributes.dataType              = UA_TYPES[UA_TYPES_INT32].typeId;
        attributes.valueRank             = UA_VALUERANK_SCALAR;
        // Some clients, such as Python's asyncua, send the time with each
        // write; that needs TIMESTAMPWRITE too. The app keeps only the value.
        attributes.accessLevel = UA_ACCESSLEVELMASK_READ | UA_ACCESSLEVELMASK_WRITE | UA_ACCESSLEVELMASK_TIMESTAMPWRITE;
        UA_Variant_setScalar(&attributes.value, &value, &UA_TYPES[UA_TYPES_INT32]);
        std::string node = "Camera/Settings/" + name;
        UA_NodeId id     = node_id(node);
        auto entry       = std::make_unique<Writable>(Writable{this, name});
        UA_StatusCode status = UA_Server_addVariableNode(
            server_, id, node_id("Camera/Settings"), UA_NODEID_NUMERIC(0, UA_NS0ID_HASCOMPONENT),
            UA_QUALIFIEDNAME(ns_, text(name.c_str())), UA_NODEID_NUMERIC(0, UA_NS0ID_BASEDATAVARIABLETYPE),
            attributes, entry.get(), nullptr);
        if (status == UA_STATUSCODE_GOOD) {
            // The value is the app's own setting: read and written through these two callbacks.
            UA_CallbackValueSource source = {read_setting, write_setting};
            UA_Server_setVariableNode_callbackValueSource(server_, id, source);
            syslog(LOG_INFO, "OPC UA: Camera/Settings/%s is writable (now %d)", name.c_str(), *current);
            writable_[name] = std::move(entry);
        } else {
            syslog(LOG_WARNING, "OPC UA: could not add Camera/Settings/%s: %s", name.c_str(),
                   UA_StatusCode_name(status));
        }
    }
}

UA_StatusCode OpcuaServer::on_write(const std::string& name, const UA_DataValue& value) {
    if (!value.hasValue || !UA_Variant_hasScalarType(&value.value, &UA_TYPES[UA_TYPES_INT32])) {
        return UA_STATUSCODE_BADTYPEMISMATCH;
    }
    const UA_Int32 number = *static_cast<UA_Int32*>(value.value.data);
    std::string text      = std::to_string(number);
    // Clients often write the same value again and again: saving it again
    // would write the flash and tell every part each time.
    auto pending = pending_.find(name);
    bool waiting = pending != pending_.end() && Clock::now() - pending->second.when <= WRITE_SHOWS_WITHIN;
    if (waiting ? pending->second.value == text : integer_setting(*app_.settings(), name) == number) {
        return UA_STATUSCODE_GOOD;
    }
    pending_[name] = {text, Clock::now()};  // until the settings have it, a read gives it
    app_.set_param(name, text);
    syslog(LOG_INFO, "OPC UA: %s set to %s by a client", name.c_str(), text.c_str());
    return UA_STATUSCODE_GOOD;
}

UA_StatusCode OpcuaServer::read_setting(UA_Server*, const UA_NodeId*, void*, const UA_NodeId*, void* node,
                                        UA_Boolean, const UA_NumericRange*, UA_DataValue* value) noexcept {
    try {
        const Writable& writable = *static_cast<Writable*>(node);
        // A write that hasn't shown in the settings within a few seconds
        // failed to save: the setting's own value is the true one.
        auto pending           = writable.self->pending_.find(writable.name);
        bool waiting = pending != writable.self->pending_.end() &&
                       Clock::now() - pending->second.when <= WRITE_SHOWS_WITHIN;
        std::optional<int> now = waiting ? std::optional<int>(std::atoi(pending->second.value.c_str()))
                                         : integer_setting(*writable.self->app_.settings(), writable.name);
        if (!now) {
            return UA_STATUSCODE_BADINTERNALERROR;
        }
        UA_Int32 number = *now;
        UA_Variant_setScalarCopy(&value->value, &number, &UA_TYPES[UA_TYPES_INT32]);
        value->hasValue = true;
        return UA_STATUSCODE_GOOD;
    } catch (...) {
        return UA_STATUSCODE_BADINTERNALERROR;
    }
}

UA_StatusCode OpcuaServer::write_setting(UA_Server*, const UA_NodeId*, void*, const UA_NodeId*, void* node,
                                         const UA_NumericRange*, const UA_DataValue* value) noexcept {
    try {
        const Writable& writable = *static_cast<Writable*>(node);
        return writable.self->on_write(writable.name, *value);
    } catch (...) {
        return UA_STATUSCODE_BADINTERNALERROR;
    }
}

gboolean OpcuaServer::on_iterate(gpointer self) noexcept {
    try {
        OpcuaServer& server = *static_cast<OpcuaServer*>(self);
        if (server.server_) {
            UA_Server_run_iterate(server.server_, false);
        }
    } catch (...) {
        syslog(LOG_WARNING, "OPC UA: the server failed in its turn");
    }
    return G_SOURCE_CONTINUE;
}
