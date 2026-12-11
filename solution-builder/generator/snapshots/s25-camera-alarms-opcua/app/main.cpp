// Camera alarms in a SCADA system over OPC UA
//
// Built from tutorial components:
//   EventWatch   Industrial track, Camera alarms over Modbus (lesson 6)
//   OpcuaServer  Industrial track, The camera as an OPC UA server (lesson 3)
//   OpcuaAlarms  Industrial track, Camera alarms over OPC UA (lesson 7)
//   LogResults   Foundations track, Debugging (lesson 5)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "event_watch.h"
#include "opcua_server.h"
#include "opcua_alarms.h"
#include "log_results.h"

#define APP_NAME "event_alarms"
#define APP_LABEL "Camera alarms in a SCADA system over OPC UA"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Watch_Event1",
                          "Watch_Event2",
                          "Watch_Event3",
                          "Watch_Event4",
                          "Opcua_Port",
                          "Opcua_Writable",
                          "Opcua_Send",
                          "Alarms_Severity",
                          "Alarms_Send",
                          "Log_ReadingsEvery",
                          "Log_Send",
                      });

    // Sinks: where results go.
    OpcuaServer opcua(app, {
                            {"watch", "event1", "Camera event 1", "state", ""},
                            {"watch", "event2", "Camera event 2", "state", ""},
                            {"watch", "event3", "Camera event 3", "state", ""},
                            {"watch", "event4", "Camera event 4", "state", ""},
                        });
    auto opcua_registration = app.add_sink(opcua, "Opcua_Send");
    OpcuaAlarms alarms(app, opcua, {
                            {"watch", "event1", "Camera event 1", {"name", "count"}},
                            {"watch", "event2", "Camera event 2", {"name", "count"}},
                            {"watch", "event3", "Camera event 3", {"name", "count"}},
                            {"watch", "event4", "Camera event 4", {"name", "count"}},
                        });
    auto alarms_registration = app.add_sink(alarms, "Alarms_Send");
    LogResults log(app);
    auto log_registration = app.add_sink(log, "Log_Send");

    // Sources: results made on the main loop.
    EventWatch watch(app, "watch");
    auto watch_registration = app.add_source(watch);

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
