// Color check with overlay and MQTT
//
// Built from tutorial components:
//   ColorMatch   OpenCV track, Check a color (lesson 2)
//   OverlayText  Overlays track, Live values, your style (lesson 2)
//   MqttPublish  IoT track, Your own MQTT client (lesson 2)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "pipeline.h"
#include "color_match.h"
#include "overlay_text.h"
#include "mqtt_publish.h"

#define APP_NAME "color_overlay_mqtt"
#define APP_LABEL "Color check with overlay and MQTT"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Video_Camera",
                          "Color_Area",
                          "Color_Color",
                          "Color_Tolerance",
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

    // Analyzers: what looks at the video, on the pipeline's thread.
    ColorMatch color(app, "color");
    FramePipeline video(app, {640, 360, 5});
    video.add(color);
    auto video_registration = app.add_worker(video);
    video.start();

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
