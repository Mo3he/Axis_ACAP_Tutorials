// PLC value switches a relay
//
// Built from tutorial components:
//   PlcReader      Industrial track, A Modbus client (lesson 2)
//   Threshold      Foundations track, Events the camera can act on (lesson 3)
//   DigitalOutput  Inputs and outputs track, An input switches an output (lesson 3)
//   OverlayText    Overlays track, Live values, your style (lesson 2)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "plc_reader.h"
#include "threshold.h"
#include "digital_output.h"
#include "overlay_text.h"

#define APP_NAME "plc_relay"
#define APP_LABEL "PLC value switches a relay"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Plc_Address",
                          "Plc_Port",
                          "Plc_UnitId",
                          "Plc_Register",
                          "Plc_PollSeconds",
                          "Plc_Scale",
                          "Plc_Signed",
                          "Plc_More",
                          "Plc_WordOrder",
                          "Threshold_Signal",
                          "Threshold_Level",
                          "Threshold_Hysteresis",
                          "Threshold_HoldSeconds",
                          "Output_Port",
                          "Output_Follows",
                          "Output_Mode",
                          "Output_PulseMs",
                          "Overlay_Title",
                          "Overlay_Position",
                          "Overlay_TextColor",
                          "Overlay_BackgroundOpacity",
                          "Overlay_Send",
                      });

    // Sinks: where results go.
    DigitalOutput output(app, APP_NAME, {
                            {"plc", "offline", "PLC unreachable", {"address"}},
                            {"threshold", "above", "Above threshold", {"value"}},
                        });
    auto output_registration = app.add_sink(output);
    OverlayText overlay(app);
    auto overlay_registration = app.add_sink(overlay, "Overlay_Send");

    // Rules: turn results into new results, such as a count into "present".
    Threshold threshold(app, "threshold");
    auto threshold_registration = app.add_sink(threshold);

    // Sources: results made on the main loop.
    PlcReader plc(app, "plc");
    auto plc_registration = app.add_source(plc);

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
