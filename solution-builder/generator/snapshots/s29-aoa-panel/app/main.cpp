// Object Analytics count on the video and over MQTT
//
// Built from tutorial components:
//   AoaCounts    Computer vision track, Detect objects (lesson 3)
//   Threshold    Foundations track, Events the camera can act on (lesson 3)
//   OverlayText  Overlays track, Live values, your style (lesson 2)
//   MqttPublish  IoT track, Your own MQTT client (lesson 2)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "aoa_counts.h"
#include "threshold.h"
#include "overlay_text.h"
#include "mqtt_publish.h"

#define APP_NAME "aoa_panel"
#define APP_LABEL "Object Analytics count on the video and over MQTT"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Aoa_Scenario",
                          "Aoa_ScenarioOut",
                          "Aoa_Class",
                          "Aoa_ZeroHour",
                          "Threshold_Signal",
                          "Threshold_Level",
                          "Threshold_Hysteresis",
                          "Threshold_HoldSeconds",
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

    // Rules: turn results into new results, such as a count into "present".
    Threshold threshold(app, "threshold");
    auto threshold_registration = app.add_sink(threshold);

    // Sources: results made on the main loop.
    AoaCounts aoa(app, "aoa", APP_NAME);
    auto aoa_registration = app.add_source(aoa);

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
