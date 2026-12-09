#include "mqtt_publish.h"

#include <cstdio>
#include <set>
#include <syslog.h>
#include <thread>

// "a\"b" -> "a\\\"b": text that is safe inside a JSON string.
static std::string json_string(const std::string& text) {
    std::string out = "\"";
    for (char c : text) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char escaped[8];
                    std::snprintf(escaped, sizeof(escaped), "\\u%04x", c);
                    out += escaped;
                } else {
                    out += c;
                }
        }
    }
    return out + "\"";
}

MqttPublish::MqttPublish(App& app) : app_(app) {}

MqttPublish::~MqttPublish() {
    disconnect(0);
}

void MqttPublish::on_settings(const Settings& settings) {
    Config config{settings.text("Mqtt_BrokerHost"), settings.text("Mqtt_Username"),
                  settings.text("Mqtt_Password"), settings.text("Mqtt_TopicPrefix", "camera1"),
                  settings.number("Mqtt_BrokerPort", 1883, 1, 65535)};
    // States Mqtt_Send no longer lets through: not repeated at the next
    // connect, and their retained message is cleared (an empty one).
    Route route(settings.text("Mqtt_Send", "*"));
    std::vector<std::string> dropped;
    {
        std::lock_guard lock(states_mutex_);
        std::erase_if(states_, [&](const auto& state) {
            bool drop = !route.allows(state.first);
            if (drop) {
                dropped.push_back(state.first);
            }
            return drop;
        });
    }
    for (const std::string& name : dropped) {
        publish(config_.prefix + "/" + name, "", true);
    }
    if (client_ && config == config_) {
        return;
    }
    // A clean disconnect doesn't trigger the will: say "offline" under the
    // old prefix first, or it would stay "online" there for good.
    say_offline(Clock::now() + std::chrono::seconds(1));
    disconnect(1000);
    config_ = config;
    sent_.clear();
    connect();
}

void MqttPublish::connect() {
    if (config_.host.empty()) {
        syslog(LOG_INFO, "MQTT: no broker set (Mqtt_BrokerHost)");
        return;
    }
    std::string uri = "tcp://" + config_.host + ":" + std::to_string(config_.port);
    std::string id  = "acap-" + config_.prefix;
    status_topic_   = config_.prefix + "/status";

    MQTTAsync_createOptions create = MQTTAsync_createOptions_initializer;
    create.sendWhileDisconnected   = 1;
    create.maxBufferedMessages     = 100;
    int rc = MQTTAsync_createWithOptions(&client_, uri.c_str(), id.c_str(),
                                         MQTTCLIENT_PERSISTENCE_NONE, nullptr, &create);
    if (rc != MQTTASYNC_SUCCESS) {
        syslog(LOG_ERR, "MQTT: could not create the client for %s (%d)", uri.c_str(), rc);
        client_ = nullptr;
        return;
    }
    MQTTAsync_setCallbacks(client_, this, on_lost, on_arrived, nullptr);
    MQTTAsync_setConnected(client_, this, on_connected);

    MQTTAsync_willOptions will    = MQTTAsync_willOptions_initializer;
    will.topicName                = status_topic_.c_str();
    will.message                  = "offline";
    will.retained                 = 1;
    will.qos                      = 1;
    MQTTAsync_connectOptions opts = MQTTAsync_connectOptions_initializer;
    opts.keepAliveInterval        = 30;
    opts.cleansession             = 1;
    opts.automaticReconnect       = 1;
    opts.minRetryInterval         = 2;
    opts.maxRetryInterval         = 60;
    opts.will                     = &will;
    opts.onFailure                = on_connect_failed;
    opts.context                  = this;
    if (!config_.user.empty()) {
        opts.username = config_.user.c_str();
        opts.password = config_.password.c_str();
    }
    rc = MQTTAsync_connect(client_, &opts);
    if (rc != MQTTASYNC_SUCCESS) {
        syslog(LOG_ERR, "MQTT: could not start connecting to %s (%d)", uri.c_str(), rc);
    } else {
        syslog(LOG_INFO, "MQTT: connecting to %s", uri.c_str());
    }
}

void MqttPublish::disconnect(int timeout_ms) {
    if (!client_) {
        return;
    }
    if (MQTTAsync_isConnected(client_)) {
        MQTTAsync_disconnectOptions opts = MQTTAsync_disconnectOptions_initializer;
        opts.timeout                     = timeout_ms;
        MQTTAsync_disconnect(client_, &opts);
        // The disconnect runs on Paho's thread; give it the time it was promised.
        for (int waited = 0; waited < timeout_ms && MQTTAsync_isConnected(client_); waited += 50) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
    MQTTAsync_destroy(&client_);
    client_ = nullptr;
}

MQTTAsync_token MqttPublish::publish(const std::string& topic, const std::string& payload,
                                     bool retained) {
    if (!client_) {
        return 0;
    }
    MQTTAsync_message message     = MQTTAsync_message_initializer;
    message.payload               = const_cast<char*>(payload.data());  // Paho copies it
    message.payloadlen            = static_cast<int>(payload.size());
    message.qos                   = 1;
    message.retained              = retained;
    MQTTAsync_responseOptions opts = MQTTAsync_responseOptions_initializer;
    int rc = MQTTAsync_sendMessage(client_, topic.c_str(), &message, &opts);
    if (rc != MQTTASYNC_SUCCESS) {
        syslog(LOG_WARNING, "MQTT: could not send to %s (%d)", topic.c_str(), rc);
        return 0;
    }
    return opts.token;
}

// --- Listening, for other parts -------------------------------------------

Registration MqttPublish::subscribe(std::string filter, Handler handler) {
    std::multimap<std::string, Handler>::iterator it;
    {
        std::lock_guard lock(handlers_mutex_);
        it = handlers_.emplace(filter, std::move(handler));
    }
    // Connected already: subscribe now. Otherwise on_connected() does.
    if (client_ && MQTTAsync_isConnected(client_)) {
        std::string topic = config_.prefix + "/" + filter;
        MQTTAsync_subscribe(client_, topic.c_str(), 1, nullptr);
    }
    return Registration([this, it] {
        std::lock_guard lock(handlers_mutex_);
        handlers_.erase(it);
    });
}

// Ask the broker for every topic a part listens to. A clean session forgets
// them when the connection goes, so this runs on every (re)connect.
void MqttPublish::subscribe_all() {
    std::set<std::string> filters;
    {
        std::lock_guard lock(handlers_mutex_);
        for (const auto& [filter, handler] : handlers_) {
            filters.insert(filter);
        }
    }
    for (const std::string& filter : filters) {
        std::string topic = config_.prefix + "/" + filter;
        int rc            = MQTTAsync_subscribe(client_, topic.c_str(), 1, nullptr);
        if (rc != MQTTASYNC_SUCCESS) {
            syslog(LOG_WARNING, "MQTT: could not subscribe to %s (%d)", topic.c_str(), rc);
        } else {
            syslog(LOG_INFO, "MQTT: listening on %s", topic.c_str());
        }
    }
}

// "set/#" matches "set/Overlay_Title"; any other filter only itself.
static bool matches(const std::string& filter, const std::string& topic) {
    if (filter.ends_with("#")) {
        return topic.starts_with(filter.substr(0, filter.size() - 1));
    }
    return topic == filter;
}

void MqttPublish::on_message(const Message& message) {
    if (const Observation* reading = std::get_if<Observation>(&message)) {
        std::string topic = config_.prefix + "/" + reading->source + "/" + reading->name;
        std::string value = to_text(reading->value);
        auto [it, added]  = sent_.try_emplace(topic, value);
        if (added || it->second != value) {
            it->second = value;
            publish(topic, value, false);
        }
    } else if (const StateChange* state = std::get_if<StateChange>(&message)) {
        std::string json = std::string("{\"active\":") + (state->active ? "true" : "false");
        for (const auto& [key, value] : state->data) {
            json += "," + json_string(key) + ":" + json_string(value);
        }
        json += "}";
        std::string key = state->source + "/" + state->name;
        {
            std::lock_guard lock(states_mutex_);
            states_[key] = json;
        }
        publish(config_.prefix + "/" + key, json, true);
    }
}

// Say "offline" ourselves (a clean disconnect doesn't trigger the will), and
// wait, up to the deadline, until the broker has it.
void MqttPublish::say_offline(Clock::time_point deadline) {
    if (!client_ || !MQTTAsync_isConnected(client_)) {
        return;
    }
    MQTTAsync_token token = publish(status_topic_, "offline", true);
    auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
    if (token && left.count() > 0) {
        MQTTAsync_waitForCompletion(client_, token, left.count());
    }
}

void MqttPublish::finish(Clock::time_point deadline) {
    say_offline(deadline);
    disconnect(500);
}

// --- Paho callbacks: they run on Paho's threads -----------------------------

void MqttPublish::on_connected(void* self, char* cause) noexcept {
    (void)cause;
    auto* sink = static_cast<MqttPublish*>(self);
    syslog(LOG_INFO, "MQTT: connected");
    try {
        // MQTTAsync_sendMessage may be called from any thread. The prefix
        // only changes while no client exists, so reading it here is safe.
        sink->publish(sink->status_topic_, "online", true);
        std::map<std::string, std::string> states;
        {
            std::lock_guard lock(sink->states_mutex_);
            states = sink->states_;
        }
        for (const auto& [key, json] : states) {
            sink->publish(sink->config_.prefix + "/" + key, json, true);
        }
        sink->subscribe_all();
    } catch (...) {
    }
}

void MqttPublish::on_connect_failed(void* self, MQTTAsync_failureData* response) noexcept {
    (void)self;
    syslog(LOG_WARNING, "MQTT: could not connect (%d%s%s), trying again",
           response ? response->code : 0, response && response->message ? ": " : "",
           response && response->message ? response->message : "");
}

void MqttPublish::on_lost(void* self, char* cause) noexcept {
    (void)self;
    syslog(LOG_WARNING, "MQTT: connection lost (%s), reconnecting", cause ? cause : "?");
}

// A message on a topic a part listens to: hand it to that part, here on
// Paho's thread, and free Paho's copy.
int MqttPublish::on_arrived(void* self, char* topic, int length, MQTTAsync_message* message) noexcept {
    auto* sink = static_cast<MqttPublish*>(self);
    try {
        std::string full  = length > 0 ? std::string(topic, length) : std::string(topic);
        std::string start = sink->config_.prefix + "/";
        if (full.starts_with(start)) {
            std::string below = full.substr(start.size());
            std::string payload(static_cast<const char*>(message->payload), message->payloadlen);
            std::lock_guard lock(sink->handlers_mutex_);
            for (const auto& [filter, handler] : sink->handlers_) {
                if (matches(filter, below)) {
                    handler(below, payload);
                }
            }
        }
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "MQTT: could not handle a message: %s", e.what());
    }
    MQTTAsync_freeMessage(&message);
    MQTTAsync_free(topic);
    return 1;  // handled: Paho may forget it
}
