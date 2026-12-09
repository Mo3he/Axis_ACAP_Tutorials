// Camera health on the video and over MQTT
//
// Built from tutorial components:
//   SysReadings  Overlays track, Live values, your style (lesson 2)
//   OverlayText  Overlays track, Live values, your style (lesson 2)
//   MqttPublish  IoT track, Your own MQTT client (lesson 2)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "sys_readings.h"
#include "overlay_text.h"
#include "mqtt_publish.h"

#define APP_NAME "health_overlay_mqtt"
#define APP_LABEL "Camera health on the video and over MQTT"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Sys_IntervalSeconds",
                          "Overlay_Title",
                          "Overlay_Position",
                          "Overlay_TextColor",
                          "Overlay_BackgroundOpacity",
                          "Overlay_Send",
                          "Mqtt_BrokerHost",
                          "Mqtt_BrokerPort",
                          "Mqtt_Username",
                          "Mqtt_Password",
                          "Mqtt_TopicPrefix",
                          "Mqtt_Send",
                      });

    // Sinks: where results go.
    OverlayText overlay(app);
    auto overlay_registration = app.add_sink(overlay, "Overlay_Send");
    MqttPublish mqtt(app);
    auto mqtt_registration = app.add_sink(mqtt, "Mqtt_Send");

    // Sources: results made on the main loop.
    SysReadings health(app, "health");
    auto health_registration = app.add_source(health);

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
