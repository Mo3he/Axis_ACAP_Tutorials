// Home Assistant (from the IoT track, lesson 3): publishes a discovery
// message, so Home Assistant shows the camera as a device, with a sensor for
// every reading and a binary sensor for every on/off state, by itself.
//
// It uses the MQTT part's settings (Mqtt_BrokerHost, Mqtt_TopicPrefix, ...)
// and points Home Assistant at the topics the MQTT part publishes.
#pragma once

#include <MQTTAsync.h>
#include <string>
#include <vector>

#include "app.h"

// One reading or state, for the discovery message.
struct SignalSpec {
    std::string source;
    std::string name;
    std::string label;
    std::string kind;  // "number", "string" or "state"
    std::string unit;
};

class HomeAssistant final : public Sink {
public:
    HomeAssistant(App& app, const std::string& app_name, const std::string& app_label,
                  std::vector<SignalSpec> signals);
    ~HomeAssistant() override;
    HomeAssistant(const HomeAssistant&)            = delete;
    HomeAssistant& operator=(const HomeAssistant&) = delete;

    void on_message(const Message&) override {}  // it sends no results itself
    void on_settings(const Settings& settings) override;
    void finish(Clock::time_point deadline) override;

private:
    std::string discovery() const;
    void disconnect();
    static void on_connected(void* self, char* cause) noexcept;
    static int on_arrived(void* self, char* topic, int length, MQTTAsync_message* message) noexcept;

    std::string app_name_, app_label_;
    std::vector<SignalSpec> signals_;
    std::string host_, user_, password_, prefix_;
    std::string route_ = "*";  // Mqtt_Send: Home Assistant offers what MQTT sends
    int port_         = 1883;
    MQTTAsync client_ = nullptr;
    std::string topic_, payload_;  // the discovery message; Paho's thread reads them on connect
};
