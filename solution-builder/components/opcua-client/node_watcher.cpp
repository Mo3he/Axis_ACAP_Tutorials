#include "node_watcher.h"

#include <algorithm>
#include <cstdarg>
#include <cstring>
#include <open62541/client_config_default.h>
#include <open62541/client_subscriptions.h>
#include <syslog.h>

static constexpr int TIMEOUT_MS   = 5000;  // for connecting, and for an answer
static constexpr auto RETRY       = std::chrono::seconds(5);   // while the server is away
static constexpr auto NODE_RETRY  = std::chrono::seconds(30);  // for a node the server refused
static constexpr size_t MAX_NODES = 4;
static constexpr int CHECK_MS     = 10000;  // how often to ask the server if it's still there

static std::string trimmed(std::string text) {
    text.erase(0, text.find_first_not_of(" \t"));
    text.erase(text.find_last_not_of(" \t") + 1);
    return text;
}

// open62541's own warnings go to the app's log. When the app ends its
// subscription, answers that are still on the way arrive late: that's
// expected, so it isn't logged.
static void log_to_syslog(void*, UA_LogLevel level, UA_LogCategory, const char* text, va_list args) {
    if (level < UA_LOGLEVEL_ERROR || std::strstr(text, "unknown Subscription")) {
        return;
    }
    UA_String line = UA_STRING_NULL;
    UA_String_vformat(&line, text, args);
    syslog(LOG_WARNING, "Opc: %.*s", static_cast<int>(line.length), reinterpret_cast<const char*>(line.data));
    UA_String_clear(&line);
}

static UA_Logger logger = {log_to_syslog, nullptr, nullptr};

NodeWatcher::NodeWatcher(App& app, std::string instance) : app_(app), instance_(std::move(instance)) {
    registration_.emplace(app.add_worker(*this));
    thread_ = std::jthread([this](std::stop_token stop) { run(stop); });
}

NodeWatcher::~NodeWatcher() {
    stop_and_join();
}

void NodeWatcher::stop_and_join() {
    thread_.request_stop();
    if (thread_.joinable()) {
        thread_.join();
    }
}

// Reads "label=nodeid|label=nodeid" into a list. The separator is | because a
// node ID has a ; in it, and the label ends at the first =.
std::vector<NodeWatcher::NodeSpec> NodeWatcher::parse_nodes(const std::string& text) {
    std::vector<NodeSpec> nodes;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end       = std::min(text.find('|', start), text.size());
        std::string item = trimmed(text.substr(start, end - start));
        start            = end + 1;
        if (item.empty()) {
            continue;
        }
        size_t equals     = std::min(item.find('='), item.size());
        std::string label = trimmed(item.substr(0, equals));
        std::string id    = equals < item.size() ? trimmed(item.substr(equals + 1)) : "";
        if (label.empty() || id.empty()) {
            syslog(LOG_WARNING, "Opc: '%s' left out: write label=nodeid, such as Level=ns=2;s=Tank/Level",
                   item.c_str());
        } else if (nodes.size() == MAX_NODES) {
            syslog(LOG_WARNING, "Opc: %s left out: %zu nodes at most", label.c_str(), MAX_NODES);
        } else {
            nodes.push_back({label, id});
        }
    }
    return nodes;
}

void NodeWatcher::on_settings(const Settings& settings) {
    Config config;
    config.endpoint   = trimmed(settings.text("Opc_Endpoint"));
    config.nodes      = parse_nodes(settings.text("Opc_Nodes"));
    config.publish_ms = settings.number("Opc_PublishMs", 500, 100, 60000);
    {
        std::lock_guard lock(mutex_);
        if (changes_ > 0 && config == config_) {
            return;  // another part's settings changed
        }
        config_ = config;
        changes_++;
    }
    wake_.notify_all();
    if (config.endpoint.empty()) {
        syslog(LOG_INFO, "Opc: no server set (Opc_Endpoint): not connecting");
    } else {
        syslog(LOG_INFO, "Opc: %s, %zu node(s), changes every %d ms", config.endpoint.c_str(), config.nodes.size(),
               config.publish_ms);
    }
}

// --- The worker ----------------------------------------------------------

bool NodeWatcher::settings_changed(unsigned changes) {
    std::lock_guard lock(mutex_);
    return changes_ != changes;
}

// A problem is logged once, not at every try.
void NodeWatcher::problem(const std::string& text) {
    if (text != last_problem_) {
        last_problem_ = text;
        syslog(LOG_WARNING, "Opc: %s", text.c_str());
    }
}

void NodeWatcher::report(bool offline, const std::string& address) {
    if (offline_ == offline && address == address_) {
        return;
    }
    bool first = !offline_;
    offline_   = offline;
    address_   = address;  // another server is news too, even with the same state
    if (!address.empty()) {
        syslog(LOG_INFO, "Opc: server %s (%s)", offline ? "unreachable" : "reachable", address.c_str());
    }
    app_.post(StateChange{instance_, "offline", "OPC UA server unreachable", offline, first, {{"address", address}}});
}

template <typename T>
static bool as_number(const UA_Variant& value, int type, double& number) {
    if (!UA_Variant_hasScalarType(&value, &UA_TYPES[type])) {
        return false;
    }
    number = static_cast<double>(*static_cast<const T*>(value.data));
    return true;
}

// A value of one of the types a PLC uses, as a reading: on/off for a Boolean,
// a number for the others. Nothing for any other type.
static std::optional<Value> to_value(const UA_Variant& v) {
    if (UA_Variant_hasScalarType(&v, &UA_TYPES[UA_TYPES_BOOLEAN])) {
        return static_cast<bool>(*static_cast<const UA_Boolean*>(v.data));
    }
    double n = 0;
    if (as_number<UA_Float>(v, UA_TYPES_FLOAT, n)) {
        // A Float has about 7 digits: 24.8 comes as 24.7999992. Round it to those.
        char text[32];
        g_ascii_formatd(text, sizeof(text), "%.7g", n);
        return g_ascii_strtod(text, nullptr);
    }
    if (as_number<UA_Double>(v, UA_TYPES_DOUBLE, n) || as_number<UA_Int16>(v, UA_TYPES_INT16, n) ||
        as_number<UA_UInt16>(v, UA_TYPES_UINT16, n) || as_number<UA_Int32>(v, UA_TYPES_INT32, n) ||
        as_number<UA_UInt32>(v, UA_TYPES_UINT32, n) || as_number<UA_Int64>(v, UA_TYPES_INT64, n) ||
        as_number<UA_UInt64>(v, UA_TYPES_UINT64, n) || as_number<UA_SByte>(v, UA_TYPES_SBYTE, n) ||
        as_number<UA_Byte>(v, UA_TYPES_BYTE, n)) {
        return n;
    }
    return std::nullopt;
}

// The server sent a new value. Only a Good status with a value this part
// understands counts.
void NodeWatcher::received(Node& node, const UA_DataValue& data) {
    UA_StatusCode status = data.hasStatus ? data.status : UA_STATUSCODE_GOOD;
    std::optional<Value> value;
    if (UA_StatusCode_isGood(status) && data.hasValue) {
        value = to_value(data.value);
    }
    if (!value) {
        no_value(node, UA_StatusCode_isGood(status) ? "isn't a number or on/off"
                                                    : std::string("has status ") + UA_StatusCode_name(status));
        return;
    }
    if (!node.has_value) {  // the first value, and the first after a problem
        syslog(LOG_INFO, "Opc: %s is %s", node.spec.label.c_str(), to_text(*value).c_str());
    }
    node.has_value = true;
    node.text.clear();
    app_.post(Observation{instance_, "node" + std::to_string(node.index + 1), node.spec.label, *value, ""});
}

// There is no good value now. "--" takes the place of the last number, which
// would otherwise stay on the video as if it were still true.
void NodeWatcher::no_value(Node& node, const std::string& why) {
    if (!why.empty() && why != node.text) {
        node.text = why;
        syslog(LOG_WARNING, "Opc: %s (%s) %s", node.spec.label.c_str(), node.spec.id.c_str(), why.c_str());
    }
    if (node.has_value || !why.empty()) {
        app_.post(Observation{instance_, "node" + std::to_string(node.index + 1), node.spec.label,
                              std::string("--"), ""});
    }
    node.has_value = false;
}

// open62541 calls these from UA_Client_run_iterate(), on the worker thread.
// They are C callbacks: an exception must not leave them.
void NodeWatcher::on_data(UA_Client*, UA_UInt32, void*, UA_UInt32, void* node, UA_DataValue* data) noexcept {
    Node& watched = *static_cast<Node*>(node);
    try {
        watched.owner->received(watched, *data);
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "Opc: %s", e.what());
    }
}

void NodeWatcher::on_inactive(UA_Client* client, UA_UInt32, void*) noexcept {
    on_no_answer(client);
}

void NodeWatcher::on_no_answer(UA_Client* client) noexcept {
    static_cast<NodeWatcher*>(UA_Client_getContext(client))->quiet_ = true;
}

// Asks the server to send a node's changes. A refusal, such as
// BadNodeIdUnknown, is about this node only; the others go on.
void NodeWatcher::watch(UA_Client* client, UA_UInt32 subscription, Node& node, const Config& config) {
    UA_MonitoredItemCreateRequest item        = UA_MonitoredItemCreateRequest_default(node.id);
    item.requestedParameters.samplingInterval = config.publish_ms;
    UA_MonitoredItemCreateResult result       = UA_Client_MonitoredItems_createDataChange(
        client, subscription, UA_TIMESTAMPSTORETURN_BOTH, item, &node, on_data, nullptr);
    node.monitored = result.statusCode == UA_STATUSCODE_GOOD;
    if (!node.monitored) {
        no_value(node, std::string("can't be watched: ") + UA_StatusCode_name(result.statusCode));
    }
    UA_MonitoredItemCreateResult_clear(&result);
}

// One connection, from connecting to its end. Returns what went wrong, or
// nothing when the app stops or the settings changed.
std::string NodeWatcher::session(const std::stop_token& stop, const Config& config, unsigned changes, Nodes& nodes) {
    UA_ClientConfig options;
    std::memset(&options, 0, sizeof(options));
    options.logging                        = &logger;
    options.timeout                        = TIMEOUT_MS;
    options.clientContext                  = this;
    // Two ways to notice a server that is gone without a goodbye, such as a
    // power cut. A subscription is quiet for up to ten times Opc_PublishMs
    // when nothing changes, so the first alone could take ten minutes.
    options.subscriptionInactivityCallback = on_inactive;
    options.inactivityCallback             = on_no_answer;
    options.connectivityCheckInterval      = CHECK_MS;
    if (UA_ClientConfig_setDefault(&options) != UA_STATUSCODE_GOOD) {
        return "can't set up the OPC UA client";
    }
    Handle<UA_Client, UA_Client_delete> client(UA_Client_newWithConfig(&options));
    if (!client) {
        return "can't set up the OPC UA client";
    }
    UA_StatusCode status = UA_Client_connect(client.get(), config.endpoint.c_str());
    if (status != UA_STATUSCODE_GOOD) {
        return "can't reach the server at " + config.endpoint + ": " + UA_StatusCode_name(status);
    }
    UA_CreateSubscriptionRequest request   = UA_CreateSubscriptionRequest_default();
    request.requestedPublishingInterval    = config.publish_ms;
    UA_CreateSubscriptionResponse response = UA_Client_Subscriptions_create(client.get(), request, nullptr, nullptr, nullptr);
    const UA_UInt32 subscription           = response.subscriptionId;
    status                                 = response.responseHeader.serviceResult;
    UA_CreateSubscriptionResponse_clear(&response);
    if (status != UA_STATUSCODE_GOOD) {
        return std::string("the server refused a subscription: ") + UA_StatusCode_name(status);
    }
    quiet_ = false;
    last_problem_.clear();
    report(false, config.endpoint);

    using Clock = std::chrono::steady_clock;
    Clock::time_point next_try;  // for the nodes that aren't watched
    while (!stop.stop_requested() && !settings_changed(changes)) {
        if (Clock::now() >= next_try) {
            next_try = Clock::now() + NODE_RETRY;
            for (auto& node : nodes) {
                if (!node->monitored && !UA_NodeId_isNull(&node->id)) {
                    watch(client.get(), subscription, *node, config);
                }
            }
        }
        // Waits up to 100 ms for the server, and calls on_data() for a change.
        status = UA_Client_run_iterate(client.get(), 100);
        UA_SecureChannelState channel;
        UA_SessionState session;
        UA_StatusCode connection;
        UA_Client_getState(client.get(), &channel, &session, &connection);
        if (quiet_ || channel != UA_SECURECHANNELSTATE_OPEN || session != UA_SESSIONSTATE_ACTIVATED) {
            const UA_StatusCode why = status != UA_STATUSCODE_GOOD ? status : connection;
            return "lost the server: " + std::string(quiet_ ? "it stopped sending"
                                                     : why != UA_STATUSCODE_GOOD ? UA_StatusCode_name(why)
                                                                                 : "the connection was closed");
        }
    }
    UA_Client_Subscriptions_deleteSingle(client.get(), subscription);  // so the server stops sending
    UA_Client_disconnect(client.get());
    return "";
}

// Connect, listen, and connect again when the server went away.
void NodeWatcher::run(std::stop_token stop) try {
    while (!stop.stop_requested()) {
        Config config;
        unsigned changes = 0;
        {
            std::unique_lock lock(mutex_);
            wake_.wait(lock, stop, [&] { return changes_ > 0; });
            if (stop.stop_requested()) {
                break;
            }
            config  = config_;
            changes = changes_;
        }
        last_problem_.clear();
        Nodes nodes;
        for (const NodeSpec& spec : config.nodes) {
            nodes.push_back(std::make_unique<Node>(Node{this, nodes.size(), spec}));
            UA_String id = UA_STRING(const_cast<char*>(spec.id.c_str()));
            if (UA_NodeId_parse(&nodes.back()->id, id) != UA_STATUSCODE_GOOD) {
                no_value(*nodes.back(), "isn't a node ID: write it like ns=2;s=Tank/Level");
            }
        }
        while (!stop.stop_requested() && !settings_changed(changes)) {
            if (config.endpoint.empty() || nodes.empty()) {
                if (offline_ == true) {
                    report(false, "");  // not connecting: nothing is unreachable
                }
            } else {
                std::string trouble = session(stop, config, changes, nodes);
                if (trouble.empty()) {
                    break;
                }
                for (auto& node : nodes) {
                    node->monitored = false;
                    no_value(*node, "");
                }
                problem(trouble + "; trying again every " + std::to_string(RETRY.count()) + " s");
                report(true, config.endpoint);
            }
            // Sleeps, but wakes early when the app stops or the settings change.
            std::unique_lock lock(mutex_);
            wake_.wait_for(lock, stop, RETRY, [&] { return changes_ != changes; });
        }
        for (auto& node : nodes) {
            if (!stop.stop_requested()) {
                no_value(*node, "");  // the old settings' numbers don't stay on the video
            }
        }
    }
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Opc: the client stopped: %s", e.what());
}
