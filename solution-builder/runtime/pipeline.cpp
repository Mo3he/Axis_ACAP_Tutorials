#include "pipeline.h"

#include <cstdlib>
#include <gio/gio.h>
#include <syslog.h>
#include <vdo-buffer.h>
#include <vdo-error.h>
#include <vdo-map.h>

// How long one wait for a frame may take, so a stop request is noticed soon.
static constexpr gint32 FRAME_WAIT_MS = 500;

FramePipeline::FramePipeline(App& app, Spec spec) : app_(app) {
    // Video_Camera: which view to look at. 1 is the camera's first view;
    // with view areas set up, the next numbers are the view areas.
    camera_ = app.settings()->number("Video_Camera", 1, 1, 8);

    Handle<VdoMap, g_object_unref> settings(vdo_map_new());
    VdoPair32u resolution = {.w = spec.width, .h = spec.height};
    vdo_map_set_uint32(settings.get(), "channel", camera_);
    vdo_map_set_uint32(settings.get(), "format", VDO_FORMAT_YUV);
    vdo_map_set_string(settings.get(), "subformat", "NV12");
    vdo_map_set_pair32u(settings.get(), "resolution", resolution);
    vdo_map_set_double(settings.get(), "framerate", spec.fps);
    vdo_map_set_int32(settings.get(), "socket.timeout_ms", FRAME_WAIT_MS);

    GError* error = nullptr;
    stream_.reset(vdo_stream_new(settings.get(), nullptr, &error));
    if (!stream_) {
        throw_error("Could not create the video stream", error);
    }
    Handle<VdoMap, g_object_unref> info(vdo_stream_get_info(stream_.get(), &error));
    if (!info) {
        throw_error("Could not read the stream info", error);
    }
    width_  = vdo_map_get_uint32(info.get(), "width", spec.width);
    height_ = vdo_map_get_uint32(info.get(), "height", spec.height);
    pitch_  = vdo_map_get_uint32(info.get(), "pitch", width_);
    syslog(LOG_INFO, "Camera %u, frames: %dx%d NV12, row pitch %d", camera_, width_, height_,
           pitch_);
}

FramePipeline::~FramePipeline() {
    stop_and_join();
}

void FramePipeline::add(Analyzer& analyzer) {
    slots_.push_back({&analyzer, Clock::now()});
}

void FramePipeline::start() {
    GError* error = nullptr;
    if (!vdo_stream_start(stream_.get(), &error)) {
        throw_error("Could not start the stream", error);
    }
    thread_ = std::jthread([this](std::stop_token stop) { run(stop); });
}

void FramePipeline::stop_and_join() {
    if (thread_.joinable()) {
        thread_.request_stop();
        thread_.join();
    }
}

// The thread's top level: nothing may escape it.
void FramePipeline::run(std::stop_token stop) noexcept {
    try {
        loop(stop);
    } catch (const std::exception& e) {
        app_.exit(std::string("Video: ") + e.what(), EXIT_FAILURE);
    }
    for (Slot& slot : slots_) {
        try {
            slot.analyzer->finish();
        } catch (const std::exception& e) {
            syslog(LOG_WARNING, "An analyzer failed to finish: %s", e.what());
        }
    }
}

void FramePipeline::loop(std::stop_token stop) {
    auto next_check = Clock::now();
    bool first      = true;
    int waits       = 0;  // frame waits in a row that timed out
    while (!stop.stop_requested()) {
        GError* error     = nullptr;
        VdoBuffer* buffer = vdo_stream_get_buffer(stream_.get(), &error);
        if (!buffer) {
            if (g_error_matches(error, VDO_ERROR, VDO_ERROR_NO_DATA) ||
                g_error_matches(error, G_IO_ERROR, G_IO_ERROR_TIMED_OUT)) {
                if (++waits % 20 == 0) {
                    syslog(LOG_WARNING, "No frame for %d s (%s, code %d: %s)", waits * FRAME_WAIT_MS / 1000,
                           g_quark_to_string(error->domain), error->code, error->message);
                }
                g_clear_error(&error);
                continue;  // no frame yet: check for a stop request, then wait again
            }
            if (stop.stop_requested()) {
                g_clear_error(&error);
                break;
            }
            bool expected = vdo_error_is_expected(&error);
            std::string message =
                std::string(expected ? "Video restarted (" : "Could not get a frame (") +
                (error ? error->message : "?") + "), stopping";
            if (error) {
                syslog(LOG_INFO, "VDO error domain %s, code %d", g_quark_to_string(error->domain),
                       error->code);
            }
            g_clear_error(&error);
            // respawn starts the app again either way.
            app_.exit(message, expected ? EXIT_SUCCESS : EXIT_FAILURE);
            break;
        }

        waits    = 0;
        auto now = Clock::now();
        if (first) {
            first = false;
            syslog(LOG_INFO, "First frame");
        }
        std::shared_ptr<const Settings> settings = app_.settings();  // one snapshot per frame
        if (now >= next_check) {
            next_check = now + std::chrono::seconds(1);
            // Another view: stop, and the camera starts the app again
            // (runMode respawn), with a stream from the new view.
            if (static_cast<unsigned>(settings->number("Video_Camera", 1, 1, 8)) != camera_) {
                app_.exit("Camera changed, restarting", EXIT_SUCCESS);
                vdo_stream_buffer_unref(stream_.get(), &buffer, nullptr);
                break;
            }
        }

        Frame frame{static_cast<const uint8_t*>(vdo_buffer_get_data(buffer)), width_, height_,
                    pitch_, now};
        try {
            for (Slot& slot : slots_) {
                if (now >= slot.due) {
                    slot.due = now + slot.analyzer->interval();
                    slot.analyzer->analyze(frame, *settings);
                }
            }
        } catch (...) {
            vdo_stream_buffer_unref(stream_.get(), &buffer, nullptr);
            throw;
        }

        if (!vdo_stream_buffer_unref(stream_.get(), &buffer, &error)) {
            if (!vdo_error_is_expected(&error)) {
                std::string message = error ? error->message : "?";
                g_clear_error(&error);
                throw std::runtime_error("Could not return the buffer: " + message);
            }
            g_clear_error(&error);
        }
    }
}
