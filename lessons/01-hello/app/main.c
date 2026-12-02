// Foundations 1: the smallest useful ACAP.
//
// It writes to the system log (the "App log" in the camera web UI) and asks
// larod, the camera's inference service, which AI devices this camera has.
// The device names printed here are the ones later lessons load models on.

#include <larod.h>
#include <stdlib.h>
#include <syslog.h>

int main(void) {
    openlog("tut_hello", LOG_PID, LOG_USER);
    syslog(LOG_INFO, "Hello from your first ACAP!");

    larodConnection* conn = NULL;
    larodError* error     = NULL;
    if (!larodConnect(&conn, &error)) {
        syslog(LOG_ERR, "Could not connect to larod: %s", error->msg);
        larodClearError(&error);
        return EXIT_FAILURE;
    }

    size_t num_devices           = 0;
    const larodDevice** devices = larodListDevices(conn, &num_devices, &error);
    if (!devices) {
        syslog(LOG_ERR, "Could not list larod devices: %s", error->msg);
        larodClearError(&error);
        larodDisconnect(&conn, NULL);
        return EXIT_FAILURE;
    }

    syslog(LOG_INFO, "This camera has %zu larod devices:", num_devices);
    for (size_t i = 0; i < num_devices; i++) {
        const char* name = larodGetDeviceName(devices[i], &error);
        if (!name) {
            syslog(LOG_WARNING, "  (device %zu has no name: %s)", i, error->msg);
            larodClearError(&error);
            continue;
        }
        syslog(LOG_INFO, "  %s", name);
    }

    // The device list is owned by larod, so it is not freed here.
    larodDisconnect(&conn, NULL);
    syslog(LOG_INFO, "Done. Next: foundations 2 adds settings.");
    return EXIT_SUCCESS;
}
