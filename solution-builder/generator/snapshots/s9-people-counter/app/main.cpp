// People counter with camera events and MQTT
//
// Built from tutorial components:
//   ObjectDetector  Computer vision track, Detect objects (lesson 3)
//   CountAndHold    Computer vision track, Act on what it sees (lesson 4)
//   CameraEvents    Foundations track, Events the camera can act on (lesson 3)
//   MqttPublish     IoT track, Your own MQTT client (lesson 2)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "pipeline.h"
#include "object_detector.h"
#include "count_and_hold.h"
#include "camera_events.h"
#include "mqtt_publish.h"

#define APP_NAME "people_counter"
#define APP_LABEL "People counter with camera events and MQTT"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Video_Camera",
                          "Detect_MinConfidence",
                          "Count_Object",
                          "Count_MinConfidence",
                          "Count_MinCount",
                          "Count_HoldSeconds",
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
                            {"count", "present", "Object present", {"object", "count"}},
                        });
    auto events_registration = app.add_sink(events, "Events_Send");
    MqttPublish mqtt(app);
    auto mqtt_registration = app.add_sink(mqtt, "Mqtt_Send");

    // Rules: turn results into new results, such as a count into "present".
    CountAndHold count(app, "count");
    auto count_registration = app.add_sink(count);

    // Analyzers: what looks at the video, on the pipeline's thread.
    ObjectDetector detect(app, "detect");
    FramePipeline video(app, {640, 360, 5});
    video.add(detect);
    auto video_registration = app.add_worker(video);
    video.start();

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
