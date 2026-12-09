// Door contact
//
// Built from tutorial components:
//   DigitalInput  Inputs and outputs track, Read an input (lesson 1)
//   CameraEvents  Foundations track, Events the camera can act on (lesson 3)
//   MqttPublish   IoT track, Your own MQTT client (lesson 2)
//   LogResults    Foundations track, Debugging (lesson 5)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "digital_input.h"
#include "camera_events.h"
#include "mqtt_publish.h"
#include "log_results.h"

#define APP_NAME "door_contact"
#define APP_LABEL "Door contact"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Input_Port",
                          "Events_Send",
                          "Mqtt_BrokerHost",
                          "Mqtt_BrokerPort",
                          "Mqtt_Username",
                          "Mqtt_Password",
                          "Mqtt_TopicPrefix",
                          "Mqtt_Send",
                          "Log_ReadingsEvery",
                          "Log_Send",
                      });

    // Sinks: where results go.
    CameraEvents events(app, APP_NAME, APP_LABEL, {
                            {"input", "active", "Input active", {"port"}},
                        });
    auto events_registration = app.add_sink(events, "Events_Send");
    MqttPublish mqtt(app);
    auto mqtt_registration = app.add_sink(mqtt, "Mqtt_Send");
    LogResults log(app);
    auto log_registration = app.add_sink(log, "Log_Send");

    // Sources: results made on the main loop.
    DigitalInput input(app, "input");
    auto input_registration = app.add_source(input);

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
