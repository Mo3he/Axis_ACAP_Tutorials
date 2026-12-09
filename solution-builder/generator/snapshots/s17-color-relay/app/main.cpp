// Color check drives a relay
//
// Built from tutorial components:
//   ColorMatch     OpenCV track, Check a color (lesson 2)
//   DigitalOutput  Inputs and outputs track, An input switches an output (lesson 3)
//   LogResults     Foundations track, Debugging (lesson 5)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "pipeline.h"
#include "color_match.h"
#include "digital_output.h"
#include "log_results.h"

#define APP_NAME "color_relay"
#define APP_LABEL "Color check drives a relay"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Video_Camera",
                          "Color_Area",
                          "Color_Color",
                          "Color_Tolerance",
                          "Output_Port",
                          "Output_Follows",
                          "Output_Mode",
                          "Output_PulseMs",
                          "Log_ReadingsEvery",
                          "Log_Send",
                      });

    // Sinks: where results go.
    DigitalOutput output(app, APP_NAME, {
                            {"color", "match", "Color matches", {"seen_color"}},
                        });
    auto output_registration = app.add_sink(output);
    LogResults log(app);
    auto log_registration = app.add_sink(log, "Log_Send");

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
