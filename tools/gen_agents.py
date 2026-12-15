#!/usr/bin/env python3
"""Write the AGENTS.md of every tutorial track repo.

Each track's AGENTS.md is its own intro (below) plus this repo's AGENTS.md
from "## How the apps are built" on, without the solution builder section.
Run from anywhere: python3 tools/gen_agents.py [repo ...]. The track repos
must be checked out next to this one. Check the result with git diff.
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
base = (ROOT / 'Axis_ACAP_Tutorials' / 'AGENTS.md').read_text()
intro_old = base.split('## How the apps are built')[0]
body = '## How the apps are built' + base.split('## How the apps are built')[1]
# The Foundations-only solution builder section is not for the tracks.
body = body.split('\n## The solution builder')[0].rstrip('\n') + '\n'
tracks = {
 'Axis_ACAP_Tutorial_CV': ("""# Instructions for AI assistants

This repository is the computer vision track of a beginner tutorial for ACAP, the app platform of Axis network cameras. Each folder in `lessons/` is one complete app in C, with a lesson text (`README.md`). The reader has done the Foundations lessons (<https://github.com/Mo3he/Axis_ACAP_Tutorials>) but is often new to C, Linux and AI: explain what you change, keep code simple, and keep the style of the existing lesson code.

Foundations lesson 6 (<https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/>) explains this file to readers.

## This track

- Frames come from VDO as NV12 (YUV). Models run through larod. Lessons 2 to 4 pick the first device in `PREFERRED_DEVICES` that the camera has, such as the ARTPEC-8 or -9 DLPU, with `cpu-tflite` as the fallback; lesson 5 picks a device and model pair from its own table. Keep the fallback: not every camera has an accelerator the lessons can use.
- In lessons 2 to 4, the `Dockerfile` downloads the model and checks its SHA-256: a new model needs a new download line and checksum there. Lesson 5's models are files in `app/model/`. Either way, the code must match the model's input size and output format.
- Lessons 3 to 5 use larod's preprocessing (`cpu-proc`, `a9-gpu-proc`, `axis-a8-gpu-proc`) to convert and scale frames. Lesson 2 converts pixels by hand on purpose, to show how; keep each lesson's approach.
- Unlike the Foundations apps, these apps run a `while (running)` frame loop instead of a `GMainLoop`, and quit through `signal()` handlers. Lessons 3 to 5 read each setting once with `ax_parameter_get()` at the start and register a settings callback that stores the new value; the loop runs `g_main_context_iteration(NULL, FALSE)` after each frame, which delivers those callbacks and axevent's work. Never call `ax_parameter_get()` in the frame loop: right after several settings are saved at once it can block for a minute, and the app sees no frames meanwhile. Don't block the frame loop for longer than a frame.
- Lesson 5's training kit (`lessons/05-train/train/`) runs on the reader's computer in a container, not on the camera.

"""),
 'Axis_ACAP_Tutorial_Overlays': ("""# Instructions for AI assistants

This repository is the overlays track of a beginner tutorial for ACAP, the app platform of Axis network cameras. Each folder in `lessons/` is one complete app in C, with a lesson text (`README.md`). The reader has done the Foundations lessons (<https://github.com/Mo3he/Axis_ACAP_Tutorials>) but is often new to C and graphics: explain what you change, keep code simple, and keep the style of the existing lesson code.

Foundations lesson 6 (<https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/>) explains this file to readers.

## This track

- Lessons 1 to 3 use **Axoverlay 2** (`axoverlay2.h`) and draw with cairo. Axoverlay 2 and the older axoverlay exist only on ARTPEC-7, -8 and -9 cameras. Lesson 4 uses **bbox** (`bbox.h`), which also works on CV25 and CV75 cameras.
- The `legacy/` folder in every lesson has the same app written for the older `axoverlay.h` API, for AXIS OS 11 and for comparison. Don't mix the APIs in one app. In a legacy render callback, axoverlay has already scaled the Cairo context to the stream: draw in the overlay's own size, not the callback's `width` and `height`.
- Overlays are created per video stream, and their size and position depend on the stream's resolution and rotation. Look up the exact functions in `.sdk/aarch64/include/axoverlay2.h` instead of assuming how they work.
- Lessons 1 to 3 run a `GMainLoop`; only lesson 2 registers a settings callback. Lesson 4 runs a `while (running)` frame loop like the computer vision track, quits through `signal()` handlers, and keeps `MinConfidence` up to date with a settings callback, delivered by `g_main_context_iteration()` in the loop. Never call `ax_parameter_get()` in the frame loop: right after several settings are saved at once it can block for a minute.
- Overlay buffers are large (a full 4K overlay is about 33 MB). Keep overlays as small as the content needs.

"""),
 'Axis_ACAP_Tutorial_IoT': ("""# Instructions for AI assistants

This repository is the IoT track of a beginner tutorial for ACAP, the app platform of Axis network cameras. Each folder in `lessons/` is one complete app in C, with a lesson text (`README.md`). The reader has done the Foundations lessons (<https://github.com/Mo3he/Axis_ACAP_Tutorials>) but is often new to C and MQTT: explain what you change, keep code simple, and keep the style of the existing lesson code.

Foundations lesson 6 (<https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/>) explains this file to readers.

## This track

- Lesson 1 uses the camera's own MQTT client; the app only sends events. Lessons 2 to 4 have their own MQTT client: Eclipse Paho (`MQTTClient.h`, synchronous API), built as a static library in the lesson's `Dockerfile` and linked in the `Makefile`. The SDK has Paho's headers but not the library.
- Lessons 3 to 5 build and parse JSON with Jansson (`jansson.h`). Lesson 2 builds its one small message with `g_strdup_printf()` and doesn't link Jansson. Keep each lesson's approach.
- Lesson 3 uses Home Assistant's MQTT discovery; lesson 4 subscribes to command topics. Paho calls its callbacks on its own thread: copy the message and handle it on the GLib main loop, as the lessons do.
- Lesson 5 is a small HTTP server with GIO, on 127.0.0.1 behind the camera's `reverseProxy` (see `manifest.json`), so the camera handles the login.
- MQTT broker addresses and logins are app settings, entered by the reader. Never write a broker password into code or a file.

"""),
 'Axis_ACAP_Tutorial_OpenCV': ("""# Instructions for AI assistants

This repository is the OpenCV track of a beginner tutorial for ACAP, the app platform of Axis network cameras. Each folder in `lessons/` is one complete app with a lesson text (`README.md`). The reader has done the Foundations lessons (<https://github.com/Mo3he/Axis_ACAP_Tutorials>) but is often new to C, C++ and image processing: explain what you change, keep code simple, and keep the style of the existing lesson code.

Foundations lesson 6 (<https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/>) explains this file to readers.

## This track

- The apps are **C++** (`main.cpp`), because OpenCV is a C++ library, built with `$CXX`. Keep them C-like, as the lessons are: GLib and the ACAP APIs as in C, OpenCV's `cv::` types and functions, no classes of your own, no exceptions. Use GLib types (`gchar`, `gboolean`, `guint`) only where a GLib or ACAP function asks for them, and `int`, `double` and `bool` elsewhere; never pass a C++ `bool*` where an API wants a `gboolean*`.
- OpenCV 4.11 is built in each lesson's `Dockerfile`, with only the `core` and `imgproc` modules, as a static library, and linked through `pkg-config --static opencv4`. Functions from other modules (`imgcodecs`, `highgui`, `videoio`, `dnn`, ...) aren't available: don't use them without adding the module to `BUILD_LIST` in every lesson's `Dockerfile`. OpenCV's headers are not in `.sdk/`; check functions in the OpenCV 4.11 documentation, <https://docs.opencv.org/4.11.0/>.
- Frames come from VDO as NV12. The lessons wrap the Y plane (`CV_8UC1`) and the UV plane (`CV_8UC2`, at `data + pitch * height`) in `cv::Mat` without copying, with the row pitch as the step, and use `cv::cvtColorTwoPlane()` for color. A `cv::Mat` made from a VDO buffer is only valid until the buffer is given back: copy it (`copyTo`) to keep it.
- Like the computer vision track, the apps run a `while (running)` frame loop instead of a `GMainLoop`, quit through `signal()` handlers, and keep their settings in `settings_now`, filled by `watch_setting()` at the start and by settings callbacks after that; read them with `get_setting()` and save with `save_setting()`. Never call `ax_parameter_get()` in the frame loop: right after several settings are saved at once it can block for a minute, and the app sees no frames meanwhile. They run `g_main_context_iteration(NULL, FALSE)` after each frame, for the settings callbacks and axevent. Don't block the loop for longer than a frame.
- So, in *How the apps are written* below, read `main.cpp` for `main.c`, and skip what is said there about a `GMainLoop`, `g_timeout_add_seconds()`, `g_unix_signal_add()`, settings callbacks and `g_idle_add()`: these apps don't use them.
- Lessons 2 to 4 have a settings page (`app/html/index.html`) that uses only the camera's own APIs: `image.cgi`, `param.cgi` and `systemlog.cgi`. The app has no web server. Positions are saved in percent of the picture. The app saves `FrameSize` itself, and changing `Camera` makes it exit so the camera restarts it.

"""),
    'Axis_ACAP_Tutorial_Industrial': ("""# Instructions for AI assistants

This repository is the Industrial track of a beginner tutorial for ACAP, the app platform of Axis network cameras. Each folder in `lessons/` is one complete app with a lesson text (`README.md`). The apps connect the camera to PLCs and plant systems over Modbus TCP and OPC UA. The reader has done the Foundations lessons (<https://github.com/Mo3he/Axis_ACAP_Tutorials>) but is often new to C++, networking and industrial protocols: explain what you change, keep code simple, and keep the style of the existing lesson code.

Foundations lesson 6 (<https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/>) explains this file to readers.

## This track

- The apps are **C++17** (`main.cpp`), built with `$CXX`. GLib and the ACAP APIs are used as in C; small classes, `std::lock_guard`, `std::array` and `std::vector` where they make the code shorter and safer. No exceptions. Use GLib types only where a GLib or ACAP function asks for them; never pass a C++ `bool*` where an API wants a `gboolean*`.
- Like the Foundations apps, they run a `GMainLoop`, with settings callbacks that schedule `apply_settings()` with `g_timeout_add()`. In *How the apps are written* below, read `main.cpp` for `main.c`.
- Network clients are served by a `GThreadedSocketService`, one thread per connection. Those threads may block, but must never touch settings or events: they read shared values through a class with a mutex, and hand changes to the main loop with `g_idle_add()`.
- Lesson 1's Modbus TCP code is written from the specification, without a library: the 7-byte MBAP header, then the PDU; big-endian 16-bit values; exceptions 1 (function), 2 (address), 3 (value). Keep the register map in the comment at the top of `main.cpp` and in the lesson README in step with the code.
- Apps can't use ports below 1024 (they don't run as root): Modbus uses 1502, OPC UA 4840, both from a `Port` setting.
- Lesson 3's OPC UA server uses open62541, built from source in the lesson's `Dockerfile` (a fixed version, checked against its SHA-256) and linked statically. The server runs on the main loop: `UA_Server_run_iterate()` from a GLib timer, no threads. Its variables have string node IDs in the app's namespace; a writable one validates in a callback value source and returns a status code such as `UA_STATUSCODE_BADOUTOFRANGE`. If you link more of open62541's `deps/`, add their notices to the `LICENSE` step in the Dockerfile.
- Lesson 4 adds OpenCV (built in the Dockerfile, as in the OpenCV track) and a video thread: it only measures frames and hands the numbers to the main loop with `g_idle_add()`; the server, settings and decisions stay on the main loop. Every value is published as a `UA_DataValue` with a status code and the frame's time; keep a status honest (`Uncertain` when the camera can't be sure, such as no color in night mode) rather than a guess marked `Good`.
- Lesson 5 serves a number as a standard `AnalogItemType`: `EURange` from the scale settings and `EngineeringUnits` with the UNECE code's unit id (its letters as bytes) in the OPC Foundation's units namespace, both written in place and read-only. A needle past the scale keeps its value with `UncertainEngineeringUnitsExceeded`; no needle keeps the last value with `UncertainLastUsableValue`.
- Lesson 6 subscribes to any events from its `Events` setting (`name|topic|key:type=value|statekey`, `;`-separated; a topic level without a namespace inherits its parent's) and serves them with lesson 1's Modbus code: discrete input N the state, input register N a count. Keep addresses stable: new registers go after the existing ones. The settings page reads the camera's events with `GetEventInstances`.
- Lesson 7 makes the same events OPC UA Alarms and Conditions, with open62541 built with `UA_ENABLE_SUBSCRIPTIONS_ALARMS_CONDITIONS` and `UA_NAMESPACE_ZERO=FULL` (the OPC Foundation's node set, downloaded in the Dockerfile): one `OffNormalAlarmType` condition per event under the Camera object, which is an event notifier. The `Events` setting has a fifth field, the severity (1 to 1000). Raising sets ActiveState true, and open62541 sends the event; ending sets it false and calls `UA_Server_triggerConditionEvent()`. `set_state()` writes the state with a source timestamp, which open62541 uses as the event's Time. Retain stays true until the alarm is inactive and acknowledged.
- `site/panel/panel.js` draws the control panel for the vision lessons; `tools/devtest/target/panel.js` in the standards repo is a copy for the test screen. Change both together.
- `tools/plant.sh` runs the plant side (a Modbus client, a simulated PLC and an OPC UA client) in a container built from `tools/plant/`. Test a change with it before you call it done.

"""),
 'Axis_ACAP_Tutorial_IO': ("""# Instructions for AI assistants

This repository is the Inputs and outputs track of a beginner tutorial for ACAP, the app platform of Axis network cameras. Each folder in `lessons/` is one complete app in C, with a lesson text (`README.md`). The reader has done the Foundations lessons (<https://github.com/Mo3he/Axis_ACAP_Tutorials>) but is often new to C and to wiring: explain what you change, keep code simple, and keep the style of the existing lesson code.

Foundations lesson 6 (<https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/>) explains this file to readers.

## This track

- Lesson 1 reads a digital input: it subscribes with axevent to the camera's own event `tns1:Device/tnsaxis:IO/tnsaxis:Port` ("Digital input port"). Its source `port` counts from 0 (the web page's Input 1 is port 0); its data `state` is `TRUE` while the input is active. The lessons subscribe to every port and pick theirs in the callback, so a new port setting needs no new subscription.
- Lessons 2 and 3 switch an output with VAPIX from inside the app: the camera's I/O port management API, `io/portmanagement.cgi` (`getPorts`, `setPorts`, `setStateSequence`), on `http://127.0.0.12`. The app gets its own VAPIX account over D-Bus (`com.axis.HTTPConf1.VAPIXServiceAccounts1.GetCredentials`, listed in the manifest under `resources.dbus.requiredMethods`) and sends the requests with libcurl. The API also counts ports from 0, as strings (`"1"` is port 2).
- An output's `state` in the API is the circuit, `open` or `closed`; active is the state that isn't its `normalState`. Read `normalState` with `getPorts`, as the lessons do; never assume `closed` means active.
- Settings number ports from 1, as the camera's web page does. Convert in one place (`port_id()`, `port - 1`).
- The apps never change a port's direction or normal state: that depends on the wiring, and the reader sets it in **System -> Accessories -> I/O ports**. An app that switches an output switches it off when it stops.
- JSON requests are built and parsed with Jansson (`json_pack()`, `json_loads()`), never with `printf`.

"""),
}
# Track-specific changes to the shared body: (old, new) pairs. Each old text
# must be in the Foundations body, so a change there can't drop one silently.
body_edits = {
 'Axis_ACAP_Tutorial_IO': [
  ("""| axevent | `axsdk/axevent/` | sending and receiving camera events |
| VDO | `vdo/vdo-stream.h`, `vdo/vdo-buffer.h`, `vdo/vdo-frame.h` | video frames |
| larod | `larod.h` | running models on the AI accelerator |
| Axoverlay 2 | `axoverlay2.h` | drawing overlays on the video (ARTPEC-7, -8, -9 only) |
| bbox | `bbox.h` | drawing boxes on the video |
| GLib, GIO | `glib-2.0/` | main loop, timers, strings, HTTP server |
| Jansson | `jansson.h` | JSON |
| Paho MQTT | `MQTTClient.h` | MQTT (the library itself is built in the lesson's `Dockerfile`) |
""", """| axevent | `axsdk/axevent/` | receiving the input port events, sending events |
| GLib, GIO | `glib-2.0/` | main loop, timers, strings, D-Bus (`gio/gdbusconnection.h`) |
| libcurl | `curl/curl.h`, `curl/easy.h` | VAPIX requests on `127.0.0.12` |
| Jansson | `jansson.h` | JSON |
"""),
  ("""<https://github.com/AxisCommunications/acap-native-sdk-examples>.
""", """<https://github.com/AxisCommunications/acap-native-sdk-examples> (`axevent`, `vapix`).
- VAPIX from an app: <https://developer.axis.com/acap/how-to-guides/VAPIX-access-for-ACAP-applications/>. The I/O port management API: <https://developer.axis.com/vapix/network-video/io-port-management/>.
"""),
  ("""through `g_unix_signal_add()`.
""", """through `g_unix_signal_add()`.
- axevent calls its subscription callbacks on the main loop. libcurl requests block, so every request has a short timeout (`CURLOPT_TIMEOUT_MS`); they go to the camera itself and answer quickly.
"""),
 ],
}
import sys
only = sys.argv[1:]
for repo,intro in tracks.items():
    if only and repo not in only:
        continue
    b = body
    for old, new in body_edits.get(repo, []):
        assert b.count(old) == 1, f'{repo}: body edit no longer matches: {old[:60]!r}'
        b = b.replace(old, new)
    s = intro + b
    (ROOT / repo / 'AGENTS.md').write_text(s)
print('ok')
