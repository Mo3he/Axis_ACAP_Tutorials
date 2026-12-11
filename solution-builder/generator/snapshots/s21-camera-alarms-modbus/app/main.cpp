// Camera alarms for a PLC over Modbus
//
// Built from tutorial components:
//   EventWatch    Industrial track, Camera alarms over Modbus (lesson 6)
//   ModbusServer  Industrial track, A Modbus TCP server (lessons 1 and 6)
//   LogResults    Foundations track, Debugging (lesson 5)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "event_watch.h"
#include "modbus_server.h"
#include "log_results.h"

#define APP_NAME "event_modbus"
#define APP_LABEL "Camera alarms for a PLC over Modbus"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Watch_Event1",
                          "Watch_Event2",
                          "Watch_Event3",
                          "Watch_Event4",
                          "Modbus_Port",
                          "Modbus_Scale",
                          "Modbus_Writable",
                          "Modbus_Send",
                          "Log_ReadingsEvery",
                          "Log_Send",
                      });

    // Sinks: where results go.
    ModbusServer modbus(app, {
                            {"watch", "event1", "Camera event 1", "state", ""},
                            {"watch", "event2", "Camera event 2", "state", ""},
                            {"watch", "event3", "Camera event 3", "state", ""},
                            {"watch", "event4", "Camera event 4", "state", ""},
                        });
    auto modbus_registration = app.add_sink(modbus, "Modbus_Send");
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
