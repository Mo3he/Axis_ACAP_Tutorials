// Tamper watch: covered, dark or moved
//
// Built from tutorial components:
//   AreaChange      OpenCV track, Notice a change (lesson 4)
//   PictureMeasure  OpenCV track, Add OpenCV (lesson 1)
//   CameraEvents    Foundations track, Events the camera can act on (lesson 3)
//   LogResults      Foundations track, Debugging (lesson 5)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "pipeline.h"
#include "area_change.h"
#include "picture_measure.h"
#include "camera_events.h"
#include "log_results.h"

#define APP_NAME "tamper_watch"
#define APP_LABEL "Tamper watch: covered, dark or moved"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Video_Camera",
                          "Change_Area",
                          "Change_MinChange",
                          "Change_NewReference",
                          "Measure_DarkBelow",
                          "Events_Send",
                          "Log_ReadingsEvery",
                          "Log_Send",
                      });

    // Sinks: where results go.
    CameraEvents events(app, APP_NAME, APP_LABEL, {
                            {"change", "changed", "Area changed", {"percent"}},
                            {"picture", "dark", "Picture is dark", {"brightness"}},
                        });
    auto events_registration = app.add_sink(events, "Events_Send");
    LogResults log(app);
    auto log_registration = app.add_sink(log, "Log_Send");

    // Analyzers: what looks at the video, on the pipeline's thread.
    AreaChange change(app, "change");
    PictureMeasure picture(app, "picture");
    FramePipeline video(app, {640, 360, 5});
    video.add(change);
    video.add(picture);
    auto video_registration = app.add_worker(video);
    video.start();

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
