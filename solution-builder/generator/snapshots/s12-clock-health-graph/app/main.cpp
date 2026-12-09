// Camera clock and health graph on the video
//
// Built from tutorial components:
//   SysReadings      Overlays track, Live values, your style (lesson 2)
//   OverlayText      Overlays track, Live values, your style (lesson 2)
//   OverlayClock     Overlays track, A clock on the video (lesson 1)
//   OverlayGraphics  Overlays track, Graphics on the video (lesson 3)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "sys_readings.h"
#include "overlay_text.h"
#include "overlay_clock.h"
#include "overlay_graphics.h"

#define APP_NAME "clock_health"
#define APP_LABEL "Camera clock and health graph on the video"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Sys_IntervalSeconds",
                          "Overlay_Title",
                          "Overlay_Position",
                          "Overlay_TextColor",
                          "Overlay_BackgroundOpacity",
                          "Overlay_Send",
                          "Clock_Format",
                          "Clock_Position",
                          "Graphics_Signal",
                          "Graphics_Min",
                          "Graphics_Max",
                          "Graphics_Position",
                      });

    // Sinks: where results go.
    OverlayText overlay(app);
    auto overlay_registration = app.add_sink(overlay, "Overlay_Send");
    OverlayClock clock(app);
    auto clock_registration = app.add_sink(clock);
    OverlayGraphics graphics(app);
    auto graphics_registration = app.add_sink(graphics);

    // Sources: results made on the main loop.
    SysReadings health(app, "health");
    auto health_registration = app.add_source(health);

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
