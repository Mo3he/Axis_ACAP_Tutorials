// Gauge trend on the video with an alarm level
//
// Built from tutorial components:
//   GaugeReader      OpenCV track, Read a gauge (lesson 3)
//   Threshold        Foundations track, Events the camera can act on (lesson 3)
//   OverlayGraphics  Overlays track, Graphics on the video (lesson 3)
//   LogResults       Foundations track, Debugging (lesson 5)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "pipeline.h"
#include "gauge_reader.h"
#include "threshold.h"
#include "overlay_graphics.h"
#include "log_results.h"

#define APP_NAME "gauge_trend"
#define APP_LABEL "Gauge trend on the video with an alarm level"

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
                          "Threshold_Signal",
                          "Threshold_Level",
                          "Threshold_Hysteresis",
                          "Threshold_HoldSeconds",
                          "Graphics_Signal",
                          "Graphics_Min",
                          "Graphics_Max",
                          "Graphics_Position",
                          "Log_ReadingsEvery",
                          "Log_Send",
                      });

    // Sinks: where results go.
    OverlayGraphics graphics(app);
    auto graphics_registration = app.add_sink(graphics);
    LogResults log(app);
    auto log_registration = app.add_sink(log, "Log_Send");

    // Rules: turn results into new results, such as a count into "present".
    Threshold threshold(app, "threshold");
    auto threshold_registration = app.add_sink(threshold);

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
