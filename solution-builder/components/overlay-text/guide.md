## What it does

Draws a small panel on the video: a title, and one row for every reading and state the other components report. The rows appear in the order the results first arrive.

It's the panel from the Overlays track, lesson 2. There it showed four readings it made itself; here it shows whatever the app reports.

## How it works

`OverlayText` is a **sink**: it receives messages. `on_message()` only updates its table of rows and marks the panel as changed. A timer redraws the panel at most once a second, when something changed. Drawing is lesson 2's code: Cairo draws in ordinary memory, and the result is copied into the overlay buffer.

Axoverlay 2 needs one overlay per video stream, so the component watches VDO's stream events, as in the Overlays lessons: an overlay is made when a stream starts and removed when it stops.

The lessons call `axo_start()` at the start of `main()` and `axo_stop()` at the end. Here that's the job of `overlay_service.h`: an app can have more than one part that draws, such as this panel and a clock, and `axo_stop()` removes *every* overlay of the program. So each part holds an `OverlayService`; the first one starts Axoverlay, and the last one to go stops it.

## How it connects

Sinks run on the main thread, so `OverlayText` may use Axoverlay and axparameter freely. It doesn't know which component sent a message: it shows any `Observation` and `StateChange`. That's why the same panel works with the color check, the camera health readings, or anything you add later.

In `main.cpp`, the panel is made **before** the analyzers, and registered with `app.add_sink()`. So when the app stops, the analyzers stop first, their last results still reach the panel, and only then is the panel removed.

The manifest gets `"overlay": { "enabled": true, "required": true }`, and the app now needs AXIS OS 12.10.68 or later, as Axoverlay 2 does.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
```

Open the camera's live view: the panel is in the bottom left corner. Move it, and change its look, while the app runs:

```sh
cam.sh set {{appName}} Overlay_Position topRight
cam.sh set {{appName}} Overlay_Title "Line 3"
```
