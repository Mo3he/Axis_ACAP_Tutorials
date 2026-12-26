## What it does

Every on/off state the other parts report becomes a camera event, such as **Color matches**. A state with details has a second event, **Color matches: details**. The camera's own rules can act on it, with no more code: open **System -> Events -> Rules**, add a rule, and pick the event under the app's name. A rule can record video, switch an output, send an email or call a webhook *while* the state is on.

## How it works

`CameraEvents` is a sink. It declares a *stateful* event for each state the parts you chose can report, as in Foundations lesson 3: the topic `CameraApplicationPlatform / {{appName}} / <Name>`, with an `active` field that is the state.

A camera rule can only use an event with **one** data field, so a state with details (such as `seen_color`) becomes two events. `<Name>Rule`, shown as **Color matches**, has only `active`: use it in rules. `<Name>`, shown as **Color matches: details**, also has the details as data, for MQTT and other apps; the camera refuses a rule on it. `main.cpp` hands it the list, made from the parts you chose, so the events are in the rule editor from the start.

Declaring takes the camera a moment. A state that arrives before its event is ready waits, and is sent once `on_declared()` says it is. When the app stops, `finish()` turns every event that is still on off, so no rule keeps running for an app that's gone.

## How it connects

The events part doesn't know the color check, or any other part: it gets `StateChange` messages, like every sink. That's why it needs nothing new to work with a part added later. Readings (`Observation`) aren't events; it ignores them.

Which states become events is a setting, `Events_Send`: `*` for all, or a list such as `color/match`. `main.cpp` registers the part with it (`app.add_sink(events, "Events_Send")`), so the app only hands it those states; and `CameraEvents::on_settings()` declares just those events, and undeclares one you take off the list (after sending it "off"), so the camera's rule editor offers only what you send.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

The log lists the events it declared (`Event: ...`). In the camera's web interface, open **System -> Events -> Rules**, add a rule, and pick the condition under **Applications**: your app's events are there. Pick the one without **details**. Make the state change (for the color check, set another target color) and the rule runs.
