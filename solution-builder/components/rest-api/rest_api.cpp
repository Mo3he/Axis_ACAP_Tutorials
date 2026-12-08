#include "rest_api.h"

#include <cstdlib>
#include <cstring>
#include <syslog.h>

// The same port as in the manifest's reverseProxy: "http://127.0.0.1:2306".
static constexpr guint16 PORT     = 2306;
static constexpr size_t MAX_REQUEST = 8192;

RestApi::RestApi(App&) {
    // Listen on loopback only: the camera's reverse proxy is the way in, and
    // it lets only logged-in administrators through.
    service_.reset(g_socket_service_new());
    Handle<GInetAddress, g_object_unref> loopback(g_inet_address_new_loopback(G_SOCKET_FAMILY_IPV4));
    Handle<GSocketAddress, g_object_unref> address(g_inet_socket_address_new(loopback.get(), PORT));
    GError* error = nullptr;
    if (!g_socket_listener_add_address(G_SOCKET_LISTENER(service_.get()), address.get(),
                                       G_SOCKET_TYPE_STREAM, G_SOCKET_PROTOCOL_TCP, nullptr,
                                       nullptr, &error)) {
        throw_error("Could not listen on 127.0.0.1:" + std::to_string(PORT), error);
    }
    signal_ = g_signal_connect(service_.get(), "incoming", G_CALLBACK(on_incoming), this);
    g_socket_service_start(service_.get());
    syslog(LOG_INFO, "REST API listening on 127.0.0.1:%u", PORT);
    // Every 15 s: a comment line on the streams, which keeps them open.
    ping_ = g_timeout_add_seconds(15, on_ping, this);
}

RestApi::~RestApi() {
    g_source_remove(ping_);
    if (timer_) {
        g_source_remove(timer_);
    }
    g_socket_service_stop(service_.get());
    g_signal_handler_disconnect(service_.get(), signal_);
    for (auto& connection : streams_) {
        g_io_stream_close(G_IO_STREAM(connection.get()), nullptr, nullptr);
    }
}

// --- What to tell ------------------------------------------------------------

void RestApi::on_message(const Message& message) {
    std::string key = std::visit([](const auto& m) { return m.source + "/" + m.name; }, message);
    latest_.insert_or_assign(key, message);
    changed_ = true;
}

void RestApi::on_settings(const Settings& settings) {
    int interval = settings.number("Api_IntervalSeconds", 2, 1, 3600);
    if (interval == interval_) {
        return;
    }
    interval_ = interval;
    if (timer_) {
        g_source_remove(timer_);
    }
    timer_ = g_timeout_add_seconds(interval_, on_timer, this);
    syslog(LOG_INFO, "REST API: live status at most every %d s", interval_);
}

static json_t* json_value(const Value& value) {
    if (const bool* b = std::get_if<bool>(&value)) {
        return json_boolean(*b);
    }
    if (const double* d = std::get_if<double>(&value)) {
        return json_real(*d);
    }
    return json_string(std::get<std::string>(value).c_str());
}

// {"readings": {"health/temperature": {"label": "Temperature", "value": 52.1, "unit": "°C"}},
//  "states": {"color/match": {"label": "Color matches", "active": true, "data": {...}}},
//  "detections": {"detect/objects": {"label": "Objects", "objects": [{...}]}}}
std::string RestApi::status_json() const {
    json_t* readings   = json_object();
    json_t* states     = json_object();
    json_t* detections = json_object();
    for (const auto& [key, message] : latest_) {
        json_t* item = json_object();
        if (const Observation* reading = std::get_if<Observation>(&message)) {
            json_object_set_new(item, "label", json_string(reading->label.c_str()));
            json_object_set_new(item, "value", json_value(reading->value));
            json_object_set_new(item, "unit", json_string(reading->unit.c_str()));
            json_object_set_new(readings, key.c_str(), item);
        } else if (const StateChange* state = std::get_if<StateChange>(&message)) {
            json_t* data = json_object();
            for (const auto& [name, value] : state->data) {
                json_object_set_new(data, name.c_str(), json_string(value.c_str()));
            }
            json_object_set_new(item, "label", json_string(state->label.c_str()));
            json_object_set_new(item, "active", json_boolean(state->active));
            json_object_set_new(item, "data", data);
            json_object_set_new(states, key.c_str(), item);
        } else if (const Detections* found = std::get_if<Detections>(&message)) {
            json_t* objects = json_array();
            for (const Detection& d : found->objects) {
                json_t* object = json_object();
                json_object_set_new(object, "label", json_string(d.label.c_str()));
                json_object_set_new(object, "score", json_real(d.score));
                json_object_set_new(object, "left", json_real(d.left));
                json_object_set_new(object, "top", json_real(d.top));
                json_object_set_new(object, "width", json_real(d.width));
                json_object_set_new(object, "height", json_real(d.height));
                json_array_append_new(objects, object);
            }
            json_object_set_new(item, "label", json_string(found->label.c_str()));
            json_object_set_new(item, "objects", objects);
            json_object_set_new(detections, key.c_str(), item);
        }
    }
    json_t* status = json_object();
    json_object_set_new(status, "readings", readings);
    json_object_set_new(status, "states", states);
    json_object_set_new(status, "detections", detections);
    // JSON_REAL_PRECISION(4): 52.1 and 1.4, not 1.3999999999999999
    char* text = json_dumps(status, JSON_COMPACT | JSON_REAL_PRECISION(4));
    json_decref(status);
    std::string result = text ? text : "{}";
    free(text);
    return result;
}

// --- HTTP (Foundations lesson 4, IoT lesson 5) --------------------------------

// extra: more header lines, such as "Allow: GET\r\n", or "".
static void respond(GOutputStream* out, const char* status, const std::string& body,
                    const char* extra = "") {
    std::string response = std::string("HTTP/1.1 ") + status +
                           "\r\nContent-Type: application/json\r\nContent-Length: " +
                           std::to_string(body.size()) + "\r\nCache-Control: no-store\r\n" + extra +
                           "Connection: close\r\n\r\n" + body;
    g_output_stream_write_all(out, response.data(), response.size(), nullptr, nullptr, nullptr);
}

gboolean RestApi::on_incoming(GSocketService*, GSocketConnection* connection, GObject*,
                              gpointer self) noexcept {
    try {
        static_cast<RestApi*>(self)->request(connection);
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "REST API: %s", e.what());
    }
    return TRUE;  // handled
}

// Read one HTTP request and answer it, on the main loop.
void RestApi::request(GSocketConnection* connection) {
    GInputStream* in   = g_io_stream_get_input_stream(G_IO_STREAM(connection));
    GOutputStream* out = g_io_stream_get_output_stream(G_IO_STREAM(connection));
    // Reading and writing wait for the client. Give up after 5 s, so one slow
    // client can't hold up the whole app for long.
    g_socket_set_timeout(g_socket_connection_get_socket(connection), 5);
    std::string text;
    char buffer[1024];
    while (text.find("\r\n\r\n") == std::string::npos && text.size() < MAX_REQUEST) {
        gssize got = g_input_stream_read(in, buffer, sizeof(buffer), nullptr, nullptr);
        if (got <= 0) {
            break;
        }
        text.append(buffer, got);
    }
    // "GET /local/<app>/api/status HTTP/1.1": the method, and the end of the
    // path, without a query string such as "?x=1". A GET has no body to read.
    size_t space = text.find(' ');
    size_t end   = space == std::string::npos ? space : text.find_first_of(" ?", space + 1);
    if (text.find("\r\n\r\n") == std::string::npos || end == std::string::npos) {
        respond(out, "400 Bad Request", R"({"error":"bad request"})");
        g_io_stream_close(G_IO_STREAM(connection), nullptr, nullptr);
        return;
    }
    std::string method = text.substr(0, space);
    std::string path   = text.substr(space + 1, end - space - 1);

    if (path.ends_with("/events") && method == "GET") {
        open_stream(connection);
        return;  // keep the connection open
    }
    if (path.ends_with("/status") && method == "GET") {
        respond(out, "200 OK", status_json());
    } else if (path.ends_with("/status") || path.ends_with("/events")) {
        respond(out, "405 Method Not Allowed", R"({"error":"use GET"})", "Allow: GET\r\n");
    } else {
        respond(out, "404 Not Found", R"({"error":"not found"})");
    }
    g_io_stream_close(G_IO_STREAM(connection), nullptr, nullptr);
}

// --- Live status: Server-Sent Events ------------------------------------------

// GET api/events: answer with headers but no length, keep the connection,
// and write the status to it whenever it changes (on_timer).
void RestApi::open_stream(GSocketConnection* connection) {
    GOutputStream* out = g_io_stream_get_output_stream(G_IO_STREAM(connection));
    std::string first  = "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\n"
                         "Cache-Control: no-store\r\nConnection: keep-alive\r\n\r\n"
                         "data: " + status_json() + "\n\n";
    if (g_output_stream_write_all(out, first.data(), first.size(), nullptr, nullptr, nullptr)) {
        streams_.emplace_back(G_SOCKET_CONNECTION(g_object_ref(connection)));
        syslog(LOG_INFO, "REST API: live status opened, %zu open", streams_.size());
    }
}

// Write text to every open stream, and forget the ones whose browser left.
void RestApi::write_to_streams(const std::string& text) {
    std::erase_if(streams_, [&text](const auto& connection) {
        GOutputStream* out = g_io_stream_get_output_stream(G_IO_STREAM(connection.get()));
        if (g_output_stream_write_all(out, text.data(), text.size(), nullptr, nullptr, nullptr)) {
            return false;
        }
        g_io_stream_close(G_IO_STREAM(connection.get()), nullptr, nullptr);
        syslog(LOG_INFO, "REST API: live status closed");
        return true;
    });
}

gboolean RestApi::on_timer(gpointer self) noexcept {
    auto* api = static_cast<RestApi*>(self);
    try {
        if (api->changed_ && !api->streams_.empty()) {
            api->write_to_streams("data: " + api->status_json() + "\n\n");
        }
        api->changed_ = false;
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "REST API: %s", e.what());
    }
    return G_SOURCE_CONTINUE;
}

// A comment line, which browsers ignore. It keeps quiet streams alive
// through proxies that close connections with nothing to send.
gboolean RestApi::on_ping(gpointer self) noexcept {
    try {
        static_cast<RestApi*>(self)->write_to_streams(": ping\n\n");
    } catch (const std::exception& e) {
        syslog(LOG_WARNING, "REST API: %s", e.what());
    }
    return G_SOURCE_CONTINUE;
}
