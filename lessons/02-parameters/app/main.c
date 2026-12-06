// Foundations 2: settings with parameters.
//
// Parameters are the simplest way to give an app settings. They are declared
// in manifest.json under "paramConfig", the camera stores them for you, and
// they show up automatically under Apps -> (your app) -> Settings.
//
// This app logs a message on a timer. Change Message, IntervalSeconds or
// Enabled in the camera's web UI (or with tools/cam.sh set) and watch the app
// react immediately, without restarting.

#include <axsdk/axparameter.h>
#include <glib-unix.h>
#include <glib.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>

#define APP_NAME "tut_params"

typedef struct {
    AXParameter* params;
    guint timer;
    gboolean enabled;
    gchar* message;
    guint interval;
    gint apply_pending;
} App;

static gchar* get_param(App* app, const char* name) {
    GError* error = NULL;
    gchar* value  = NULL;
    if (!ax_parameter_get(app->params, name, &value, &error)) {
        syslog(LOG_WARNING, "Could not read %s: %s", name, error->message);
        g_error_free(error);
        return g_strdup("");
    }
    return value;
}

static gboolean on_tick(gpointer user_data) {
    App* app = user_data;
    syslog(LOG_INFO, "%s", app->message);
    return G_SOURCE_CONTINUE;
}

// Read every parameter and (re)start the timer to match them.
static gboolean apply_settings(gpointer user_data) {
    App* app = user_data;
    g_atomic_int_set(&app->apply_pending, 0);

    gchar* enabled  = get_param(app, "Enabled");
    gchar* interval = get_param(app, "IntervalSeconds");
    g_free(app->message);
    app->message  = get_param(app, "Message");
    app->enabled  = g_strcmp0(enabled, "yes") == 0;
    app->interval = CLAMP(atoi(interval), 1, 3600);
    g_free(enabled);
    g_free(interval);

    if (app->timer) {
        g_source_remove(app->timer);
        app->timer = 0;
    }
    if (app->enabled) {
        app->timer = g_timeout_add_seconds(app->interval, on_tick, app);
    }
    syslog(LOG_INFO,
           "Settings: Enabled=%s IntervalSeconds=%u Message='%s'",
           app->enabled ? "yes" : "no",
           app->interval,
           app->message);
    return G_SOURCE_REMOVE;
}

// Called by axparameter when a setting changes. It runs inside axparameter and
// must not call ax_parameter_* (that would deadlock), so it only schedules
// apply_settings() on the main loop, a moment later.
static void on_param_changed(const gchar* name, const gchar* value, gpointer user_data) {
    syslog(LOG_INFO, "%s changed to '%s'", name, value);
    App* app = user_data;
    // Several settings often change at once, and the camera reports them one at
    // a time. Reading the settings before it's done deadlocks too, so wait a
    // moment (300 ms), then apply them together, once.
    if (g_atomic_int_compare_and_exchange(&app->apply_pending, 0, 1)) {
        g_timeout_add(300, apply_settings, app);
    }
}

static gboolean on_signal(gpointer loop) {
    g_main_loop_quit(loop);
    return G_SOURCE_REMOVE;
}

int main(void) {
    openlog(APP_NAME, LOG_PID, LOG_USER);
    App app       = {0};
    GError* error = NULL;

    // Passing the app name gives short names ("Message") for our own parameters.
    app.params = ax_parameter_new(APP_NAME, &error);
    if (!app.params) {
        syslog(LOG_ERR, "Could not open parameters: %s", error->message);
        return EXIT_FAILURE;
    }

    const char* names[] = {"Enabled", "Message", "IntervalSeconds"};
    for (size_t i = 0; i < G_N_ELEMENTS(names); i++) {
        if (!ax_parameter_register_callback(app.params, names[i], on_param_changed, &app, &error)) {
            syslog(LOG_ERR, "Could not watch %s: %s", names[i], error->message);
            return EXIT_FAILURE;
        }
    }

    apply_settings(&app);

    GMainLoop* loop = g_main_loop_new(NULL, FALSE);
    g_unix_signal_add(SIGTERM, on_signal, loop);
    g_unix_signal_add(SIGINT, on_signal, loop);
    g_main_loop_run(loop);

    g_main_loop_unref(loop);
    ax_parameter_free(app.params);
    g_free(app.message);
    syslog(LOG_INFO, "Stopped");
    return EXIT_SUCCESS;
}
