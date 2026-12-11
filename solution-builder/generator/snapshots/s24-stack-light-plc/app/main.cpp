// Stack light to a PLC and SCADA
//
// Built from tutorial components:
//   StackLight    Industrial track, Read a stack light (lesson 4)
//   ModbusServer  Industrial track, A Modbus TCP server (lessons 1 and 6)
//   OpcuaServer   Industrial track, The camera as an OPC UA server (lesson 3)
//   LogResults    Foundations track, Debugging (lesson 5)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "pipeline.h"
#include "stack_light.h"
#include "modbus_server.h"
#include "opcua_server.h"
#include "log_results.h"

#define APP_NAME "light_plc"
#define APP_LABEL "Stack light to a PLC and SCADA"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Video_Camera",
                          "Light_Lamps",
                          "Light_Names",
                          "Light_MinContrast",
                          "Modbus_Port",
                          "Modbus_Scale",
                          "Modbus_Writable",
                          "Modbus_Send",
                          "Opcua_Port",
                          "Opcua_Writable",
                          "Opcua_Send",
                          "Log_ReadingsEvery",
                          "Log_Send",
                      });

    // Sinks: where results go.
    ModbusServer modbus(app, {
                            {"light", "lamp", "Lit lamp", "string", ""},
                            {"light", "contrast", "Contrast", "number", ""},
                            {"light", "lamp1", "Top lamp lit", "state", ""},
                            {"light", "lamp2", "Middle lamp lit", "state", ""},
                            {"light", "lamp3", "Bottom lamp lit", "state", ""},
                            {"light", "blinking", "Lamp blinking", "state", ""},
                        });
    auto modbus_registration = app.add_sink(modbus, "Modbus_Send");
    OpcuaServer opcua(app, {
                            {"light", "lamp", "Lit lamp", "string", ""},
                            {"light", "contrast", "Contrast", "number", ""},
                            {"light", "lamp1", "Top lamp lit", "state", ""},
                            {"light", "lamp2", "Middle lamp lit", "state", ""},
                            {"light", "lamp3", "Bottom lamp lit", "state", ""},
                            {"light", "blinking", "Lamp blinking", "state", ""},
                        });
    auto opcua_registration = app.add_sink(opcua, "Opcua_Send");
    LogResults log(app);
    auto log_registration = app.add_sink(log, "Log_Send");

    // Analyzers: what looks at the video, on the pipeline's thread.
    StackLight light(app, "light");
    FramePipeline video(app, {640, 360, 5});
    video.add(light);
    auto video_registration = app.add_worker(video);
    video.start();

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
