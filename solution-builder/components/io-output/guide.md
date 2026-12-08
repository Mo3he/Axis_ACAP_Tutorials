## What it does

Switches one of the camera's outputs, such as a relay for a lamp or a buzzer, with one of the on/off states the other parts report: the color matches, the input is active, the threshold is passed. `Output_Port` picks the output, numbered from 1 as on the camera's **System -> Accessories -> I/O ports** page; `Output_Follows` picks the state; `Output_Mode` says how the output follows it:

| `Output_Mode` | The output |
| --- | --- |
| `follow` | Is active while the state is on |
| `invert` | Is active while the state is off |
| `pulse` | Is active for `Output_PulseMs` each time the state turns on, then the camera switches it back |

It's the app from the Inputs and outputs track, lessons 2 and 3, turned into a component.

## How it works

`DigitalOutput` is a **sink**. The app can't switch a port directly: it asks the camera with VAPIX, the I/O port management API, as lesson 2 does.

- **The account.** In the constructor, `vapix_credentials()` asks the camera for a VAPIX service account over D-Bus. The manifest lists that one D-Bus method (`resources.dbus`). The account's name may only have letters, digits and dashes, so the app's name with `-` for `_` is used; with an underscore the camera answers `InvalidParameterValue`. The password is new at every start and stays in memory only.
- **The requests.** `port_api()` sends one JSON request with libcurl to `127.0.0.12`, an address only apps on the camera can reach, and returns the answer's `data`, or nothing after logging why. The requests are built and read with Jansson.
- **Which state is active.** `find_port()` asks `getPorts` whether the port is an output, and for its normal state: active is the other circuit state. `set_output()` sends `setPorts`; `pulse()` sends `setStateSequence`, which the camera runs by itself.

`on_settings()` picks the state to follow: the first one in the list `main.cpp` hands over, or the one named in `Output_Follows`, by `source/name` or by label. The log says which: `Output: port 2 follows Color matches (color/match), mode follow`. `on_message()` keeps the last value of every state and calls `apply()` when the followed one changes. A pulse starts only when the state *turns* on: the first report after the start (`initial`) is the state the app found, not a change.

The requests run on the main thread and wait for the answer. That's a choice: the camera answers a request to itself in milliseconds, and each request has a 2-second timeout, so a stuck request can hold up the other sinks for 2 seconds at most, and never loses a message (they wait in the app's queue). A worker thread would keep the main loop free even then, but it would need its own queue and its own stop order, for little gain here.

## How it connects

Like camera events, it gets the list of states from `main.cpp`, made from the parts you chose: that's how it knows the first state, and how the settings page can say what `Output_Follows` may be. It doesn't know the parts themselves; any part that reports a state can switch the output, including ones you write.

When the app stops, `finish()` switches the output off before the deadline, as the lessons do: a relay that stays on after its app has gone is a surprise nobody wants. A port that changes is switched off first too.

## Try it

Set up the output on the camera's **System -> Accessories -> I/O ports** page first, and connect a small lamp, or watch the port's state on that page.

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

The log says `Output: got a VAPIX account from the camera` and which state the output follows. Make the state change, and the output follows: `Output 2: active (... on)`. Then try a pulse:

```sh
cam.sh set {{appName}} Output_Mode pulse
```

Now each time the state turns on, the output is active for a second (`Output_PulseMs`), then the camera switches it off by itself.
