// Gauge in a SCADA system: OPC UA values and alarms
//
// Built from tutorial components:
//   GaugeReader  OpenCV track, Read a gauge (lesson 3)
//   OpcuaServer  Industrial track, The camera as an OPC UA server (lesson 3)
//   OpcuaAlarms  Industrial track, Camera alarms over OPC UA (lesson 7)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "pipeline.h"
#include "gauge_reader.h"
#include "opcua_server.h"
#include "opcua_alarms.h"

#define APP_NAME "gauge_scada"
#define APP_LABEL "Gauge in a SCADA system: OPC UA values and alarms"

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
                          "Opcua_Port",
                          "Opcua_Writable",
                          "Opcua_Send",
                          "Alarms_Severity",
                          "Alarms_Send",
                      });

    // Sinks: where results go.
    OpcuaServer opcua(app, {
                            {"gauge", "value", "Gauge", "number", ""},
                            {"gauge", "above", "Gauge above limit", "state", ""},
                        });
    auto opcua_registration = app.add_sink(opcua, "Opcua_Send");
    OpcuaAlarms alarms(app, opcua, {
                            {"gauge", "above", "Gauge above limit", {"value"}},
                        });
    auto alarms_registration = app.add_sink(alarms, "Alarms_Send");

    // Analyzers: what looks at the video, on the pipeline's thread.
    GaugeReader gauge(app, "gauge");
    FramePipeline video(app, {640, 360, 5});
    video.add(gauge);
    auto video_registration = app.add_worker(video);
    video.start();

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
