#include "home_assistant.h"

#include <cctype>
#include <cstdio>
#include <syslog.h>
#include <thread>

static std::string json_string(const std::string& text) {
    std::string out = "\"";
    for (char c : text) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            char escaped[8];
            std::snprintf(escaped, sizeof(escaped), "\\u%04x", c);
            out += escaped;
        } else {
            out += c;
        }
    }
    return out + "\"";
}

// "camera1" -> "axis_camera1": an id Home Assistant accepts.
static std::string device_id(const std::string& prefix) {
    std::string id = "axis_";
    for (char c : prefix) {
        id += std::isalnum(static_cast<unsigned char>(c)) ? c : '_';
    }
    return id;
}

HomeAssistant::HomeAssistant(App& app, const std::string& app_name, const std::string& app_label,
                             std::vector<SignalSpec> signals)
    : app_name_(app_name), app_label_(app_label), signals_(std::move(signals)) {
    (void)app;
}

HomeAssistant::~HomeAssistant() {
    disconnect();
}

// The discovery message, as in IoT lesson 3: the device, its availability
// (the MQTT part's status topic), and one component per reading and state,
// each with the topic the MQTT part publishes it on.
std::string HomeAssistant::discovery() const {
    std::string id = device_id(prefix_);
    std::string components;
    Route route(route_);
    for (const SignalSpec& s : signals_) {
        if (!route.allows(s.source + "/" + s.name)) {
            continue;  // MQTT doesn't send it, so Home Assistant would get nothing
        }
        std::string key   = s.source + "_" + s.name;
        std::string topic = prefix_ + "/" + s.source + "/" + s.name;
        std::string c     = "{\"name\":" + json_string(s.label) + ",\"unique_id\":" + json_string(id + "_" + key) +
                        ",\"state_topic\":" + json_string(topic);
        if (s.kind == "state") {
            // The MQTT part publishes states as {"active":true,...}.
            c += ",\"platform\":\"binary_sensor\",\"value_template\":\"{{ 'ON' if value_json.active else 'OFF' }}\"";
        } else {
            c += ",\"platform\":\"sensor\"";
            if (s.kind == "number") {
                c += ",\"state_class\":\"measurement\"";
            }
            if (!s.unit.empty()) {
                c += ",\"unit_of_measurement\":" + json_string(s.unit);
            }
        }
        components += (components.empty() ? "" : ",") + json_string(key) + ":" + c + "}";
    }
    return "{\"device\":{\"identifiers\":[" + json_string(id) + "],\"name\":" + json_string(app_label_) +
           ",\"manufacturer\":\"Axis Communications\"},\"origin\":{\"name\":" + json_string(app_name_) +
           "},\"availability_topic\":" + json_string(prefix_ + "/status") +
           ",\"qos\":1,\"components\":{" + components + "}}";
}

void HomeAssistant::on_settings(const Settings& settings) {
    std::string host = settings.text("Mqtt_BrokerHost"), user = settings.text("Mqtt_Username");
    std::string password = settings.text("Mqtt_Password"), prefix = settings.text("Mqtt_TopicPrefix", "camera1");
    int port = settings.number("Mqtt_BrokerPort", 1883, 1, 65535);
    std::string route = settings.text("Mqtt_Send", "*");
    if (client_ && host == host_ && user == user_ && password == password_ && prefix == prefix_ && port == port_ &&
        route == route_) {
        return;
    }
    disconnect();
    host_ = host, user_ = user, password_ = password, prefix_ = prefix, port_ = port, route_ = route;
    if (host_.empty()) {
        return;
    }
    topic_   = "homeassistant/device/" + device_id(prefix_) + "/config";
    payload_ = discovery();

    // A client of its own, which only publishes the discovery message each
    // time it connects (so Home Assistant has it after a broker restart).
    std::string uri = "tcp://" + host_ + ":" + std::to_string(port_);
    std::string id  = "acap-" + prefix_ + "-ha";
    if (MQTTAsync_create(&client_, uri.c_str(), id.c_str(), MQTTCLIENT_PERSISTENCE_NONE, nullptr) !=
        MQTTASYNC_SUCCESS) {
        syslog(LOG_ERR, "Home Assistant: could not create the MQTT client");
        client_ = nullptr;
        return;
    }
    MQTTAsync_setCallbacks(client_, this, nullptr, on_arrived, nullptr);
    MQTTAsync_setConnected(client_, this, on_connected);
    MQTTAsync_connectOptions opts = MQTTAsync_connectOptions_initializer;
    opts.keepAliveInterval        = 30;
    opts.cleansession             = 1;
    opts.automaticReconnect       = 1;
    opts.minRetryInterval         = 2;
    opts.maxRetryInterval         = 60;
    if (!user_.empty()) {
        opts.username = user_.c_str();
        opts.password = password_.c_str();
    }
    MQTTAsync_connect(client_, &opts);
}

// On Paho's thread, at every (re)connect. The topic and payload only change
// while no client exists.
void HomeAssistant::on_connected(void* self, char* cause) noexcept {
    (void)cause;
    auto* sink                = static_cast<HomeAssistant*>(self);
    MQTTAsync_message message = MQTTAsync_message_initializer;
    message.payload           = const_cast<char*>(sink->payload_.data());
    message.payloadlen        = static_cast<int>(sink->payload_.size());
    message.qos               = 1;
    message.retained          = 1;
    if (MQTTAsync_sendMessage(sink->client_, sink->topic_.c_str(), &message, nullptr) == MQTTASYNC_SUCCESS) {
        syslog(LOG_INFO, "Home Assistant: published discovery to %s", sink->topic_.c_str());
    }
}

int HomeAssistant::on_arrived(void*, char* topic, int, MQTTAsync_message* message) noexcept {
    MQTTAsync_freeMessage(&message);
    MQTTAsync_free(topic);
    return 1;
}

void HomeAssistant::disconnect() {
    if (!client_) {
        return;
    }
    if (MQTTAsync_isConnected(client_)) {
        MQTTAsync_disconnectOptions opts = MQTTAsync_disconnectOptions_initializer;
        opts.timeout                     = 500;
        MQTTAsync_disconnect(client_, &opts);
        for (int waited = 0; waited < 500 && MQTTAsync_isConnected(client_); waited += 50) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
    MQTTAsync_destroy(&client_);
    client_ = nullptr;
}

void HomeAssistant::finish(Clock::time_point deadline) {
    (void)deadline;
    disconnect();
}
