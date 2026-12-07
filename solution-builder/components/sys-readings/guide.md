## What it does

Every few seconds (`Sys_IntervalSeconds`), reads the chip temperature, how busy the processor is, and how much memory is in use, from Linux's own files: `/sys/class/thermal/thermal_zone0/temp`, `/proc/loadavg` and `/proc/meminfo`.

These are the readings of the Overlays track, lesson 2, and the IoT track, lesson 1.

## How it works

`SysReadings` is a **source**: it produces results, but doesn't need video. So it doesn't need a thread either: a GLib timer on the main loop calls `read()`, exactly like the timers in Foundations lesson 2. Each reading becomes an `Observation` with a unit, posted with `app.post()`.

## How it connects

A source registers with `app.add_source()`, which gives it the settings at the start and after every change. That's how a new `Sys_IntervalSeconds` restarts the timer at once.

Because the readings are ordinary messages, every sink shows them without knowing about this component: the panel gets new rows, and MQTT gets new topics such as `camera1/health/temperature`.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh set {{appName}} Sys_IntervalSeconds 2
```

The log says `Readings every 2 s`, without a restart.

Some cameras have no temperature sensor: then there's simply no temperature reading.
