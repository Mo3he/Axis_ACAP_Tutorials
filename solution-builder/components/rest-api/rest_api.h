// REST API (from the IoT track, lesson 5): a small web server of the app's
// own, which the camera's reverse proxy makes reachable, after the login, at
// /local/<app>/api/...:
//
//   GET api/status   the newest reading, state and detections of every
//                    part, as JSON
//   GET api/events   a stream that never ends (Server-Sent Events): the same
//                    JSON again whenever something changed, at most every
//                    Api_IntervalSeconds
//
// Settings (prefix Api_): IntervalSeconds.
#pragma once

#include <gio/gio.h>
#include <jansson.h>
#include <map>
#include <string>
#include <vector>

#include "app.h"

class RestApi final : public Sink {
public:
    explicit RestApi(App& app);
    ~RestApi() override;
    RestApi(const RestApi&)            = delete;
    RestApi& operator=(const RestApi&) = delete;

    void on_message(const Message& message) override;
    void on_settings(const Settings& settings) override;

private:
    std::string status_json() const;
    void request(GSocketConnection* connection);
    void open_stream(GSocketConnection* connection);
    void write_to_streams(const std::string& text);

    static gboolean on_incoming(GSocketService*, GSocketConnection* connection, GObject*,
                                gpointer self) noexcept;
    static gboolean on_timer(gpointer self) noexcept;
    static gboolean on_ping(gpointer self) noexcept;

    std::map<std::string, Message> latest_;  // "source/name" -> newest message
    bool changed_  = false;                  // since the streams last got it
    int interval_  = 0;
    guint timer_   = 0;
    guint ping_    = 0;
    gulong signal_ = 0;
    Handle<GSocketService, g_object_unref> service_;
    std::vector<Handle<GSocketConnection, g_object_unref>> streams_;  // open api/events
};
