#include "overlay_boxes.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <syslog.h>

// Boxes from a detector that has gone quiet this long are taken away.
static constexpr auto STALE = std::chrono::seconds(2);

OverlayBoxes::OverlayBoxes(App& app) {
    // Draw on the view the detector looks at. Frame-normalized coordinates:
    // (0, 0) is the top-left corner, (1, 1) the bottom-right, as in the
    // Detections message.
    unsigned view = app.settings()->number("Video_Camera", 1, 1, 8);
    boxes_.reset(bbox_view_new(view));
    if (!boxes_) {
        throw std::runtime_error(std::string("Could not start the Bounding Box API: ") + std::strerror(errno));
    }
    bbox_coordinates_frame_normalized(boxes_.get());
    bbox_style_outline(boxes_.get());
    bbox_thickness_medium(boxes_.get());
    // Making a color is slow, so do it once; switching colors is fast.
    green_  = bbox_color_from_rgb(0x4a, 0xde, 0x80);
    yellow_ = bbox_color_from_rgb(0xfa, 0xcc, 0x15);
    // Twice a second: take away boxes from a detector that went quiet.
    tick_ = g_timeout_add(500, on_tick, this);
}

OverlayBoxes::~OverlayBoxes() {
    g_source_remove(tick_);
    // Remove the boxes from the video before going.
    bbox_clear(boxes_.get());
    bbox_commit(boxes_.get(), 0);
}

void OverlayBoxes::on_settings(const Settings& settings) {
    min_score_ = settings.number("Boxes_MinScore", 50, 1, 99) / 100.0;
    labels_.clear();
    gchar** names = g_strsplit(settings.text("Boxes_Labels").c_str(), ",", -1);
    for (gchar** name = names; *name; name++) {
        if (*g_strstrip(*name)) {
            labels_.insert(*name);
        }
    }
    g_strfreev(names);
    draw();
}

void OverlayBoxes::on_message(const Message& message) {
    if (const Detections* found = std::get_if<Detections>(&message)) {
        found_[found->source + "/" + found->name] = {found->objects, Clock::now()};
        draw();
    }
}

gboolean OverlayBoxes::on_tick(gpointer self) noexcept {
    auto* boxes = static_cast<OverlayBoxes*>(self);
    try {
        auto now = Clock::now();
        if (std::erase_if(boxes->found_, [now](const auto& f) { return now - f.second.at > STALE; })) {
            boxes->draw();
        }
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "Boxes: %s", e.what());
    }
    return G_SOURCE_CONTINUE;
}

// All the boxes, from scratch: clear, add one rectangle per object, commit.
void OverlayBoxes::draw() {
    bbox_clear(boxes_.get());
    size_t count = 0;
    std::string line;
    for (const auto& [key, found] : found_) {
        for (const Detection& object : found.objects) {
            if (object.score < min_score_ || (!labels_.empty() && !labels_.contains(object.label))) {
                continue;
            }
            bbox_color(boxes_.get(), object.label == "person" ? green_ : yellow_);
            bbox_rectangle(boxes_.get(), object.left, object.top, object.left + object.width,
                           object.top + object.height);  // left, top, right, bottom
            char text[96];
            std::snprintf(text, sizeof(text), "%s%s %.0f%%", count ? ", " : "", object.label.c_str(),
                          object.score * 100);
            line += text;
            count++;
        }
    }
    if (!bbox_commit(boxes_.get(), 0)) {
        syslog(LOG_WARNING, "Could not draw the boxes: %s", std::strerror(errno));
    }
    // Log what's drawn when the number changes, at most once a second.
    auto now = Clock::now();
    if (count != drawn_ && now - logged_ >= std::chrono::seconds(1)) {
        syslog(LOG_INFO, "Boxes: %zu drawn%s%s", count, count ? ": " : "", line.c_str());
        drawn_  = count;
        logged_ = now;
    }
}
