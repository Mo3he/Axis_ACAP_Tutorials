## What it does

Reports whether one of the camera's digital inputs is active: a door contact, a push button, a motion detector's relay. `Input_Port` picks the input, numbered from 1 as on the camera's **System -> Accessories -> I/O ports** page, where you also set the input's normal state (open or closed circuit). The state is called "Input active", with the port number as data.

It's the app from the Inputs and outputs track, lesson 1, turned into a component.

## How it works

`DigitalInput` is a **source**: it needs no video, and no thread. The camera already watches its inputs and sends the **Digital input port** event when one changes. The constructor subscribes to it with `ax_event_handler_subscribe()`, exactly as the lesson does: the topic `tns1:Device/tnsaxis:IO/tnsaxis:Port`, any `port`, any `state`. axevent then calls `on_event()` on the main loop.

Two details come straight from the lesson:

- **Counting.** The event counts ports from 0, people from 1: `on_event()` adds one, and everything else uses the web page's numbers.
- **Every port.** The subscription takes every input, and `changed()` keeps the last state of each. A new `Input_Port` needs no new subscription, and `report()` can tell the new input's state at once.

What's different from the lesson is how it reports: instead of a log line only, `report()` posts a `StateChange`. The first one after the start is marked `initial`: it's the state the input was already in, not a change. The event is stateful, so the camera sends the current state of every input right after the subscription; if the watched input's state hasn't come three seconds later, `on_check()` says so in the log.

## How it connects

A source registers with `app.add_source()`, which gives it the settings at the start and after every change. Its state is an ordinary message, so every sink takes it without knowing about inputs: the log writes `State: Input active on`, MQTT publishes `<prefix>/input/active`, camera events declare an event for it, and the digital output can switch a relay with it.

## Try it

Set up the input on the camera's **System -> Accessories -> I/O ports** page first, and connect a switch or a wire to its two pins.

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

The log says `Input: watching input 1`, then `Input 1: inactive` (or `active`). Press the button or plug in the wire: `Input 1: active`, at once. If your input is another port, `cam.sh set {{appName}} Input_Port 2`.
