#include "overlay_graphics.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <syslog.h>
#include <vdo-error.h>
#include <vdo-map.h>
#include <vector>

static constexpr double WIDTH_FRACTION  = 0.34;
static constexpr double HEIGHT_FRACTION = 0.2;

// Where on the stream (-1 to 1 from the center), and which point of the
// overlay sits there (0 to 1 across the overlay).
struct Place {
    const char* name;
    double x, y, anchor_x, anchor_y;
};
static constexpr Place PLACES[] = {
    {"topLeft", -1.0, -1.0, 0.0, 0.0},
    {"topRight", 1.0, -1.0, 1.0, 0.0},
    {"bottomLeft", -1.0, 1.0, 0.0, 1.0},
    {"bottomRight", 1.0, 1.0, 1.0, 1.0},
};

OverlayGraphics::OverlayGraphics(App& app) : app_(app) {
    // axoverlay_ has connected to the overlay service. Listen for streams
    // that want overlays, as in lesson 3.
    GError* error = nullptr;
    events_.reset(vdo_stream_get(0, &error));
    if (!events_) {
        throw_error("Could not watch video streams", error);
    }
    Handle<VdoMap, g_object_unref> filter(vdo_map_new());
    vdo_map_set_string(filter.get(), "filter", "overlay");
    int fd = -1;
    if (!vdo_stream_attach(events_.get(), filter.get(), &error) ||
        (fd = vdo_stream_get_event_fd(events_.get(), &error)) < 0) {
        throw_error("Could not watch video streams", error);
    }
    channel_.reset(g_io_channel_unix_new(fd));
    watch_ = g_io_add_watch(channel_.get(), static_cast<GIOCondition>(G_IO_IN | G_IO_PRI | G_IO_ERR | G_IO_HUP),
                            on_stream_event, this);
    // Every second: a new point in the graph, and a new picture.
    tick_ = g_timeout_add_seconds(1, on_tick, this);
}

OverlayGraphics::~OverlayGraphics() {
    g_source_remove(tick_);
    if (watch_) {
        g_source_remove(watch_);
    }
    overlays_.clear();  // before axoverlay_ goes
}

// --- Which reading ---------------------------------------------------------

bool OverlayGraphics::chosen(const std::string& key, const Reading& reading) const {
    return signal_.empty() || key == signal_ || reading.label == signal_;
}

void OverlayGraphics::on_message(const Message& message) {
    const Observation* observation = std::get_if<Observation>(&message);
    const double* number = observation ? std::get_if<double>(&observation->value) : nullptr;
    if (!number) {
        return;  // only numbers make a graph
    }
    std::string key = observation->source + "/" + observation->name;
    Reading& reading = readings_[key];
    reading          = {observation->label, observation->unit, *number};
    if (key_.empty() && chosen(key, reading)) {
        start_graph(key);
    }
}

// Start the graph flat at the reading's value now, rather than at zero.
void OverlayGraphics::start_graph(const std::string& key) {
    key_ = key;
    history_.fill(readings_[key].value);
    syslog(LOG_INFO, "Graphics: showing %s (%s)", readings_[key].label.c_str(), key.c_str());
}

void OverlayGraphics::on_settings(const Settings& settings) {
    std::string signal = settings.text("Graphics_Signal");
    if (signal != signal_) {
        signal_ = signal;
        key_.clear();
        for (const auto& [key, reading] : readings_) {
            if (chosen(key, reading)) {
                start_graph(key);
                break;
            }
        }
    }
    min_ = settings.number("Graphics_Min", 0, -1000000, 1000000);
    max_ = settings.number("Graphics_Max", 0, -1000000, 1000000);

    std::string position = settings.text("Graphics_Position", "bottomRight");
    int corner           = 3;
    for (int i = 0; i < 4; i++) {
        if (position == PLACES[i].name) {
            corner = i;
        }
    }
    if (corner != corner_) {
        corner_ = corner;
        // A new corner: make the overlays again in the new place.
        std::vector<std::array<unsigned, 3>> streams;
        for (auto& [id, overlay] : overlays_) {
            streams.push_back({id, overlay->stream_w, overlay->stream_h});
        }
        overlays_.clear();
        for (auto [id, w, h] : streams) {
            add_overlay(id, w, h);
        }
    }
}

// Once a second: the newest value becomes the graph's next point.
void OverlayGraphics::sample() {
    if (!key_.empty()) {
        std::move(history_.begin() + 1, history_.end(), history_.begin());
        history_.back() = readings_[key_].value;
    }
    for (auto& [id, overlay] : overlays_) {
        update(*overlay);
    }
}

gboolean OverlayGraphics::on_tick(gpointer self) noexcept {
    try {
        static_cast<OverlayGraphics*>(self)->sample();
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "Graphics: %s", e.what());
    }
    return G_SOURCE_CONTINUE;
}

// --- Drawing (lesson 3) ----------------------------------------------------

static void rounded_box(cairo_t* cr, double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -G_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, G_PI / 2, G_PI);
    cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI / 2);
    cairo_close_path(cr);
}

static void label(cairo_t* cr, double x, double y, double size, const std::string& text) {
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, size);
    cairo_move_to(cr, x, y);
    cairo_show_text(cr, text.c_str());
}

// The graph: a filled area under a line, inside (x, y, w, h), from `low`
// at the bottom to `top` at the top.
void OverlayGraphics::draw_graph(cairo_t* cr, double x, double y, double w, double h, double low,
                                 double top) const {
    // Faint grid lines at a quarter, half and three quarters.
    cairo_set_source_rgba(cr, 1, 1, 1, 0.15);
    cairo_set_line_width(cr, h * 0.01);
    for (int i = 1; i < 4; i++) {
        cairo_move_to(cr, x, y + h * i / 4);
        cairo_line_to(cr, x + w, y + h * i / 4);
    }
    cairo_stroke(cr);

    // The line, one point per second, left (oldest) to right (now).
    auto height_of = [&](double value) { return std::clamp((value - low) / (top - low), 0.0, 1.0) * h; };
    cairo_move_to(cr, x, y + h - height_of(history_[0]));
    for (int i = 1; i < HISTORY; i++) {
        cairo_line_to(cr, x + w * i / (HISTORY - 1), y + h - height_of(history_[i]));
    }
    cairo_set_source_rgb(cr, 0.29, 0.87, 0.5);
    cairo_set_line_width(cr, h * 0.025);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_stroke_preserve(cr);  // keep the path to fill under it
    cairo_line_to(cr, x + w, y + h);
    cairo_line_to(cr, x, y + h);
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, 0.29, 0.87, 0.5, 0.25);
    cairo_fill(cr);
}

// The gauge: a gray track and a colored arc, from the lower left round to
// the lower right, like a speedometer. `share` is 0 to 1 of the scale.
void OverlayGraphics::draw_gauge(cairo_t* cr, double cx, double cy, double radius,
                                 double share) const {
    double start = G_PI * 0.75, sweep = G_PI * 1.5;
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_width(cr, radius * 0.22);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.2);
    cairo_arc(cr, cx, cy, radius, start, start + sweep);
    cairo_stroke(cr);

    // Green when low, through yellow, to red when high.
    cairo_set_source_rgb(cr, std::min(1.0, share * 2), std::min(1.0, 2 - share * 2), 0.2);
    cairo_arc(cr, cx, cy, radius, start, start + sweep * share);
    cairo_stroke(cr);

    // The value now, with a short unit: "52°", "43%", "1.25".
    const Reading& now = readings_.at(key_);
    char text[32];
    std::snprintf(text, sizeof(text), now.value >= 100 || now.value <= -100 ? "%.0f%s" : "%.3g%s",
                  now.value, now.unit == "°C" ? "°" : now.unit == "%" ? "%" : "");
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, radius * 0.6);
    cairo_text_extents_t e;
    cairo_text_extents(cr, text, &e);
    cairo_move_to(cr, cx - e.width / 2 - e.x_bearing, cy - e.height / 2 - e.y_bearing);
    cairo_show_text(cr, text);
}

// A thermometer: a rounded tube and a bulb, then the "mercury" inside.
// No image file needed, and it stays sharp at any size.
static void draw_thermometer(cairo_t* cr, double x, double y, double h) {
    double tube = h * 0.22, bulb = h * 0.2;
    cairo_set_source_rgb(cr, 1, 1, 1);
    rounded_box(cr, x - tube / 2, y, tube, h - bulb, tube / 2);
    cairo_fill(cr);
    cairo_arc(cr, x, y + h - bulb, bulb, 0, 2 * G_PI);
    cairo_fill(cr);

    cairo_set_source_rgb(cr, 0.94, 0.27, 0.27);
    rounded_box(cr, x - tube / 4, y + h * 0.35, tube / 2, h * 0.5, tube / 4);
    cairo_fill(cr);
    cairo_arc(cr, x, y + h - bulb, bulb * 0.65, 0, 2 * G_PI);
    cairo_fill(cr);
}

void OverlayGraphics::draw(cairo_t* cr, double width, double height) const {
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 0, 0, 0, 0);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);

    double m = height * 0.05;
    rounded_box(cr, m, m, width - 2 * m, height - 2 * m, height * 0.06);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.6);
    cairo_fill(cr);

    double pad = height * 0.1;
    cairo_set_source_rgb(cr, 1, 1, 1);
    if (key_.empty()) {
        label(cr, m + pad, height / 2, height * 0.11,
              signal_.empty() ? "Waiting for a reading" : "Waiting for " + signal_);
        return;
    }
    const Reading& now = readings_.at(key_);

    // The scale: Graphics_Min to Graphics_Max, or, with Max 0, up to the
    // highest value in the graph (at least Min + 1), as in lesson 3.
    double low = min_, top = max_;
    if (top <= low) {
        top = std::max(low + 1, *std::max_element(history_.begin(), history_.end()));
    }

    // Left two thirds: the graph with its title. Right third: the gauge,
    // with a thermometer for a temperature.
    double gw = width * 0.62;
    std::string title = now.label + (now.unit.empty() ? "" : " (" + now.unit + ")") + ", last minute";
    label(cr, m + pad, m + pad + height * 0.1, height * 0.11, title);
    draw_graph(cr, m + pad, m + pad + height * 0.18, gw - 2 * pad,
               height - 2 * m - 2 * pad - height * 0.18, low, top);

    double right = m + gw;
    if (now.unit == "°C") {
        draw_thermometer(cr, right + height * 0.08, m + pad + height * 0.12, height * 0.5);
    }
    draw_gauge(cr, right + (width - m - right) * 0.6, height * 0.52, height * 0.24,
               std::clamp((now.value - low) / (top - low), 0.0, 1.0));
}

// Draw a new picture and hand it to the overlay.
void OverlayGraphics::update(Overlay& overlay) {
    axo_err* error     = nullptr;
    axo_buffer* buffer = axo_get_buffer(overlay.id, nullptr, &error);
    if (!buffer) {
        // No free buffer right now: skip; the next update catches up.
        axo_err_code code = axo_err_get_code(error);
        if (code != AXO_ERR_WAIT && code != AXO_ERR_NO_STREAM) {
            syslog(LOG_WARNING, "No buffer for overlay %d: %s", overlay.id,
                   axo_err_get_message(error));
        }
        axo_err_clear(&error);
        return;
    }
    // Overlay buffers are device memory, which is slow to write to. Draw in
    // ordinary memory first, then copy it over in one go.
    cairo_t* cr = cairo_create(overlay.surface.get());
    draw(cr, overlay.width, overlay.height);
    cairo_destroy(cr);
    cairo_surface_flush(overlay.surface.get());
    char* data = axo_buffer_get_data(buffer, nullptr);
    if (data && axo_buffer_get_byte_size(buffer) >= overlay.byte_size) {
        std::memcpy(data, cairo_image_surface_get_data(overlay.surface.get()), overlay.byte_size);
    }
    // Submit even when nothing was drawn: that's how the buffer goes back.
    if (!axo_submit_buffer(buffer, nullptr, &error)) {
        syslog(LOG_WARNING, "Could not show overlay %d: %s", overlay.id,
               axo_err_get_message(error));
        axo_err_clear(&error);
    }
}

// --- One overlay per stream -------------------------------------------------

void OverlayGraphics::add_overlay(unsigned stream_id, unsigned stream_w, unsigned stream_h) {
    axo_err* error  = nullptr;
    unsigned width  = stream_w * WIDTH_FRACTION;
    unsigned height = stream_h * HEIGHT_FRACTION;
    unsigned full_w = 0, full_h = 0;
    if (!axo_get_aligned_size(AXO_FORMAT_ARGB32, width, height, &full_w, &full_h, &error)) {
        syslog(LOG_ERR, "Could not size the overlay: %s", axo_err_get_message(error));
        axo_err_clear(&error);
        return;
    }
    const Place& place = PLACES[corner_ < 0 ? 3 : corner_];
    axo_props* props   = axo_props_new();
    axo_props_set_format(props, AXO_FORMAT_ARGB32);
    axo_props_set_size(props, full_w, full_h);
    axo_props_set_position(props, place.x, place.y);
    axo_props_set_anchor_point(props, place.anchor_x, place.anchor_y);
    axo_match* match = axo_match_new();
    axo_match_stream_id(match, stream_id);
    int id = axo_create_overlay(props, match, &error);
    axo_props_free(props);
    axo_match_free(match);
    if (id < 0) {
        // The stream may already be gone: then VDO tells us so in a moment.
        if (axo_err_get_code(error) != AXO_ERR_NO_STREAM) {
            syslog(LOG_ERR, "Could not create an overlay on stream %u: %s", stream_id,
                   axo_err_get_message(error));
        }
        axo_err_clear(&error);
        return;
    }
    auto overlay       = std::make_unique<Overlay>();
    overlay->id        = id;
    overlay->width     = width;
    overlay->height    = height;
    overlay->surface.reset(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, full_w, full_h));
    overlay->byte_size = static_cast<size_t>(full_w) * full_h * 4;
    overlay->stream_w  = stream_w;
    overlay->stream_h  = stream_h;
    syslog(LOG_INFO, "Stream %u (%ux%u): graphics are %ux%u", stream_id, stream_w, stream_h,
           width, height);
    update(*overlay);
    overlays_[stream_id] = std::move(overlay);
}

// VDO reports a stream starting or stopping.
gboolean OverlayGraphics::on_stream_event(GIOChannel*, GIOCondition condition, gpointer self) noexcept {
    auto* graphics = static_cast<OverlayGraphics*>(self);
    if (condition & (G_IO_ERR | G_IO_HUP)) {
        graphics->app_.exit("Lost the connection to VDO", EXIT_FAILURE);
        graphics->watch_ = 0;
        return G_SOURCE_REMOVE;
    }
    try {
        graphics->stream_event();
    } catch (const std::exception& e) {
        syslog(LOG_ERR, "Graphics: %s", e.what());
    }
    return G_SOURCE_CONTINUE;
}

void OverlayGraphics::stream_event() {
    GError* error = nullptr;
    Handle<VdoMap, g_object_unref> event(vdo_stream_get_event(events_.get(), &error));
    if (!event) {
        if (!g_error_matches(error, VDO_ERROR, VDO_ERROR_NO_EVENT)) {
            syslog(LOG_WARNING, "Could not read a stream event: %s", error ? error->message : "?");
        }
        g_clear_error(&error);
        return;
    }
    unsigned type = vdo_map_get_uint32(event.get(), "event", 0);
    unsigned id   = vdo_map_get_uint32(event.get(), "id", 0);
    if (type == VDO_STREAM_EVENT_EXISTING || type == VDO_STREAM_EVENT_CREATED) {
        Handle<VdoStream, g_object_unref> stream(vdo_stream_get(id, nullptr));
        Handle<VdoMap, g_object_unref> info(stream ? vdo_stream_get_info(stream.get(), nullptr)
                                                   : nullptr);
        unsigned w = info ? vdo_map_get_uint32(info.get(), "width", 0) : 0;
        unsigned h = info ? vdo_map_get_uint32(info.get(), "height", 0) : 0;
        if (w && h) {
            add_overlay(id, w, h);
        }
    } else if (type == VDO_STREAM_EVENT_CLOSED) {
        if (overlays_.erase(id)) {
            syslog(LOG_INFO, "Stream %u stopped", id);
        }
    }
}
