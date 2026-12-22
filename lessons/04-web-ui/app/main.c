// Foundations 4: a web page for your app, served through the camera.
//
// Two pieces work together:
//
//   html/index.html   a static page. The camera serves it for you at
//                     /local/tut_webui/index.html and links it from the
//                     app's "Open" button (manifest: "settingPage").
//
//   this program      a tiny HTTP server on 127.0.0.1:2300. It is NOT
//                     reachable from the network. The camera forwards
//                     /local/tut_webui/api/... to it only after the
//                     user has logged in as an administrator (manifest:
//                     "reverseProxy"). The camera handles login and HTTPS.
//
// API:
//   GET  api/status   {"uptime": 12, "clicks": 3, "message": "..."}
//   POST api/click    adds one click
//   POST api/message  body is the new message, saved as a parameter
//
// A POST must carry the header X-Tut-Action, which the page sends. Without it
// the answer is 403, so that other websites can't use the user's login.

#include <axsdk/axparameter.h>
#include <gio/gio.h>
#include <glib-unix.h>
#include <glib.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>

#define APP_NAME "tut_webui"
#define PORT 2300
#define MAX_REQUEST 8192
#define MAX_MESSAGE 200

typedef struct {
    AXParameter* params;
    gint64 started;
    guint clicks;
} App;

static gchar* json_string(const char* text) {
    GString* out = g_string_new("\"");
    for (const char* c = text; *c; c++) {
        switch (*c) {
            case '"':
                g_string_append(out, "\\\"");
                break;
            case '\\':
                g_string_append(out, "\\\\");
                break;
            default:
                if ((unsigned char)*c < 0x20) {
                    g_string_append_printf(out, "\\u%04x", *c);
                } else {
                    g_string_append_c(out, *c);
                }
        }
    }
    g_string_append_c(out, '"');
    // Copy, then free: g_string_free(out, FALSE) would need a newer GLib
    // than some cameras have, when built with this SDK.
    gchar* result = g_strdup(out->str);
    g_string_free(out, TRUE);
    return result;
}

static void respond(GOutputStream* out, const char* status, const char* type, const char* body) {
    gchar* response = g_strdup_printf(
        "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
        "Cache-Control: no-store\r\nConnection: close\r\n\r\n%s",
        status, type, strlen(body), body);
    g_output_stream_write_all(out, response, strlen(response), NULL, NULL, NULL);
    g_free(response);
}

static void send_status(App* app, GOutputStream* out) {
    gchar* message = NULL;
    if (!ax_parameter_get(app->params, "Message", &message, NULL)) {
        message = g_strdup("");
    }
    gchar* quoted = json_string(message);
    gchar* body   = g_strdup_printf("{\"uptime\": %" G_GINT64_FORMAT ", \"clicks\": %u, \"message\": %s}",
                                    (g_get_monotonic_time() - app->started) / G_USEC_PER_SEC,
                                    app->clicks, quoted);
    respond(out, "200 OK", "application/json", body);
    g_free(body);
    g_free(quoted);
    g_free(message);
}

static void save_message(App* app, GOutputStream* out, const char* body) {
    gchar* message = g_strstrip(g_strdup(body));
    // A line break in a parameter breaks the next app upgrade, so never store one.
    g_strdelimit(message, "\r\n", ' ');
    if (strlen(message) > MAX_MESSAGE) {
        message[MAX_MESSAGE] = '\0';
    }
    GError* error = NULL;
    if (ax_parameter_set(app->params, "Message", message, TRUE, &error)) {
        syslog(LOG_INFO, "Message set to '%s' from the web page", message);
        respond(out, "200 OK", "application/json", "{\"ok\": true}");
    } else {
        syslog(LOG_ERR, "Could not save Message: %s", error->message);
        respond(out, "500 Internal Server Error", "application/json", "{\"ok\": false}");
        g_error_free(error);
    }
    g_free(message);
}

// Read one HTTP request (headers plus a small body) and answer it.
static gboolean on_request(GSocketService* service, GSocketConnection* connection, GObject* source,
                           gpointer user_data) {
    (void)service;
    (void)source;
    App* app            = user_data;
    GInputStream* in    = g_io_stream_get_input_stream(G_IO_STREAM(connection));
    GOutputStream* out  = g_io_stream_get_output_stream(G_IO_STREAM(connection));
    gchar buffer[MAX_REQUEST];
    gsize total = 0, header_length = 0;
    glong content_length = 0;
    gboolean has_action_header = FALSE;

    while (total < sizeof(buffer) - 1) {
        gssize got = g_input_stream_read(in, buffer + total, sizeof(buffer) - 1 - total, NULL, NULL);
        if (got <= 0) {
            break;
        }
        total += got;
        buffer[total]    = '\0';
        gchar* end       = strstr(buffer, "\r\n\r\n");
        if (!end) {
            continue;
        }
        header_length  = end - buffer + 4;
        gchar* headers = g_ascii_strdown(buffer, header_length);
        gchar* field   = strstr(headers, "content-length:");
        content_length = field ? strtol(field + strlen("content-length:"), NULL, 10) : 0;
        // Header names may be in any case, so look in the lowercase copy.
        has_action_header = strstr(headers, "\r\nx-tut-action:") != NULL;
        g_free(headers);
        if (total - header_length >= (gsize)content_length) {
            break;
        }
    }

    if (header_length == 0) {
        respond(out, "400 Bad Request", "text/plain", "bad request\n");
    } else {
        // Request line: "GET /api/status HTTP/1.1". Match on the end of the path
        // so it works whatever prefix the camera forwards.
        gchar** parts = g_strsplit(buffer, " ", 3);
        const char* method = parts[0];
        const char* path   = parts[1] ? parts[1] : "";
        gchar* body        = g_strndup(buffer + header_length, total - header_length);

        if (g_str_equal(method, "POST") && !has_action_header) {
            // Not from our page: maybe a form on another website, sent with the user's login.
            respond(out, "403 Forbidden", "text/plain", "missing X-Tut-Action header\n");
        } else if (g_str_equal(method, "GET") && g_str_has_suffix(path, "/status")) {
            send_status(app, out);
        } else if (g_str_equal(method, "POST") && g_str_has_suffix(path, "/click")) {
            app->clicks++;
            send_status(app, out);
        } else if (g_str_equal(method, "POST") && g_str_has_suffix(path, "/message")) {
            save_message(app, out, body);
        } else {
            respond(out, "404 Not Found", "text/plain", "not found\n");
        }
        g_free(body);
        g_strfreev(parts);
    }
    g_io_stream_close(G_IO_STREAM(connection), NULL, NULL);
    return TRUE;
}

static gboolean on_signal(gpointer loop) {
    g_main_loop_quit(loop);
    return G_SOURCE_REMOVE;
}

int main(void) {
    openlog(APP_NAME, LOG_PID, LOG_USER);
    App app       = {.started = g_get_monotonic_time()};
    GError* error = NULL;

    app.params = ax_parameter_new(APP_NAME, &error);
    if (!app.params) {
        syslog(LOG_ERR, "Could not open parameters: %s", error->message);
        return EXIT_FAILURE;
    }

    // Listen on loopback only: the camera's reverse proxy is the way in.
    GSocketService* service = g_socket_service_new();
    GInetAddress* loopback  = g_inet_address_new_loopback(G_SOCKET_FAMILY_IPV4);
    GSocketAddress* address = g_inet_socket_address_new(loopback, PORT);
    if (!g_socket_listener_add_address(G_SOCKET_LISTENER(service), address, G_SOCKET_TYPE_STREAM,
                                       G_SOCKET_PROTOCOL_TCP, NULL, NULL, &error)) {
        // Usually another app already uses the port.
        syslog(LOG_ERR, "Could not listen on 127.0.0.1:%d: %s", PORT, error->message);
        return EXIT_FAILURE;
    }
    g_object_unref(address);
    g_object_unref(loopback);
    g_signal_connect(service, "incoming", G_CALLBACK(on_request), &app);
    g_socket_service_start(service);
    syslog(LOG_INFO, "Web API listening on 127.0.0.1:%d", PORT);

    GMainLoop* loop = g_main_loop_new(NULL, FALSE);
    g_unix_signal_add(SIGTERM, on_signal, loop);
    g_unix_signal_add(SIGINT, on_signal, loop);
    g_main_loop_run(loop);

    g_socket_service_stop(service);
    g_object_unref(service);
    g_main_loop_unref(loop);
    ax_parameter_free(app.params);
    syslog(LOG_INFO, "Stopped");
    return EXIT_SUCCESS;
}
