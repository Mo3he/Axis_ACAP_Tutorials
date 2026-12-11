// Stack light on the video, in the log
//
// Built from tutorial components:
//   StackLight   Industrial track, Read a stack light (lesson 4)
//   OverlayText  Overlays track, Live values, your style (lesson 2)
//   LogResults   Foundations track, Debugging (lesson 5)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "pipeline.h"
#include "stack_light.h"
#include "overlay_text.h"
#include "log_results.h"

#define APP_NAME "stack_light"
#define APP_LABEL "Stack light on the video, in the log"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Video_Camera",
                          "Light_Lamps",
                          "Light_Names",
                          "Light_MinContrast",
                          "Overlay_Title",
                          "Overlay_Position",
                          "Overlay_TextColor",
                          "Overlay_BackgroundOpacity",
                          "Overlay_Send",
                          "Log_ReadingsEvery",
                          "Log_Send",
                      });

    // Sinks: where results go.
    OverlayText overlay(app);
    auto overlay_registration = app.add_sink(overlay, "Overlay_Send");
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
