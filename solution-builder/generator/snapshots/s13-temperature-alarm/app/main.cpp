// Temperature alarm with MQTT commands
//
// Built from tutorial components:
//   SysReadings   Overlays track, Live values, your style (lesson 2)
//   Threshold     Foundations track, Events the camera can act on (lesson 3)
//   CameraEvents  Foundations track, Events the camera can act on (lesson 3)
//   MqttPublish   IoT track, Your own MQTT client (lesson 2)
//   MqttCommands  IoT track, Commands from Home Assistant (lesson 4)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "sys_readings.h"
#include "threshold.h"
#include "camera_events.h"
#include "mqtt_publish.h"
#include "mqtt_commands.h"

#define APP_NAME "temp_alarm"
#define APP_LABEL "Temperature alarm with MQTT commands"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Sys_IntervalSeconds",
                          "Threshold_Signal",
                          "Threshold_Level",
                          "Threshold_Hysteresis",
                          "Threshold_HoldSeconds",
                          "Events_Send",
                          "Mqtt_BrokerHost",
                          "Mqtt_BrokerPort",
                          "Mqtt_Username",
                          "Mqtt_Password",
                          "Mqtt_TopicPrefix",
                          "Mqtt_Send",
                          "Commands_Allowed",
                      });

    // Sinks: where results go.
    CameraEvents events(app, APP_NAME, APP_LABEL, {
                            {"threshold", "above", "Above threshold", {"value"}},
                            {"commands", "alarm", "Alarm", {}},
                        });
    auto events_registration = app.add_sink(events, "Events_Send");
    MqttPublish mqtt(app);
    auto mqtt_registration = app.add_sink(mqtt, "Mqtt_Send");
    MqttCommands commands(app, mqtt, "commands");
    auto commands_registration = app.add_sink(commands);

    // Rules: turn results into new results, such as a count into "present".
    Threshold threshold(app, "threshold");
    auto threshold_registration = app.add_sink(threshold);

    // Sources: results made on the main loop.
    SysReadings health(app, "health");
    auto health_registration = app.add_source(health);

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
