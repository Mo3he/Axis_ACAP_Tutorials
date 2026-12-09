// Color check with a live status API
//
// Built from tutorial components:
//   ColorMatch  OpenCV track, Check a color (lesson 2)
//   RestApi     IoT track, REST API and live dashboard (lesson 5)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "pipeline.h"
#include "color_match.h"
#include "rest_api.h"

#define APP_NAME "status_api"
#define APP_LABEL "Color check with a live status API"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Video_Camera",
                          "Color_Area",
                          "Color_Color",
                          "Color_Tolerance",
                          "Api_IntervalSeconds",
                          "Api_Send",
                      });

    // Sinks: where results go.
    RestApi api(app);
    auto api_registration = app.add_sink(api, "Api_Send");

    // Analyzers: what looks at the video, on the pipeline's thread.
    ColorMatch color(app, "color");
    FramePipeline video(app, {640, 360, 5});
    video.add(color);
    auto video_registration = app.add_worker(video);
    video.start();

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
