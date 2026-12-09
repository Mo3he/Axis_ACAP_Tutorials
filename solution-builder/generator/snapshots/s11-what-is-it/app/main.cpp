// What the camera sees, shown in Home Assistant
//
// Built from tutorial components:
//   Classifier     Computer vision track, Classify what the camera sees (lesson 2)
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
#include "classifier.h"
#include "mqtt_publish.h"
#include "home_assistant.h"

#define APP_NAME "what_is_it"
#define APP_LABEL "What the camera sees, shown in Home Assistant"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Video_Camera",
                          "Classify_Watch",
                          "Classify_MinConfidence",
                          "Mqtt_BrokerHost",
                          "Mqtt_BrokerPort",
                          "Mqtt_Username",
                          "Mqtt_Password",
                          "Mqtt_TopicPrefix",
                          "Mqtt_Send",
                      });

    // Sinks: where results go.
    MqttPublish mqtt(app);
    auto mqtt_registration = app.add_sink(mqtt, "Mqtt_Send");
    HomeAssistant homeassistant(app, APP_NAME, APP_LABEL, {
                            {"classify", "top", "Top class", "string", ""},
                            {"classify", "score", "Top score", "number", "%"},
                            {"classify", "seen", "Watched thing seen", "state", ""},
                        });
    auto homeassistant_registration = app.add_sink(homeassistant);

    // Analyzers: what looks at the video, on the pipeline's thread.
    Classifier classify(app, "classify");
    FramePipeline video(app, {640, 360, 5});
    video.add(classify);
    auto video_registration = app.add_worker(video);
    video.start();

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
