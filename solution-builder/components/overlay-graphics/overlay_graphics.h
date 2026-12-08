// Graphics on the video (from the Overlays track, lesson 3): a line graph of
// one reading over the last minute, and a gauge with its value now.
//
// Settings (prefix Graphics_): Signal (which reading: "source/name" or its
// label; empty: the first number that arrives), Min and Max (the scale;
// Max 0: grow with the readings), Position.
#pragma once

#include <array>
#include <cairo/cairo.h>
#include <map>
#include <memory>
#include <string>
#include <vdo-stream.h>

#include "app.h"
#include "overlay_service.h"

class OverlayGraphics final : public Sink {
public:
    explicit OverlayGraphics(App& app);
    ~OverlayGraphics() override;
    OverlayGraphics(const OverlayGraphics&)            = delete;
    OverlayGraphics& operator=(const OverlayGraphics&) = delete;

    void on_message(const Message& message) override;
    void on_settings(const Settings& settings) override;

private:
    static constexpr int HISTORY = 60;  // seconds in the graph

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

    // The newest value of a number reading.
    struct Reading {
        std::string label, unit;
        double value = 0;
    };

    bool chosen(const std::string& key, const Reading& reading) const;
    void start_graph(const std::string& key);
    void sample();
    void add_overlay(unsigned stream_id, unsigned stream_w, unsigned stream_h);
    void update(Overlay& overlay);
    void draw(cairo_t* cr, double width, double height) const;
    void draw_graph(cairo_t* cr, double x, double y, double w, double h, double low, double top) const;
    void draw_gauge(cairo_t* cr, double cx, double cy, double radius, double share) const;
    void stream_event();

    static gboolean on_stream_event(GIOChannel*, GIOCondition condition, gpointer self) noexcept;
    static gboolean on_tick(gpointer self) noexcept;

    App& app_;
    OverlayService axoverlay_;  // first in, last out: the overlays go before it
    std::string signal_;        // Graphics_Signal
    double min_ = 0, max_ = 0;  // Graphics_Min, Graphics_Max (0: automatic)
    int corner_ = -1;           // index into PLACES in overlay_graphics.cpp

    std::map<std::string, Reading> readings_;  // "source/name" -> newest value
    std::string key_;                          // the reading in the graph, once known
    std::array<double, HISTORY> history_{};    // oldest first, one a second

    Handle<VdoStream, g_object_unref> events_;  // stream 0: events about all streams
    Handle<GIOChannel, g_io_channel_unref> channel_;
    guint watch_ = 0;
    guint tick_  = 0;
    std::map<unsigned, std::unique_ptr<Overlay>> overlays_;  // stream id -> overlay
};
