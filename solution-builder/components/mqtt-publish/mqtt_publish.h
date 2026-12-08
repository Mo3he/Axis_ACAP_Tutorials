// MQTT (from the IoT track, lesson 2): publishes every reading and state.
//
// Settings (prefix Mqtt_): BrokerHost, BrokerPort, Username, Password,
// TopicPrefix.
//
// Topics:
//   <prefix>/status                   "online" / "offline" (retained; the
//                                     broker sends "offline" if the app vanishes)
//   <prefix>/<source>/<name>          a reading, as plain text, when it changes
//   <prefix>/<source>/<name>          a state, as JSON, retained:
//                                     {"active":true,"seen_color":"#..."}
//                                     sent again on every (re)connect, so a
//                                     broker that was away still gets it
//
// It uses Paho's asynchronous client: connecting and sending happen on
// Paho's own threads, so a slow or missing broker never holds up the video
// or the overlay. While disconnected, up to 100 messages wait.
//
// Other parts can listen too, with subscribe(): MQTT commands does.
#pragma once

#include <MQTTAsync.h>
#include <functional>
#include <map>
#include <mutex>
#include <string>

#include "app.h"

class MqttPublish final : public Sink {
public:
    explicit MqttPublish(App& app);
    ~MqttPublish() override;
    MqttPublish(const MqttPublish&)            = delete;
    MqttPublish& operator=(const MqttPublish&) = delete;

    void on_message(const Message& message) override;
    void on_settings(const Settings& settings) override;
    void finish(Clock::time_point deadline) override;

    // Gets the topic below the prefix, such as "set/Overlay_Title", and the
    // payload. It runs on Paho's thread: it may only do what is safe from any
    // thread, such as App::set_param() and App::post().
    using Handler = std::function<void(const std::string& topic, const std::string& payload)>;
    // Listen to <prefix>/<filter>, such as "set/#" ("#" at the end: anything
    // below), now and after every reconnect, until the Registration goes.
    // Main thread.
    [[nodiscard]] Registration subscribe(std::string filter, Handler handler);

private:
    struct Config {
        std::string host, user, password, prefix;
        int port = 1883;
        bool operator==(const Config&) const = default;
    };

    void connect();
    void subscribe_all();
    void say_offline(Clock::time_point deadline);
    void disconnect(int timeout_ms);
    MQTTAsync_token publish(const std::string& topic, const std::string& payload, bool retained);

    static void on_connected(void* self, char* cause) noexcept;
    static void on_connect_failed(void* self, MQTTAsync_failureData* response) noexcept;
    static void on_lost(void* self, char* cause) noexcept;
    static int on_arrived(void* self, char* topic, int length, MQTTAsync_message* message) noexcept;

    App& app_;
    Config config_;
    MQTTAsync client_ = nullptr;
    std::string status_topic_;
    std::map<std::string, std::string> sent_;  // topic -> last payload (readings)
    // "source/name" -> state JSON. Paho's thread reads it on (re)connect.
    std::mutex states_mutex_;
    std::map<std::string, std::string> states_;
    // What other parts listen to. Paho's thread calls the handlers with the
    // lock held, so a Registration that goes waits for a call in progress.
    std::mutex handlers_mutex_;
    std::multimap<std::string, Handler> handlers_;  // filter -> handler
};
