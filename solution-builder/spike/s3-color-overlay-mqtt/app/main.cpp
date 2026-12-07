// Solution: color check + overlay + MQTT.
//
// Built from three tutorial components:
//   ColorMatch   OpenCV track, lesson 2   looks at the video
//   OverlayText  Overlays track, lesson 2 shows the results on the video
//   MqttPublish  IoT track, lesson 2      sends them to an MQTT broker
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "color_match.h"
#include "mqtt_publish.h"
#include "overlay_text.h"
#include "pipeline.h"

#define APP_NAME "sol_color_overlay_mqtt"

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
                          "Mqtt_BrokerHost",
                          "Mqtt_BrokerPort",
                          "Mqtt_Username",
                          "Mqtt_Password",
                          "Mqtt_TopicPrefix",
                      });

    // Sinks: where results go.
    OverlayText overlay(app);
    auto overlay_registration = app.add_sink(overlay);
    MqttPublish mqtt(app);
    auto mqtt_registration = app.add_sink(mqtt);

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
