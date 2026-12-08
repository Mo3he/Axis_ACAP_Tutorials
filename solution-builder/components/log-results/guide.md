## What it does

Writes the results to the app's log: every state change at once, such as `State: Color matches on`, and each reading at most every `Log_ReadingsEvery` seconds, when it changed. You read it with `cam.sh logs`, or in the camera's web interface.

## How it works

`LogResults` is the simplest sink there is: `on_message()` turns each message into one `syslog()` line, as in Foundations lesson 1. To keep the log readable, it remembers when it last wrote each reading, and skips the ones that haven't changed or came too soon. A settings change clears that memory, so you see each reading again as the new settings see it.

## How it connects

Like every sink, it gets every message and doesn't know which part sent it. That makes it the first sink to add while you build: whatever a new part reports, it shows up in the log.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

You see `Reading: ...` lines every 10 seconds, and a `State: ...` line whenever a state changes. `cam.sh set {{appName}} Log_ReadingsEvery 0` leaves only the states.
