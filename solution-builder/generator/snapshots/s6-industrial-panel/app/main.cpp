// Industrial panel: gauge, warning lamp and door
//
// Built from tutorial components:
//   GaugeReader    OpenCV track, Read a gauge (lesson 3)
//   ColorMatch     OpenCV track, Check a color (lesson 2)
//   AreaChange     OpenCV track, Notice a change (lesson 4)
//   CameraEvents   Foundations track, Events the camera can act on (lesson 3)
//   MqttPublish    IoT track, Your own MQTT client (lesson 2)
//   HomeAssistant  IoT track, Home Assistant (lesson 3)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "pipeline.h"
#include "gauge_reader.h"
#include "color_match.h"
#include "area_change.h"
#include "camera_events.h"
#include "mqtt_publish.h"
#include "home_assistant.h"

#define APP_NAME "panel_watch"
#define APP_LABEL "Industrial panel: gauge, warning lamp and door"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Video_Camera",
                          "Gauge_Center",
                          "Gauge_Min",
                          "Gauge_Max",
                          "Gauge_Clockwise",
                          "Gauge_MinValue",
                          "Gauge_MaxValue",
                          "Gauge_AlarmAbove",
                          "Color_Area",
                          "Color_Color",
                          "Color_Tolerance",
                          "Change_Area",
                          "Change_MinChange",
                          "Change_NewReference",
                          "Events_Send",
                          "Mqtt_BrokerHost",
                          "Mqtt_BrokerPort",
                          "Mqtt_Username",
                          "Mqtt_Password",
                          "Mqtt_TopicPrefix",
                          "Mqtt_Send",
                      });

    // Sinks: where results go.
    CameraEvents events(app, APP_NAME, APP_LABEL, {
                            {"gauge", "above", "Gauge above limit", {"value"}},
                            {"color", "match", "Color matches", {"seen_color"}},
                            {"change", "changed", "Area changed", {"percent"}},
                        });
    auto events_registration = app.add_sink(events, "Events_Send");
    MqttPublish mqtt(app);
    auto mqtt_registration = app.add_sink(mqtt, "Mqtt_Send");
    HomeAssistant homeassistant(app, APP_NAME, APP_LABEL, {
                            {"gauge", "value", "Gauge", "number", ""},
                            {"gauge", "above", "Gauge above limit", "state", ""},
                            {"color", "seen_color", "Seen color", "string", ""},
                            {"color", "difference", "Difference", "number", ""},
                            {"color", "match", "Color matches", "state", ""},
                            {"change", "percent", "Area changed by", "number", "%"},
                            {"change", "changed", "Area changed", "state", ""},
                        });
    auto homeassistant_registration = app.add_sink(homeassistant);

    // Analyzers: what looks at the video, on the pipeline's thread.
    GaugeReader gauge(app, "gauge");
    ColorMatch color(app, "color");
    AreaChange change(app, "change");
    FramePipeline video(app, {640, 360, 5});
    video.add(gauge);
    video.add(color);
    video.add(change);
    auto video_registration = app.add_worker(video);
    video.start();

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
