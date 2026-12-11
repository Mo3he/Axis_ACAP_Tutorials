// OPC UA server (from the Industrial track, lessons 3 and 5): offers the
// camera's results in an OPC UA address space, for SCADA systems and other
// OPC UA clients:
//
//   Objects
//   └── Camera
//       ├── <source>        one folder for each part that reports results
//       │   ├── <name>      Double (a number), String (text) or Boolean (a state)
//       │   └── ...
//       └── Settings        integer settings a client may change (Opcua_Writable)
//
// A variable has the Bad_WaitingForInitialData status until its first value.
// The server runs on the main loop: every 50 ms it gets a turn, without
// waiting, so it needs no thread. The OPC UA alarms part uses the same server.
//
// Settings (prefix Opcua_):
//   Port      the TCP port to listen on; a new one restarts the app
//   Send      which results are offered (the route)
//   Writable  integer settings of the app, such as Threshold_Level, that a
//             client may read and write, separated by commas
#pragma once

#include <glib.h>
#include <map>
#include <memory>
#include <open62541/plugin/log.h>
#include <open62541/server.h>
#include <string>
#include <vector>

#include "app.h"

// One reading or state, which becomes a variable. kind is "number",
// "string" or "state".
struct UaSignal {
    std::string source;
    std::string name;
    std::string label;
    std::string kind;
    std::string unit;
};

class OpcuaServer final : public Sink {
public:
    OpcuaServer(App& app, std::vector<UaSignal> signals);
    ~OpcuaServer() override;
    OpcuaServer(const OpcuaServer&)            = delete;
    OpcuaServer& operator=(const OpcuaServer&) = delete;

    void on_message(const Message& message) override;
    void on_settings(const Settings& settings) override;

    // For the alarms part. Main thread only. server() is null if the server
    // could not start (the port is in use).
    UA_Server* server() const { return server_; }
    UA_UInt16 ns() const { return ns_; }
    const UA_NodeId& camera() const { return camera_; }

private:
    struct Variable {
        std::string node;  // the node's ID text, below Camera/
        std::string kind;
        bool routed = true;  // Opcua_Send lets it through
    };
    struct Pending {
        std::string value;
        Clock::time_point when;
    };
    struct Writable {
        OpcuaServer* self;
        std::string name;
    };

    // A node ID in our namespace. It points into the text, which must outlive it.
    UA_NodeId node_id(const std::string& text) const {
        return UA_NODEID_STRING(ns_, const_cast<char*>(text.c_str()));
    }
    void start(int port);
    void add_variables();
    void write(const UA_NodeId& id, const UA_Variant& value);
    void sync_writable(const Settings& settings);
    UA_StatusCode on_write(const std::string& name, const UA_DataValue& value);

    static gboolean on_iterate(gpointer self) noexcept;
    static UA_StatusCode read_setting(UA_Server*, const UA_NodeId*, void*, const UA_NodeId*, void* node,
                                      UA_Boolean, const UA_NumericRange*, UA_DataValue* value) noexcept;
    static UA_StatusCode write_setting(UA_Server*, const UA_NodeId*, void*, const UA_NodeId*, void* node,
                                       const UA_NumericRange*, const UA_DataValue* value) noexcept;

    App& app_;
    std::vector<UaSignal> signals_;
    UA_Logger logger_{};
    UA_Server* server_ = nullptr;
    UA_UInt16 ns_      = 0;
    UA_NodeId camera_  = UA_NODEID_NULL;
    int port_          = 0;
    bool restarting_   = false;
    guint timer_       = 0;
    std::map<std::string, Variable> variables_;  // by "source/name"
    std::map<std::string, std::unique_ptr<Writable>> writable_;  // by setting name
    std::map<std::string, Pending> pending_;  // written by a client, not yet in the settings
};
