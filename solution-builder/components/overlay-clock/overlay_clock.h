// Clock on the video (from the Overlays track, lesson 1): the date and time
// in a corner of every video stream, redrawn when the text changes.
//
// Settings (prefix Clock_): Format (as for strftime), Position.
//
// It needs no results from the other parts: it is a sink only so that it
// gets the settings and is taken down in the right order.
#pragma once

#include <cairo/cairo.h>
#include <map>
#include <memory>
#include <string>
#include <vdo-stream.h>

#include "app.h"
#include "overlay_service.h"

class OverlayClock final : public Sink {
public:
    explicit OverlayClock(App& app);
    ~OverlayClock() override;
    OverlayClock(const OverlayClock&)            = delete;
    OverlayClock& operator=(const OverlayClock&) = delete;

    void on_message(const Message&) override {}  // it shows the time, not results
    void on_settings(const Settings& settings) override;

private:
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

    std::string now_text() const;
    void add_overlay(unsigned stream_id, unsigned stream_w, unsigned stream_h);
    void update(Overlay& overlay);
    void draw(cairo_t* cr, double width, double height) const;
    void stream_event();

    static gboolean on_stream_event(GIOChannel*, GIOCondition condition, gpointer self) noexcept;
    static gboolean on_tick(gpointer self) noexcept;

    App& app_;
    OverlayService axoverlay_;  // first in, last out: the overlays go before it
    std::string format_ = "%Y-%m-%d %H:%M:%S";
    int corner_         = -1;  // index into PLACES in overlay_clock.cpp
    std::string shown_;        // the text on the overlays now

    Handle<VdoStream, g_object_unref> events_;  // stream 0: events about all streams
    Handle<GIOChannel, g_io_channel_unref> channel_;
    guint watch_ = 0;
    guint tick_  = 0;
    std::map<unsigned, std::unique_ptr<Overlay>> overlays_;  // stream id -> overlay
};
