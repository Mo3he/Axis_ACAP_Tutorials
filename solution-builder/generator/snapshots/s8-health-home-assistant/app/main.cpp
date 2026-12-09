// Camera health in Home Assistant
//
// Built from tutorial components:
//   SysReadings    Overlays track, Live values, your style (lesson 2)
//   MqttPublish    IoT track, Your own MQTT client (lesson 2)
//   HomeAssistant  IoT track, Home Assistant (lesson 3)
//   OverlayText    Overlays track, Live values, your style (lesson 2)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "sys_readings.h"
#include "mqtt_publish.h"
#include "home_assistant.h"
#include "overlay_text.h"

#define APP_NAME "health_ha"
#define APP_LABEL "Camera health in Home Assistant"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Sys_IntervalSeconds",
                          "Mqtt_BrokerHost",
                          "Mqtt_BrokerPort",
                          "Mqtt_Username",
                          "Mqtt_Password",
                          "Mqtt_TopicPrefix",
                          "Mqtt_Send",
                          "Overlay_Title",
                          "Overlay_Position",
                          "Overlay_TextColor",
                          "Overlay_BackgroundOpacity",
                          "Overlay_Send",
                      });

    // Sinks: where results go.
    MqttPublish mqtt(app);
    auto mqtt_registration = app.add_sink(mqtt, "Mqtt_Send");
    HomeAssistant homeassistant(app, APP_NAME, APP_LABEL, {
                            {"health", "temperature", "Temperature", "number", "°C"},
                            {"health", "cpu_load", "CPU load", "number", ""},
                            {"health", "memory", "Memory", "number", "%"},
                        });
    auto homeassistant_registration = app.add_sink(homeassistant);
    OverlayText overlay(app);
    auto overlay_registration = app.add_sink(overlay, "Overlay_Send");

    // Sources: results made on the main loop.
    SysReadings health(app, "health");
    auto health_registration = app.add_source(health);

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
