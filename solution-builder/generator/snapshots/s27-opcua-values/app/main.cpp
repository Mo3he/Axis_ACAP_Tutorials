// OPC UA values on the video
//
// Built from tutorial components:
//   NodeWatcher   Industrial track, An OPC UA client (lesson 9)
//   Threshold     Foundations track, Events the camera can act on (lesson 3)
//   OverlayText   Overlays track, Live values, your style (lesson 2)
//   CameraEvents  Foundations track, Events the camera can act on (lesson 3)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "node_watcher.h"
#include "threshold.h"
#include "overlay_text.h"
#include "camera_events.h"

#define APP_NAME "opcua_values"
#define APP_LABEL "OPC UA values on the video"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Opc_Endpoint",
                          "Opc_Nodes",
                          "Opc_PublishMs",
                          "Threshold_Signal",
                          "Threshold_Level",
                          "Threshold_Hysteresis",
                          "Threshold_HoldSeconds",
                          "Overlay_Title",
                          "Overlay_Position",
                          "Overlay_TextColor",
                          "Overlay_BackgroundOpacity",
                          "Overlay_Send",
                          "Events_Send",
                      });

    // Sinks: where results go.
    OverlayText overlay(app);
    auto overlay_registration = app.add_sink(overlay, "Overlay_Send");
    CameraEvents events(app, APP_NAME, APP_LABEL, {
                            {"opc", "offline", "OPC UA server unreachable", {"address"}},
                            {"threshold", "above", "Above threshold", {"value"}},
                        });
    auto events_registration = app.add_sink(events, "Events_Send");

    // Rules: turn results into new results, such as a count into "present".
    Threshold threshold(app, "threshold");
    auto threshold_registration = app.add_sink(threshold);

    // Sources: results made on the main loop.
    NodeWatcher opc(app, "opc");
    auto opc_registration = app.add_source(opc);

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
