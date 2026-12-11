// Temperature for a PLC over Modbus
//
// Built from tutorial components:
//   SysReadings   Overlays track, Live values, your style (lesson 2)
//   Threshold     Foundations track, Events the camera can act on (lesson 3)
//   ModbusServer  Industrial track, A Modbus TCP server (lessons 1 and 6)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "sys_readings.h"
#include "threshold.h"
#include "modbus_server.h"

#define APP_NAME "temp_plc"
#define APP_LABEL "Temperature for a PLC over Modbus"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Sys_IntervalSeconds",
                          "Threshold_Signal",
                          "Threshold_Level",
                          "Threshold_Hysteresis",
                          "Threshold_HoldSeconds",
                          "Modbus_Port",
                          "Modbus_Scale",
                          "Modbus_Writable",
                          "Modbus_Send",
                      });

    // Sinks: where results go.
    ModbusServer modbus(app, {
                            {"health", "temperature", "Temperature", "number", "°C"},
                            {"health", "cpu_load", "CPU load", "number", ""},
                            {"health", "memory", "Memory", "number", "%"},
                            {"threshold", "above", "Above threshold", "state", ""},
                        });
    auto modbus_registration = app.add_sink(modbus, "Modbus_Send");

    // Rules: turn results into new results, such as a count into "present".
    Threshold threshold(app, "threshold");
    auto threshold_registration = app.add_sink(threshold);

    // Sources: results made on the main loop.
    SysReadings health(app, "health");
    auto health_registration = app.add_source(health);

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
