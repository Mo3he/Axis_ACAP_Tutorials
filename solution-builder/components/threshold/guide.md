## What it does

Watches one number, such as the camera's temperature or a gauge's value, and reports the on/off state "Above threshold" while it is above a level (`Threshold_Level`). Other parts take it from there: the panel shows it, MQTT publishes it, camera events turn it into an event the camera's rules can act on.

It's the exercise at the end of Foundations lesson 3, "Chain lessons": a `Threshold` setting, and a stateful event while a number is above it. This part adds the two things every real threshold needs, so the state doesn't flicker on and off: hysteresis and a hold time.

## How it works

`Threshold` is a **rule**: a sink that answers some messages with new ones. `on_message()` ignores everything except number readings, and picks the one named in `Threshold_Signal`: `health/temperature`, or the label people see, `Temperature`. Empty means the first number that arrives; the log says which, `Threshold: watching Temperature (health/temperature)`. It also remembers the newest number of every other reading, in `readings_`: some parts report a number only when it changes, and `choose()` must find it when you change `Threshold_Signal`.

`check()` decides, with two rules:

- **Hysteresis.** The state turns on above `Threshold_Level`, but turns off again only below `Threshold_Level` minus `Threshold_Hysteresis`. With a level of 70 and a hysteresis of 2, a temperature wobbling between 69.5 and 70.5 turns the state on once and leaves it on, rather than switching it every few seconds. It goes off when the temperature drops below 68.
- **Hold time.** A change must last `Threshold_HoldSeconds` before it counts. One odd reading (a spike, a misread gauge) doesn't send an alarm. The time counts from the first reading that says "change"; any reading that says otherwise starts the wait again. Readings can be seconds apart, so `on_tick()` checks once a second too, and the change counts on time, not only when the next reading arrives.

When the state changes, `report()` posts a `StateChange` with the value that decided it in its data (`value`), so a camera event or an MQTT message says how hot it got.

The level and the hysteresis are text settings, read with `g_ascii_strtod()`, because the app's settings helper only reads whole numbers and a level such as `1.5` (for the CPU load) is useful.

## How it connects

A rule sits between the parts that measure and the parts that act. In `main.cpp` it's made after the sinks and before the sources, and registered with `app.add_sink()`, like a sink: it gets every message on the main thread. It answers with `app.post()`, through the same queue the analyzers use, so its state changes reach every sink in order, after the reading that caused them.

When the app stops, `App::shutdown()` delivers what is still waiting until nothing is left, so a state the rule posts in answer to the last readings still reaches MQTT before it says goodbye.

The state starts off: the constructor reports it as the first state (`initial`), so camera events and MQTT know it from the start.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh set {{appName}} Threshold_Signal health/memory
cam.sh set {{appName}} Threshold_Level 1
cam.sh logs {{appName}}
```

This watches the camera health part's memory reading (with another part, pick one of its readings). The camera uses more than 1% of its memory, so after `Threshold_HoldSeconds` the log says `Threshold: health/memory is above (43)`. Set the level back to 70 and, 5 seconds later, it says `below`.
