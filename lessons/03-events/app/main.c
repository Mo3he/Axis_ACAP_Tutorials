// Foundations 3: send events the camera can act on.
//
// Events are how apps talk to the rest of the camera. Once an app declares an
// event, it appears in System -> Events -> Rules, where it can trigger any
// built-in action (send an MQTT message, record video, call a webhook, turn on
// an output, show text on the video...). No extra code needed.
//
// This app declares two kinds of events:
//
//   Switch     stateful: it is either on or off, like a light switch. It
//              follows the "Switch" setting. Rules can run *while* it is on.
//   Heartbeat  stateless: a pulse that happens at one moment, sent every
//              HeartbeatSeconds with a counter. Rules run *once* per pulse.

#include <axsdk/axevent.h>
#include <axsdk/axparameter.h>
#include <glib-unix.h>
#include <glib.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>

#define APP_NAME "tut_events"
#define APP_LABEL "Tutorial Events"

typedef struct {
    AXParameter* params;
    GHashTable* settings;  // the settings: name -> newest value
    AXEventHandler* events;
    guint switch_id;
    guint heartbeat_id;
    guint heartbeat_timer;
    gint beats;
    gint apply_pending;
} App;

// Every event starts with the same topic path:
//   tnsaxis:CameraApplicationPlatform / <app> / <event>
// The "nice names" are what people see in the camera's rule editor.
static AXEventKeyValueSet* new_topic(const char* event, const char* label) {
    AXEventKeyValueSet* set = ax_event_key_value_set_new();
    ax_event_key_value_set_add_key_value(set, "topic0", "tnsaxis", "CameraApplicationPlatform",
                                         AX_VALUE_TYPE_STRING, NULL);
    ax_event_key_value_set_add_key_value(set, "topic1", "tnsaxis", APP_NAME, AX_VALUE_TYPE_STRING,
                                         NULL);
    ax_event_key_value_set_add_nice_names(set, "topic1", "tnsaxis", APP_NAME, APP_LABEL, NULL);
    ax_event_key_value_set_add_key_value(set, "topic2", "tnsaxis", event, AX_VALUE_TYPE_STRING,
                                         NULL);
    ax_event_key_value_set_add_nice_names(set, "topic2", "tnsaxis", event, label, NULL);
    return set;
}

static guint declare(AXEventHandler* handler, AXEventKeyValueSet* set, gboolean stateless) {
    guint id      = 0;
    GError* error = NULL;
    if (!ax_event_handler_declare(handler, set, stateless, &id, NULL, NULL, &error)) {
        syslog(LOG_ERR, "Could not declare event: %s", error->message);
        exit(EXIT_FAILURE);
    }
    ax_event_key_value_set_free(set);
    return id;
}

static void send(App* app, guint id, AXEventKeyValueSet* values) {
    GError* error  = NULL;
    AXEvent* event = ax_event_new2(values, NULL);
    if (!ax_event_handler_send_event(app->events, id, event, &error)) {
        syslog(LOG_WARNING, "Could not send event: %s", error->message);
        g_error_free(error);
    }
    ax_event_free(event);
    ax_event_key_value_set_free(values);
}

// Asks the camera for a setting. Only for the start: later the camera may just be
// sending a change, and then the app and the camera wait for each other.
static gchar* get_param(App* app, const char* name) {
    gchar* value = NULL;
    if (!ax_parameter_get(app->params, name, &value, NULL)) {
        return g_strdup("");
    }
    return value;
}

// The newest value of a setting, as the camera sent it.
static const gchar* get_setting(App* app, const char* name) {
    const gchar* value = g_hash_table_lookup(app->settings, name);
    return value ? value : "";
}

static void send_switch(App* app) {
    gboolean active         = g_strcmp0(get_setting(app, "Switch"), "yes") == 0;
    AXEventKeyValueSet* set = ax_event_key_value_set_new();
    ax_event_key_value_set_add_key_value(set, "active", NULL, &active, AX_VALUE_TYPE_BOOL, NULL);
    send(app, app->switch_id, set);
    syslog(LOG_INFO, "Switch is now %s", active ? "ON" : "OFF");
}

static gboolean on_heartbeat(gpointer user_data) {
    App* app = user_data;
    app->beats++;
    AXEventKeyValueSet* set = ax_event_key_value_set_new();
    ax_event_key_value_set_add_key_value(set, "count", NULL, &app->beats, AX_VALUE_TYPE_INT, NULL);
    send(app, app->heartbeat_id, set);
    syslog(LOG_INFO, "Heartbeat %d", app->beats);
    return G_SOURCE_CONTINUE;
}

static void schedule_heartbeat(App* app) {
    int seconds = CLAMP(atoi(get_setting(app, "HeartbeatSeconds")), 0, 3600);
    if (app->heartbeat_timer) {
        g_source_remove(app->heartbeat_timer);
        app->heartbeat_timer = 0;
    }
    if (seconds > 0) {
        app->heartbeat_timer = g_timeout_add_seconds(seconds, on_heartbeat, app);
    }
    syslog(LOG_INFO, "Heartbeat every %d s%s", seconds, seconds ? "" : " (off)");
}

static gboolean apply_settings(gpointer user_data) {
    App* app = user_data;
    g_atomic_int_set(&app->apply_pending, 0);
    send_switch(app);
    schedule_heartbeat(app);
    return G_SOURCE_REMOVE;
}

static void on_param_changed(const gchar* name, const gchar* value, gpointer user_data) {
    App* app = user_data;
    // Keep the new value. The name comes as root.<app>.<setting>.
    const char* dot = strrchr(name, '.');
    g_hash_table_replace(app->settings, g_strdup(dot ? dot + 1 : name),
                         g_strdup(value ? value : ""));
    // Several settings often change at once; once the camera has reported them
    // all, apply them together, once (Foundations 2).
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

    app.params = ax_parameter_new(APP_NAME, &error);
    if (!app.params) {
        syslog(LOG_ERR, "Could not open parameters: %s", error->message);
        return EXIT_FAILURE;
    }
    app.settings = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    app.events   = ax_event_handler_new();

    // Stateful event: the "active" field is the state, so mark it as data.
    gboolean off            = FALSE;
    AXEventKeyValueSet* set = new_topic("Switch", "Switch");
    ax_event_key_value_set_add_key_value(set, "active", NULL, &off, AX_VALUE_TYPE_BOOL, NULL);
    ax_event_key_value_set_mark_as_data(set, "active", NULL, NULL);
    app.switch_id = declare(app.events, set, FALSE);

    // Stateless event with one data field.
    gint zero = 0;
    set       = new_topic("Heartbeat", "Heartbeat");
    ax_event_key_value_set_add_key_value(set, "count", NULL, &zero, AX_VALUE_TYPE_INT, NULL);
    ax_event_key_value_set_mark_as_data(set, "count", NULL, NULL);
    app.heartbeat_id = declare(app.events, set, TRUE);

    // Watch the settings and read their first values (Foundations 2).
    const char* names[] = {"Switch", "HeartbeatSeconds"};
    for (size_t i = 0; i < G_N_ELEMENTS(names); i++) {
        ax_parameter_register_callback(app.params, names[i], on_param_changed, &app, NULL);
        g_hash_table_replace(app.settings, g_strdup(names[i]), get_param(&app, names[i]));
    }

    // Give the event system a moment to publish the declarations first.
    g_timeout_add_seconds(2, apply_settings, &app);

    GMainLoop* loop = g_main_loop_new(NULL, FALSE);
    g_unix_signal_add(SIGTERM, on_signal, loop);
    g_unix_signal_add(SIGINT, on_signal, loop);
    g_main_loop_run(loop);

    // The events are not undeclared here, nor the handler freed: with the main
    // loop stopped, those calls wait 2 seconds for each event. The camera
    // removes the events when the app is gone.
    ax_parameter_free(app.params);
    g_hash_table_unref(app.settings);
    g_main_loop_unref(loop);
    syslog(LOG_INFO, "Stopped");
    return EXIT_SUCCESS;
}
