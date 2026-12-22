## What it does

Turns up to four of the camera's own events into states the other parts can use. A camera knows many things a plant wants in its alarm list: an input that closed, someone covering the lens, a disk that failed. With this part, any of them can go to a PLC over Modbus, to MQTT, to the log or to an output, like a result from any other part.

It's the app from the Industrial track, lesson 6, turned into a component. There you chose events on a settings page and served them over Modbus. Here the four slots are settings, and any part can use them.

Each slot is a setting, `Watch_Event1` to `Watch_Event4`, in the format lesson 6 uses: four fields separated by `|`.

```text
name | the event's topic | a source filter | the name of its state
```

For example `Virtual input 1|tns1:Device/tnsaxis:IO/VirtualInput|port:int=1|active`. The source filter is `key:type=value`, or `key:type=` for any value, or empty. The last field is the name of the event's state; empty means the event has none, such as tampering, which only happens. An empty slot is not used.

Slot N reports the state `eventN`, with the event's name and how often it happened as data. At runtime its label is the name you gave it, or "Camera event N" when it has none.

## How it works

`EventWatch` is a **source**: it makes results on the main loop, with no thread of its own. `axevent` calls it on the main loop when an event arrives, as in the input component.

`on_settings()` looks at the four slots. A slot whose text changed goes to `choose()`, which stops listening to the old event with `clear()`, reads the new text with `parse()` and subscribes with `subscribe()`. Each slot has its own event handler, and `clear()` frees it, which ends the subscription. The function made for that, `ax_event_handler_unsubscribe()`, blocks the main loop. Nothing restarts, so you can change a slot while the app runs. A slot that doesn't parse is logged and skipped (`Watch: skipping 'no topic here': not name|topic|source|state`), and an empty one stops watching. A slot that was on when it changed is turned off first, so nobody downstream is left with a state that is stuck on.

`arrived()` does the rest, for the two kinds of event, as the lesson does:

- **An event with a state**, such as an input. The state is on while the camera says so. The camera reports the state of an event when you subscribe, and that first report is not a change: it is sent as the state's first report (`initial`) and not counted. After that, each time the state turns on, the count goes up. When the source filter has no value (`port:int=`), the slot watches every source, such as all 64 virtual inputs, and the state is on while any one of them is. When another source turns on while the state is already on, the count goes up, and the state is sent again, still on, with the new count.
- **An event without a state**, such as tampering. It is a pulse: `report()` sends the state on and then off at once, and the count goes up. Parts that only look at changes, such as a log or a camera rule, see both. A pulse slot is reported off at the start.

## How it connects

The four states are in the list `main.cpp` gives to the parts that need one, so a Modbus server serves them (`watch/event1` is a discrete input, and its count an input register), and the log, MQTT and an output can use them too. The slots' names are fixed, so a route or a choice you made keeps working when you change what a slot watches.

To find the topic of an event, use the camera's event list; lesson 6 shows a settings page that lists it and builds the text for you.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

The first slot watches virtual input 1, and the log says so. With the log part in the app, it also writes the state the camera reported at the start (this is from an AXIS D6310):

```text
Watch: event1 = Virtual input 1 (state and count, port 1)
State: Virtual input 1 off (count 0, name Virtual input 1) [at start]
```

Switch the virtual input on and off with the camera's API, a few times:

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" "http://$CAM/axis-cgi/virtualinput/activate.cgi?schemaversion=1&port=1"
curl --anyauth -u "$CAM_USER:$CAM_PASS" "http://$CAM/axis-cgi/virtualinput/deactivate.cgi?schemaversion=1&port=1"
```

Each turn on counts once:

```text
Watch: Virtual input 1 (port 1) is on: count 1
State: Virtual input 1 on (count 1, name Virtual input 1)
Watch: Virtual input 1 (port 1) is off: count 1
State: Virtual input 1 off (count 1, name Virtual input 1)
Watch: Virtual input 1 (port 1) is on: count 2
```

Now watch virtual input 2 as an event without a state, by leaving the state name empty. Set `Watch_Event2` to `Tamper test|tns1:Device/tnsaxis:IO/VirtualInput|port:int=2|` (with the `|` at the end), and switch input 2 on and off. Every message of the event counts as something that happened, and the state pulses on and off at once:

```text
Watch: event2 = Tamper test (count only, port 2)
State: Tamper test off (count 0, name Tamper test) [at start]
Watch: Tamper test (port 2) happened: count 1
State: Tamper test on (count 1, name Tamper test)
State: Tamper test off (count 1, name Tamper test)
Watch: Tamper test (port 2) happened: count 2
```

The first count is the camera's report of the input's state when the slot subscribed; a real event without a state, such as tampering, sends nothing until it happens. Set the slot to an empty text, and it stops watching, with no restart.
