// Dark or busy scene
//
// Built from tutorial components:
//   SceneMeter    Computer vision track, Read video frames (lesson 1)
//   CameraEvents  Foundations track, Events the camera can act on (lesson 3)
//   LogResults    Foundations track, Debugging (lesson 5)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "pipeline.h"
#include "scene_meter.h"
#include "camera_events.h"
#include "log_results.h"

#define APP_NAME "dark_or_busy"
#define APP_LABEL "Dark or busy scene"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Video_Camera",
                          "Scene_DarkBelow",
                          "Scene_MotionAbove",
                          "Events_Send",
                          "Log_ReadingsEvery",
                          "Log_Send",
                      });

    // Sinks: where results go.
    CameraEvents events(app, APP_NAME, APP_LABEL, {
                            {"scene", "dark", "Scene is dark", {"brightness"}},
                            {"scene", "motion", "Motion", {"motion"}},
                        });
    auto events_registration = app.add_sink(events, "Events_Send");
    LogResults log(app);
    auto log_registration = app.add_sink(log, "Log_Send");

    // Analyzers: what looks at the video, on the pipeline's thread.
    SceneMeter scene(app, "scene");
    FramePipeline video(app, {640, 360, 5});
    video.add(scene);
    auto video_registration = app.add_worker(video);
    video.start();

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
