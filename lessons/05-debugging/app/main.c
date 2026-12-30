// Foundations 5: find out what your app is doing, and why it crashed.
//
// This app has bugs you can switch on from its settings ("Bug"):
//
//   none    works normally and logs a heartbeat
//   crash   reads through a NULL pointer: a segmentation fault
//   exit    gives up with an error, like a missing file or bad config
//   stuck   spins in a loop and stops logging: the app "hangs"
//
// Turn on "Verbose" to see LOG_DEBUG messages too. The lesson walks through
// what each bug looks like in the app log and how to track it down.

#include <axsdk/axparameter.h>
#include <glib-unix.h>
#include <glib.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <unistd.h>

#define APP_NAME "tut_debug"

typedef struct {
    const char* name;
    int celsius;
} Sensor;

static AXParameter* params;
static gchar* bug;  // the "Bug" setting: read at the start, then kept up to date by on_param_changed
static guint beats;

static gchar* get_param(const char* name) {
    gchar* value = NULL;
    if (!ax_parameter_get(params, name, &value, NULL)) {
        return g_strdup("");
    }
    return value;
}

// Bug 1: the lookup returns NULL for an unknown sensor, and the caller does
// not check. Reading ->celsius through NULL crashes the app.
static Sensor* find_sensor(const char* name) {
    static Sensor sensors[] = {{"inside", 21}, {"outside", 4}};
    for (size_t i = 0; i < G_N_ELEMENTS(sensors); i++) {
        if (strcmp(sensors[i].name, name) == 0) {
            return &sensors[i];
        }
    }
    return NULL;
}

static void apply_log_level(void) {
    gchar* verbose = get_param("Verbose");
    // setlogmask hides messages below a level before they reach the log.
    setlogmask(g_strcmp0(verbose, "yes") == 0 ? LOG_UPTO(LOG_DEBUG) : LOG_UPTO(LOG_INFO));
    g_free(verbose);
}

static gboolean on_tick(gpointer user_data) {
    (void)user_data;
    beats++;
    syslog(LOG_DEBUG, "tick %u (only visible with Verbose=yes)", beats);

    // Never read a setting on a timer. If it changes at that moment, the camera waits for this
    // app and this app waits for the camera, and both hang for 20 seconds.
    if (g_strcmp0(bug, "crash") == 0) {
        syslog(LOG_INFO, "Looking up the 'garage' sensor...");
        Sensor* sensor = find_sensor("garage");
        syslog(LOG_INFO, "Garage is %d C", sensor->celsius);
    } else if (g_strcmp0(bug, "exit") == 0) {
        syslog(LOG_ERR, "Could not open /does/not/exist.conf, giving up");
        exit(EXIT_FAILURE);
    } else if (g_strcmp0(bug, "stuck") == 0) {
        syslog(LOG_WARNING, "Entering a loop that never ends...");
        // volatile stops the compiler from removing the loop.
        for (volatile unsigned long i = 0;; i++) {
        }
    } else {
        Sensor* sensor = find_sensor(beats % 2 ? "inside" : "outside");
        syslog(LOG_INFO, "Heartbeat %u: %s is %d C", beats, sensor->name, sensor->celsius);
    }
    return G_SOURCE_CONTINUE;
}

static void on_param_changed(const gchar* name, const gchar* value, gpointer user_data) {
    (void)user_data;
    syslog(LOG_INFO, "%s changed to '%s'", name, value);
    if (g_str_has_suffix(name, ".Bug")) {
        g_free(bug);
        bug = g_strdup(value);
    } else if (g_str_has_suffix(name, ".Verbose")) {
        // setlogmask is safe to call from here; it does not use axparameter.
        setlogmask(g_strcmp0(value, "yes") == 0 ? LOG_UPTO(LOG_DEBUG) : LOG_UPTO(LOG_INFO));
    }
}

static gboolean on_signal(gpointer loop) {
    g_main_loop_quit(loop);
    return G_SOURCE_REMOVE;
}

int main(void) {
    openlog(APP_NAME, LOG_PID, LOG_USER);
    GError* error = NULL;
    params        = ax_parameter_new(APP_NAME, &error);
    if (!params) {
        syslog(LOG_ERR, "Could not open parameters: %s", error->message);
        return EXIT_FAILURE;
    }
    apply_log_level();
    bug = get_param("Bug");
    ax_parameter_register_callback(params, "Bug", on_param_changed, NULL, NULL);
    ax_parameter_register_callback(params, "Verbose", on_param_changed, NULL, NULL);

    syslog(LOG_INFO, "Started (pid %d)", getpid());
    g_timeout_add_seconds(3, on_tick, NULL);

    GMainLoop* loop = g_main_loop_new(NULL, FALSE);
    g_unix_signal_add(SIGTERM, on_signal, loop);
    g_unix_signal_add(SIGINT, on_signal, loop);
    g_main_loop_run(loop);

    g_main_loop_unref(loop);
    ax_parameter_free(params);
    g_free(bug);
    syslog(LOG_INFO, "Stopped");
    return EXIT_SUCCESS;
}
