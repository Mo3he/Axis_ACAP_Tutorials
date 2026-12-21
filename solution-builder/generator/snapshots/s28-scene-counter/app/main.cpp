// People counter from the camera's analytics
//
// Built from tutorial components:
//   SceneObjects  Computer vision track, Detect objects (lesson 3)
//   CountAndHold  Computer vision track, Act on what it sees (lesson 4)
//   OverlayBoxes  Overlays track, Draw what the detector sees (lesson 4)
//   CameraEvents  Foundations track, Events the camera can act on (lesson 3)
//
// main() builds the app from the outside in: first the app, then the sinks
// that receive results, then what produces them. When main() ends, for
// whatever reason, they are taken down in exactly the reverse order.

#include <cstdlib>
#include <syslog.h>

#include "app.h"
#include "scene_objects.h"
#include "count_and_hold.h"
#include "overlay_boxes.h"
#include "camera_events.h"

#define APP_NAME "scene_counter"
#define APP_LABEL "People counter from the camera's analytics"

int main() try {
    openlog(APP_NAME, LOG_PID, LOG_USER);

    App app(APP_NAME, {
                          "Scene_MinConfidence",
                          "Scene_Unclassified",
                          "Count_Object",
                          "Count_MinConfidence",
                          "Count_MinCount",
                          "Count_HoldSeconds",
                          "Boxes_MinScore",
                          "Boxes_Labels",
                          "Events_Send",
                      });

    // Sinks: where results go.
    OverlayBoxes boxes(app);
    auto boxes_registration = app.add_sink(boxes);
    CameraEvents events(app, APP_NAME, APP_LABEL, {
                            {"count", "present", "Object present", {"object", "count"}},
                        });
    auto events_registration = app.add_sink(events, "Events_Send");

    // Rules: turn results into new results, such as a count into "present".
    CountAndHold count(app, "count");
    auto count_registration = app.add_sink(count);

    // Sources: results made on the main loop.
    SceneObjects scene(app, "scene");
    auto scene_registration = app.add_source(scene);

    return app.run();
} catch (const std::exception& e) {
    syslog(LOG_ERR, "Could not start: %s", e.what());
    return EXIT_FAILURE;
}
