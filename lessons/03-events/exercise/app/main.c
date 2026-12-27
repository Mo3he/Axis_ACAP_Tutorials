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
#include <syslog.h>

#define APP_NAME "tut_events"
#define APP_LABEL "Tutorial Events"

typedef struct {
    AXParameter* params;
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
    // TODO 2: Add the event's own name as topic2 in the tnsaxis namespace, like topic1 above, with
    //    label as its nice name.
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
    // TODO 5: Make an AXEvent from values with ax_event_new2() and send it with
    //    ax_event_handler_send_event(). Log a warning if that fails, then free the event.
    ax_event_key_value_set_free(values);
}

static gchar* get_param(App* app, const char* name) {
    gchar* value = NULL;
    if (!ax_parameter_get(app->params, name, &value, NULL)) {
        return g_strdup("");
    }
    return value;
}

static void send_switch(App* app) {
    gchar* value     = get_param(app, "Switch");
    gboolean active  = g_strcmp0(value, "yes") == 0;
    AXEventKeyValueSet* set = ax_event_key_value_set_new();
    // TODO 6: Put active in the set as the bool field active and send it with send(app,
    //    app->switch_id, set).
    syslog(LOG_INFO, "Switch is now %s", active ? "ON" : "OFF");
    g_free(value);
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
    gchar* value = get_param(app, "HeartbeatSeconds");
    int seconds  = CLAMP(atoi(value), 0, 3600);
    g_free(value);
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
    (void)name;
    (void)value;
    App* app = user_data;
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
    app.events = ax_event_handler_new();

    // TODO 3: Declare the stateful Switch event: new_topic("Switch", "Switch"), a bool field
    //    active (FALSE to start) marked as data, then declare() it as not stateless into
    //    app.switch_id.

    // TODO 4: Declare the stateless Heartbeat event the same way, with an int field count (0 to
    //    start) marked as data, into app.heartbeat_id.

    ax_parameter_register_callback(app.params, "Switch", on_param_changed, &app, NULL);
    ax_parameter_register_callback(app.params, "HeartbeatSeconds", on_param_changed, &app, NULL);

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
    g_main_loop_unref(loop);
    syslog(LOG_INFO, "Stopped");
    return EXIT_SUCCESS;
}
