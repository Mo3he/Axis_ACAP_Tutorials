#include "mqtt_commands.h"

#include <syslog.h>

MqttCommands::MqttCommands(App& app, MqttPublish& mqtt, std::string instance)
    : app_(app), instance_(std::move(instance)) {
    // The alarm starts off: say so, for the parts that show or send states.
    app_.post(StateChange{instance_, "alarm", "Alarm", false, true, {}});
    listening_.emplace(mqtt.subscribe("set/#", [this](const std::string& topic, const std::string& payload) {
        command(topic, payload);
    }));
}

// Any setting the app has, except the MQTT connection itself (a wrong value
// would cut the line the commands come on) and passwords. Or only the ones
// listed in Commands_Allowed.
bool MqttCommands::allowed(const Settings& settings, const std::string& name) {
    std::string list = settings.text("Commands_Allowed", "*");
    if (list == "*") {
        return !name.starts_with("Mqtt_") && name.find("Password") == std::string::npos;
    }
    gchar** names = g_strsplit(list.c_str(), ",", -1);
    bool found    = false;
    for (gchar** item = names; *item && !found; item++) {
        found = name == g_strstrip(*item);
    }
    g_strfreev(names);
    return found;
}

// Runs on Paho's thread, as Paho's callbacks do. Lesson 4 handed each
// command to the main loop with g_idle_add(); here every call it makes is
// safe from any thread already: app_.settings() gives the current snapshot,
// and app_.set_param() and app_.post() queue their work for the main loop.
void MqttCommands::command(const std::string& topic, const std::string& payload) {
    std::string name = topic.substr(std::string("set/").size());
    syslog(LOG_INFO, "Command: %s '%s'", name.c_str(), payload.c_str());

    if (name == "alarm") {
        bool on = g_ascii_strcasecmp(payload.c_str(), "ON") == 0;
        if (alarm_.exchange(on) != on) {
            app_.post(StateChange{instance_, "alarm", "Alarm", on, false, {}});
            syslog(LOG_INFO, "Alarm is now %s", on ? "ON" : "OFF");
        }
        return;
    }

    // A setting: only one the app has, and only if allowed.
    auto settings = app_.settings();
    const char* none = "\x1f";  // no setting has this value
    if (settings->text(name, none) == none) {
        syslog(LOG_WARNING, "Unknown command '%s'", name.c_str());
    } else if (!allowed(*settings, name)) {
        syslog(LOG_WARNING, "Commands may not change %s (see Commands_Allowed)", name.c_str());
    } else {
        app_.set_param(name, payload);
    }
}
