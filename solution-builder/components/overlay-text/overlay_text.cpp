#include "overlay_text.h"

#include <cstdio>
#include <cstring>
#include <syslog.h>
#include <vdo-error.h>
#include <vdo-map.h>

static constexpr double WIDTH_FRACTION  = 0.26;
static constexpr double HEIGHT_FRACTION = 0.24;
static constexpr size_t MAX_ROWS        = 4;

// Where on the stream (-1 to 1 from the center), and which point of the
// overlay sits there (0 to 1 across the overlay).
struct Place {
    double x, y, anchor_x, anchor_y;
};
static constexpr Place PLACES[] = {
    {-1.0, -1.0, 0.0, 0.0},  // top left
    {1.0, -1.0, 1.0, 0.0},   // top right
    {-1.0, 1.0, 0.0, 1.0},   // bottom left
    {1.0, 1.0, 1.0, 1.0},    // bottom right
};

static void set_corner(axo_props* props, int corner) {
    axo_props_set_position(props, PLACES[corner].x, PLACES[corner].y);
    axo_props_set_anchor_point(props, PLACES[corner].anchor_x, PLACES[corner].anchor_y);
}

OverlayText::OverlayText(App& app) : app_(app) {
    // Connect to the overlay service, and get an event for every stream that
    // wants overlays, as in the Overlays lessons.
    axo_err* axo_error = nullptr;
    if (!axo_start(nullptr, &axo_error)) {
        std::string message = axo_err_get_message(axo_error);
        axo_err_clear(&axo_error);
        throw std::runtime_error("Could not start Axoverlay 2: " + message);
    }
    GError* error = nullptr;
    events_.reset(vdo_stream_get(0, &error));
    if (!events_) {
        axo_stop(nullptr);
        throw_error("Could not watch video streams", error);
    }
    Handle<VdoMap, g_object_unref> filter(vdo_map_new());
    vdo_map_set_string(filter.get(), "filter", "overlay");
    int fd = -1;
    if (!vdo_stream_attach(events_.get(), filter.get(), &error) ||
        (fd = vdo_stream_get_event_fd(events_.get(), &error)) < 0) {
        axo_stop(nullptr);
        throw_error("Could not watch video streams", error);
    }
    channel_.reset(g_io_channel_unix_new(fd));
    watch_ = g_io_add_watch(channel_.get(), static_cast<GIOCondition>(G_IO_IN | G_IO_PRI | G_IO_ERR | G_IO_HUP),
                            on_stream_event, this);
    // Redraw at most once a second, when something has changed.
    tick_ = g_timeout_add_seconds(1, on_tick, this);
}

OverlayText::~OverlayText() {
    g_source_remove(tick_);
    if (watch_) {
        g_source_remove(watch_);
    }
    overlays_.clear();  // before axo_stop()
    axo_stop(nullptr);
}

// --- What to show ----------------------------------------------------------

void OverlayText::on_message(const Message& message) {
    if (const Observation* reading = std::get_if<Observation>(&message)) {
        std::string value = to_text(reading->value);
        if (!reading->unit.empty()) {
            value += " " + reading->unit;
        }
        set_row(reading->source + "/" + reading->name, reading->label, value);
    } else if (const StateChange* state = std::get_if<StateChange>(&message)) {
        set_row(state->source + "/" + state->name, state->label, state->active ? "yes" : "no");
    }
}

void OverlayText::set_row(const std::string& key, const std::string& label,
                          const std::string& value) {
    for (Row& row : rows_) {
        if (row.key == key) {
            dirty_ |= row.value != value;
            row.value = value;
            return;
        }
    }
    rows_.push_back({key, label, value});  // the first report decides the order
    dirty_ = true;
}

void OverlayText::on_settings(const Settings& settings) {
    title_ = settings.text("Overlay_Title", "Camera");
    std::string position = settings.text("Overlay_Position", "bottomLeft");
    Corner corner = position == "topLeft"    ? Corner::TopLeft
                    : position == "topRight" ? Corner::TopRight
                    : position == "bottomRight" ? Corner::BottomRight
                                                : Corner::BottomLeft;
    unsigned r = 255, g = 255, b = 255;
    std::string color = settings.text("Overlay_TextColor", "#ffffff");
    if (std::sscanf(color.c_str(), "#%02x%02x%02x", &r, &g, &b) != 3) {
        syslog(LOG_WARNING, "Overlay_TextColor '%s' is not like #ffcc00, using white", color.c_str());
        r = g = b = 255;
    }
    color_   = {r / 255.0, g / 255.0, b / 255.0};
    opacity_ = settings.number("Overlay_BackgroundOpacity", 60, 0, 100) / 100.0;

    // A new corner: make the overlays again in the new place.
    if (corner != corner_) {
        corner_ = corner;
        std::vector<std::array<unsigned, 3>> streams;
        for (auto& [id, overlay] : overlays_) {
            streams.push_back({id, overlay->stream_w, overlay->stream_h});
        }
        overlays_.clear();
        for (auto [id, w, h] : streams) {
            add_overlay(id, w, h);
        }
    }
    dirty_ = true;
}

// --- Drawing ---------------------------------------------------------------

static void rounded_box(cairo_t* cr, double x0, double y0, double x1, double y1, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x1 - r, y0 + r, r, -G_PI / 2, 0);
    cairo_arc(cr, x1 - r, y1 - r, r, 0, G_PI / 2);
    cairo_arc(cr, x0 + r, y1 - r, r, G_PI / 2, G_PI);
    cairo_arc(cr, x0 + r, y0 + r, r, G_PI, 3 * G_PI / 2);
    cairo_close_path(cr);
}

void OverlayText::draw(cairo_t* cr, double width, double height) const {
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 0, 0, 0, 0);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);

    double m = height * 0.05;
    rounded_box(cr, m, m, width - m, height - m, height * 0.06);
    cairo_set_source_rgba(cr, 0, 0, 0, opacity_);
    cairo_fill(cr);

    double line = (height - 2 * m) / (MAX_ROWS + 1.6);
    double pad  = width * 0.05;
    auto [r, g, b] = color_;
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, line * 0.75);
    cairo_set_source_rgb(cr, r, g, b);
    cairo_move_to(cr, m + pad, m + line * 1.05);
    cairo_show_text(cr, title_.c_str());

    cairo_set_font_size(cr, line * 0.6);
    for (size_t i = 0; i < rows_.size() && i < MAX_ROWS; i++) {
        double baseline = m + line * (2.3 + i);
        cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_source_rgba(cr, r, g, b, 0.8);
        cairo_move_to(cr, m + pad, baseline);
        cairo_show_text(cr, rows_[i].label.c_str());

        cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_source_rgb(cr, r, g, b);
        cairo_text_extents_t e;
        cairo_text_extents(cr, rows_[i].value.c_str(), &e);
        cairo_move_to(cr, width - m - pad - e.x_advance, baseline);
        cairo_show_text(cr, rows_[i].value.c_str());
    }
}

// Draw a new picture and hand it to the overlay.
void OverlayText::update(Overlay& overlay) {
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

void OverlayText::update_all() {
    for (auto& [id, overlay] : overlays_) {
        update(*overlay);
    }
    dirty_ = false;
}

gboolean OverlayText::on_tick(gpointer self) noexcept {
    auto* sink = static_cast<OverlayText*>(self);
    if (sink->dirty_) {
        sink->update_all();
    }
    return G_SOURCE_CONTINUE;
}

void OverlayText::add_overlay(unsigned stream_id, unsigned stream_w, unsigned stream_h) {
    axo_err* error  = nullptr;
    unsigned width  = stream_w * WIDTH_FRACTION;
    unsigned height = stream_h * HEIGHT_FRACTION;
    unsigned full_w = 0, full_h = 0;
    if (!axo_get_aligned_size(AXO_FORMAT_ARGB32, width, height, &full_w, &full_h, &error)) {
        syslog(LOG_ERR, "Could not size the overlay: %s", axo_err_get_message(error));
        axo_err_clear(&error);
        return;
    }
    axo_props* props = axo_props_new();
    axo_props_set_format(props, AXO_FORMAT_ARGB32);
    axo_props_set_size(props, full_w, full_h);
    set_corner(props, static_cast<int>(corner_));
    axo_match* match = axo_match_new();
    axo_match_stream_id(match, stream_id);
    int id = axo_create_overlay(props, match, &error);
    axo_props_free(props);
    axo_match_free(match);
    if (id < 0) {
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
    syslog(LOG_INFO, "Stream %u (%ux%u): panel is %ux%u", stream_id, stream_w, stream_h, width,
           height);
    update(*overlay);
    overlays_[stream_id] = std::move(overlay);
}

// VDO reports a stream starting or stopping.
gboolean OverlayText::on_stream_event(GIOChannel*, GIOCondition condition, gpointer self) noexcept {
    auto* sink = static_cast<OverlayText*>(self);
    if (condition & (G_IO_ERR | G_IO_HUP)) {
        sink->app_.exit("Lost the connection to VDO", EXIT_FAILURE);
        sink->watch_ = 0;
        return G_SOURCE_REMOVE;
    }
    try {
        sink->stream_event();
    } catch (const std::exception& e) {
        syslog(LOG_ERR, "Overlay: %s", e.what());
    }
    return G_SOURCE_CONTINUE;
}

void OverlayText::stream_event() {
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
