#include "overlay_clock.h"

#include <array>
#include <cstring>
#include <ctime>
#include <syslog.h>
#include <vdo-error.h>
#include <vdo-map.h>
#include <vector>

// The clock's size, as a fraction of the stream's width and height.
static constexpr double WIDTH_FRACTION  = 0.3;
static constexpr double HEIGHT_FRACTION = 0.085;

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

OverlayClock::OverlayClock(App& app) : app_(app) {
    // axoverlay_ has connected to the overlay service. Listen for streams
    // that want overlays, as in lesson 1.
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
    // Check the time five times a second; redraw only when the text changes.
    tick_ = g_timeout_add(200, on_tick, this);
}

OverlayClock::~OverlayClock() {
    g_source_remove(tick_);
    if (watch_) {
        g_source_remove(watch_);
    }
    overlays_.clear();  // before axoverlay_ goes
}

void OverlayClock::on_settings(const Settings& settings) {
    std::string format = settings.text("Clock_Format", "%Y-%m-%d %H:%M:%S");
    std::string position = settings.text("Clock_Position", "topRight");
    int corner           = 1;
    for (int i = 0; i < 4; i++) {
        if (position == PLACES[i].name) {
            corner = i;
        }
    }
    if (format == format_ && corner == corner_) {
        return;
    }
    format_ = format;
    shown_.clear();  // redraw at the next tick, in the new format
    syslog(LOG_INFO, "Clock: '%s' in the %s corner", format_.c_str(), PLACES[corner].name);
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

// --- Drawing ---------------------------------------------------------------

// The time now in the chosen format, such as "2026-12-08 08:30:00".
std::string OverlayClock::now_text() const {
    char text[128];
    std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    if (std::strftime(text, sizeof(text), format_.c_str(), &local) == 0) {
        return "?";  // an empty or too long format
    }
    return text;
}

void OverlayClock::draw(cairo_t* cr, double width, double height) const {
    // Start from fully transparent: the surface keeps what was drawn last time.
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 0, 0, 0, 0);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);

    // A dark, see-through box with rounded corners, a little away from the
    // edge of the picture.
    double m  = height * 0.15;
    double x0 = m, y0 = m, x1 = width - m, y1 = height - m;
    double r  = (y1 - y0) * 0.25;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x1 - r, y0 + r, r, -G_PI / 2, 0);
    cairo_arc(cr, x1 - r, y1 - r, r, 0, G_PI / 2);
    cairo_arc(cr, x0 + r, y1 - r, r, G_PI / 2, G_PI);
    cairo_arc(cr, x0 + r, y0 + r, r, G_PI, 3 * G_PI / 2);
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.55);
    cairo_fill(cr);

    // The text, in white, centered in the box. A longer format, such as one
    // with the date, gets a smaller font, so it always fits.
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, (y1 - y0) * 0.65);
    cairo_text_extents_t extents;
    cairo_text_extents(cr, shown_.c_str(), &extents);
    double room = (x1 - x0) * 0.9;
    if (extents.width > room) {
        cairo_set_font_size(cr, (y1 - y0) * 0.65 * room / extents.width);
        cairo_text_extents(cr, shown_.c_str(), &extents);
    }
    cairo_move_to(cr, (width - extents.width) / 2 - extents.x_bearing,
                  (height - extents.height) / 2 - extents.y_bearing);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_show_text(cr, shown_.c_str());
}

// Draw a new picture and hand it to the overlay.
void OverlayClock::update(Overlay& overlay) {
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

gboolean OverlayClock::on_tick(gpointer self) noexcept {
    auto* clock = static_cast<OverlayClock*>(self);
    try {
        std::string text = clock->now_text();
        if (text != clock->shown_) {
            clock->shown_ = text;
            for (auto& [id, overlay] : clock->overlays_) {
                clock->update(*overlay);
            }
        }
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "Clock: %s", e.what());
    }
    return G_SOURCE_CONTINUE;
}

// --- One overlay per stream -------------------------------------------------

void OverlayClock::add_overlay(unsigned stream_id, unsigned stream_w, unsigned stream_h) {
    axo_err* error  = nullptr;
    unsigned width  = stream_w * WIDTH_FRACTION;
    unsigned height = stream_h * HEIGHT_FRACTION;
    unsigned full_w = 0, full_h = 0;
    if (!axo_get_aligned_size(AXO_FORMAT_ARGB32, width, height, &full_w, &full_h, &error)) {
        syslog(LOG_ERR, "Could not size the overlay: %s", axo_err_get_message(error));
        axo_err_clear(&error);
        return;
    }
    const Place& place = PLACES[corner_ < 0 ? 1 : corner_];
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
    syslog(LOG_INFO, "Stream %u (%ux%u): clock is %ux%u", stream_id, stream_w, stream_h, width,
           height);
    if (shown_.empty()) {
        shown_ = now_text();
    }
    update(*overlay);
    overlays_[stream_id] = std::move(overlay);
}

// VDO reports a stream starting or stopping.
gboolean OverlayClock::on_stream_event(GIOChannel*, GIOCondition condition, gpointer self) noexcept {
    auto* clock = static_cast<OverlayClock*>(self);
    if (condition & (G_IO_ERR | G_IO_HUP)) {
        clock->app_.exit("Lost the connection to VDO", EXIT_FAILURE);
        clock->watch_ = 0;
        return G_SOURCE_REMOVE;
    }
    try {
        clock->stream_event();
    } catch (const std::exception& e) {
        syslog(LOG_ERR, "Clock: %s", e.what());
    }
    return G_SOURCE_CONTINUE;
}

void OverlayClock::stream_event() {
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
