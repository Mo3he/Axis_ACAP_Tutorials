## What it does

Draws a panel in a corner of the video: a line graph of one reading over the last minute, and a gauge with its value now. For a temperature, a small thermometer as well.

It's the panel from the Overlays track, lesson 3. There it drew the CPU load and the chip temperature, which it read itself; here it draws any number another part reports, such as the camera's temperature, a gauge's needle or a count.

## How it works

`OverlayGraphics` has the same skeleton as lesson 3, turned into a class: one overlay per video stream, made when VDO reports the stream (`add_overlay()`), a timer that draws a new picture every second (`on_tick()`), and Cairo drawing in ordinary memory that `update()` copies into the overlay's buffer. The drawing functions are lesson 3's: `draw_graph()` strokes a line through 60 points and fills the area under it, `draw_gauge()` draws two arcs and the value, and `draw_thermometer()` builds an icon from a rounded box and two circles.

What's new is where the numbers come from:

- **Readings arrive as messages.** `on_message()` keeps the newest value of every number reading, by `source/name`. Text readings and states are ignored: they make no graph.
- **One of them is drawn.** `Graphics_Signal` says which: `health/cpu_load`, or the label people see, `CPU load`. Empty means the first number that arrives. `start_graph()` fills the whole minute with the value at that moment, as lesson 3 does, so the graph starts flat rather than at zero.
- **Once a second, a new point.** The lesson read the CPU load once a second. Here `sample()` takes the newest value it received, whenever that came: a reading that changes every 5 seconds makes steps, one that changes with every video frame makes a smooth line.
- **The scale.** Lesson 3 knew its numbers: CPU load from 0, temperature from 20 to 80 °C. A reading from another part could be anything, so `Graphics_Min` and `Graphics_Max` set the scale for both the graph and the gauge. With `Graphics_Max` not above `Graphics_Min` (both 0, at first), the top grows with the highest value in the graph, as the lesson's CPU graph did.

Like the clock, it holds an `OverlayService` (in `overlay_service.h`) rather than calling `axo_start()` and `axo_stop()` itself, so it can share the video with the text panel or the clock, each in its own corner.

## How it connects

It is a **sink** that needs a part that measures a number: the camera's health, a gauge reader, a counter. It never asks for them by name: any `Observation` with a number in it can be drawn, so a part you write yourself works too, as long as it reports numbers.

The manifest gets `"overlay": { "enabled": true, "required": true }`, and the app needs AXIS OS 12.10.68 or later and an ARTPEC chip, as Axoverlay 2 does.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

The log says which reading it draws, such as `Graphics: showing Temperature (health/temperature)`. Open the live view: the panel is in the bottom right corner. Pick another reading and a fixed scale while the app runs:

```sh
cam.sh set {{appName}} Graphics_Signal "Memory"
cam.sh set {{appName}} Graphics_Max 100
```
