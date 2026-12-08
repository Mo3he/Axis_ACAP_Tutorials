// MQTT commands (from the IoT track, lesson 4): takes commands from the
// broker, such as from Home Assistant, through the MQTT part's connection.
//
//   <prefix>/set/<Setting> <value>   changes a setting of the app, such as
//                                    camera1/set/Overlay_Title "Gate 2"
//   <prefix>/set/alarm ON|OFF        turns the state "Alarm" on or off; the
//                                    MQTT part publishes it, and the camera
//                                    events part makes it a camera event
//
// Settings (prefix Commands_):
//   Allowed  which settings may be changed: "*" for all but the MQTT
//            settings and passwords, or a list such as
//            "Overlay_Title,Sys_IntervalSeconds"; empty: none
#pragma once

#include <atomic>
#include <optional>
#include <string>

#include "app.h"
#include "mqtt_publish.h"

class MqttCommands final : public Sink {
public:
    MqttCommands(App& app, MqttPublish& mqtt, std::string instance);
    MqttCommands(const MqttCommands&)            = delete;
    MqttCommands& operator=(const MqttCommands&) = delete;

    void on_message(const Message&) override {}  // it takes commands, not results

private:
    void command(const std::string& topic, const std::string& payload);
    static bool allowed(const Settings& settings, const std::string& name);

    App& app_;
    std::string instance_;
    std::atomic<bool> alarm_{false};
    std::optional<Registration> listening_;  // last: it goes first, and the commands stop
};
