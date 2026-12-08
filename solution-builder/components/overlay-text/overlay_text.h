// Text panel on the video (from the Overlays track, lesson 2): a title and a
// row for each reading and state the other components report.
//
// Settings (prefix Overlay_): Title, Position, TextColor, BackgroundOpacity.
#pragma once

#include <array>
#include <axoverlay2.h>
#include <cairo/cairo.h>
#include <map>
#include <memory>
#include <string>
#include <vdo-stream.h>
#include <vector>

#include "app.h"
#include "overlay_service.h"

class OverlayText final : public Sink {
public:
    explicit OverlayText(App& app);
    ~OverlayText() override;
    OverlayText(const OverlayText&)            = delete;
    OverlayText& operator=(const OverlayText&) = delete;

    void on_message(const Message& message) override;
    void on_settings(const Settings& settings) override;

private:
    enum class Corner { TopLeft, TopRight, BottomLeft, BottomRight };

    // One overlay per video stream.
    struct Overlay {
        int id = -1;
        unsigned width = 0, height = 0;  // the part we draw in
        Handle<cairo_surface_t, cairo_surface_destroy> surface;
        size_t byte_size = 0;  // the whole buffer, including padding
        unsigned stream_w = 0, stream_h = 0;
        ~Overlay() {
            if (id >= 0) {
                axo_remove_overlay(id, nullptr);
            }
        }
    };

    struct Row {
        std::string key, label, value;
    };

    void set_row(const std::string& key, const std::string& label, const std::string& value);
    void add_overlay(unsigned stream_id, unsigned stream_w, unsigned stream_h);
    void update(Overlay& overlay);
    void update_all();
    void draw(cairo_t* cr, double width, double height) const;
    void stream_event();

    static gboolean on_stream_event(GIOChannel*, GIOCondition condition, gpointer self) noexcept;
    static gboolean on_tick(gpointer self) noexcept;

    App& app_;
    OverlayService axoverlay_;  // first in, last out: the overlays go before it
    std::string title_ = "Camera";
    Corner corner_     = Corner::BottomLeft;
    std::array<double, 3> color_{1, 1, 1};
    double opacity_ = 0.6;
    std::vector<Row> rows_;
    bool dirty_ = false;

    Handle<VdoStream, g_object_unref> events_;  // stream 0: events about all streams
    Handle<GIOChannel, g_io_channel_unref> channel_;
    guint watch_ = 0;
    guint tick_  = 0;
    std::map<unsigned, std::unique_ptr<Overlay>> overlays_;  // stream id -> overlay
};
