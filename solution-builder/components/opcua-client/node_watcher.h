// OPC UA client (from the Industrial track, lesson 9): the app connects to an
// OPC UA server, such as a PLC or a SCADA system, and subscribes to named
// nodes. The server then sends each change, so the app doesn't ask again and
// again. It only reads: it never writes to the server.
//
// Settings (prefix Opc_):
//   Endpoint   the server's address, such as opc.tcp://192.168.2.12:4840;
//              empty: don't connect
//   Nodes      label=nodeid, separated by |, up to four, such as
//              Level=ns=2;s=Tank/Level|Temp=ns=2;s=Tank/Temperature
//   PublishMs  how often the server may send changes, 100 to 60000
//
// Reports the readings "node1" to "node4", in the order of Nodes, each with
// its label, and the state "offline": on while the server can't be reached.
// A value the server marks as not Good becomes "--": it's never shown as a
// number. The connection has no login and no encryption, as in the lesson.
//
// Connecting can block, which the main loop must never do, so a worker thread
// has the connection and hands the values over with App::post().
#pragma once

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <open62541/client.h>

#include "app.h"

class NodeWatcher final : public Source, public Worker {
public:
    NodeWatcher(App& app, std::string instance);
    ~NodeWatcher() override;
    NodeWatcher(const NodeWatcher&)            = delete;
    NodeWatcher& operator=(const NodeWatcher&) = delete;

    void on_settings(const Settings& settings) override;
    void stop_and_join() override;

private:
    struct NodeSpec {
        std::string label, id;
        bool operator==(const NodeSpec&) const = default;
    };
    struct Config {
        std::string endpoint;
        std::vector<NodeSpec> nodes;
        int publish_ms = 500;
        bool operator==(const Config&) const = default;
    };
    // One watched node. open62541 keeps a pointer to it, so it never moves.
    struct Node {
        NodeWatcher* owner;
        size_t index;
        NodeSpec spec;
        UA_NodeId id      = UA_NODEID_NULL;
        bool monitored    = false;  // the server accepted the subscription to it
        bool has_value    = false;  // the last report was a number
        std::string text{};         // what the log says about it now
        ~Node() { UA_NodeId_clear(&id); }
    };
    using Nodes = std::vector<std::unique_ptr<Node>>;

    static std::vector<NodeSpec> parse_nodes(const std::string& text);
    static void on_data(UA_Client* client, UA_UInt32 subscription, void* context, UA_UInt32 item, void* node,
                        UA_DataValue* data) noexcept;
    static void on_inactive(UA_Client* client, UA_UInt32 subscription, void* context) noexcept;
    static void on_no_answer(UA_Client* client) noexcept;

    void run(std::stop_token stop);
    std::string session(const std::stop_token& stop, const Config& config, unsigned changes, Nodes& nodes);
    void watch(UA_Client* client, UA_UInt32 subscription, Node& node, const Config& config);
    void received(Node& node, const UA_DataValue& data);
    void no_value(Node& node, const std::string& why);
    bool settings_changed(unsigned changes);
    void report(bool offline, const std::string& address);
    void problem(const std::string& text);

    App& app_;
    std::string instance_;
    std::optional<Registration> registration_;  // so the app stops the worker before the sinks finish

    std::mutex mutex_;  // guards config_ and changes_
    std::condition_variable_any wake_;
    Config config_;
    unsigned changes_ = 0;

    // The worker's own.
    std::optional<bool> offline_;  // the state last reported
    std::string address_;          // and the address it was about
    std::string last_problem_;     // so one problem is logged once, not at every try
    bool quiet_ = false;           // the server stopped sending
    std::jthread thread_;
};
