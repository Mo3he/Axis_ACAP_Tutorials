## What it does

Every app you build here has the same skeleton. It does three jobs, and only these:

1. **Settings.** It reads the app's settings (parameters) once at the start, and again whenever one changes. The components get a *snapshot*: a copy that never changes under them. A change makes a new snapshot.
2. **Messages.** Components report results as messages. The skeleton carries them to the components that use them, on the main loop.
3. **Starting and stopping.** It runs the GLib main loop you know from Foundations, and when the camera stops the app it takes everything down in a fixed, safe order.

## How it works

Open `main.cpp`. It's short on purpose: it makes an `App`, then the components, and runs the app. When `main()` ends, for any reason, C++ destroys the objects in **reverse order**: the last one made goes first. That's how the app always stops in the right order, without code for it in every place that can fail.

The skeleton is in four files:

| File | What's in it |
| --- | --- |
| `app.h`, `app.cpp` | `App`: the main loop, the settings snapshot, the message queue, the stop order. Also the `Source` and `Sink` interfaces that components implement. |
| `message.h` | The messages: an `Observation` is a reading that may change all the time (only the newest one matters); a `StateChange` is an on/off condition, and every change is delivered, in order. |
| `handles.h` | `Handle<T, Free>`: holds a pointer from a C library and frees it with the right function when it goes away. |

Three rules hold the app together. You'll see each of them again in the next steps:

- **Only the main thread touches the camera's APIs** (axparameter, axevent, Axoverlay) and the sinks. That's the rule from Foundations 2, where a settings callback only schedules work on the main loop.
- **Other threads hand results over** with `app.post()`. The message waits in a queue, and the main loop delivers it. (`App::push()` and `App::drain()` show how: a lock, a queue, and a file descriptor that wakes the main loop.)
- **Stopping goes in one order:** no more settings changes, stop the threads that produce results, deliver their last results, let the sinks say goodbye (for example "offline" to an MQTT broker), then free everything.

C++ you'll meet here, if you only know C from the Foundations lessons:

- A **class** keeps a component's data and functions together. Its **constructor** (the function with the class's name) sets it up; its **destructor** (`~Name`) cleans up. A constructor that fails *throws* an exception, which `main()` catches and logs.
- A **reference** (`App& app`) is like a pointer that can't be NULL and doesn't need `*` or `->`.
- `std::string`, `std::vector` and `std::map` are text, a growing array and a lookup table that free their own memory.
- `Handle` and `std::unique_ptr` free a C library's object for you, at the right moment.

## Try it

Build and install it as in Foundations lesson 1, then read the log:

```sh
./build.sh
cam.sh install build/*.eap
cam.sh start {{appName}}
cam.sh logs {{appName}}
```

You should see `Running`. Stop it with `cam.sh stop {{appName}}`, and the log ends with `Stopped`. It doesn't do anything else yet: that's the next step.
