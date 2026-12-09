// Hard hat check with camera events
//
// Built from tutorial components:
//   CustomDetector  Computer vision track, Train your own detector (lesson 5)
//   CountAndHold    Computer vision track, Act on what it sees (lesson 4)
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
#include "custom_detector.h"
#include "count_and_hold.h"
#include "camera_events.h"
#include "log_results.h"

#define APP_NAME "hardhat_check"
#define APP_LABEL "Hard hat check with camera events"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Video_Camera",
                          "Custom_MinConfidence",
                          "Count_Object",
                          "Count_MinConfidence",
                          "Count_MinCount",
                          "Count_HoldSeconds",
                          "Events_Send",
                          "Log_ReadingsEvery",
                          "Log_Send",
                      });

    // Sinks: where results go.
    CameraEvents events(app, APP_NAME, APP_LABEL, {
                            {"count", "present", "Object present", {"object", "count"}},
                        });
    auto events_registration = app.add_sink(events, "Events_Send");
    LogResults log(app);
    auto log_registration = app.add_sink(log, "Log_Send");

    // Rules: turn results into new results, such as a count into "present".
    CountAndHold count(app, "count");
    auto count_registration = app.add_sink(count);

    // Analyzers: what looks at the video, on the pipeline's thread.
    CustomDetector custom(app, "custom");
    FramePipeline video(app, {640, 360, 5});
    video.add(custom);
    auto video_registration = app.add_worker(video);
    video.start();

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
