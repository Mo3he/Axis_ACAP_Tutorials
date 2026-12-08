// Boxes on the video (from the Overlays track, lesson 4): draws a box around
// every object a detector finds, with the camera's Bounding Box API (bbox).
//
// Settings (prefix Boxes_): MinScore (percent), Labels (which objects to
// draw, such as "person,car"; empty: all).
//
// People get green boxes, everything else yellow, as in the lesson. bbox
// draws shapes, not text: the labels are in the log.
#pragma once

#include <bbox.h>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "app.h"

class OverlayBoxes final : public Sink {
public:
    explicit OverlayBoxes(App& app);
    ~OverlayBoxes() override;
    OverlayBoxes(const OverlayBoxes&)            = delete;
    OverlayBoxes& operator=(const OverlayBoxes&) = delete;

    void on_message(const Message& message) override;
    void on_settings(const Settings& settings) override;

private:
    // What one detector found last, and when.
    struct Found {
        std::vector<Detection> objects;
        Clock::time_point at;
    };

    void draw();
    static gboolean on_tick(gpointer self) noexcept;

    Handle<bbox_t, bbox_destroy> boxes_;
    bbox_color_t green_, yellow_;
    double min_score_ = 0.5;
    std::set<std::string> labels_;           // empty: every label
    std::map<std::string, Found> found_;     // "source/name" -> its latest detections
    guint tick_ = 0;
    size_t drawn_ = 0;                       // boxes on the video now
    Clock::time_point logged_{};
};
