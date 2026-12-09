## What it does

Every app you build here has the same skeleton. It does three jobs, and only these:

1. **Settings.** It reads the app's settings (parameters) once at the start, and again whenever one changes. The components get a *snapshot*: a copy that never changes under them. A change makes a new snapshot.
2. **Messages.** Components report results as messages. The skeleton carries them to the components that use them, on the main loop.
3. **Starting and stopping.** It runs the GLib main loop you know from Foundations, and when the camera stops the app it takes everything down in a fixed, safe order.

## How it works

The skeleton is in four files:

| File | What's in it |
| --- | --- |
| `main.cpp` | Makes an `App`, then the components, and runs the app. Short on purpose. |
| `app.h`, `app.cpp` | `App`: the main loop, the settings snapshot, the message queue, the stop order. Also the `Source` and `Sink` interfaces that components implement. |
| `message.h` | The messages: an `Observation` is a reading that may change all the time (only the newest one matters); a `StateChange` is an on/off condition, and every change is delivered, in order; `Detections` are the objects a detector found in one frame, with their boxes (newest only, like readings). |
| `handles.h` | `Handle<T, Free>`: holds a pointer from a C library and frees it with the right function when it goes away. |

`app.cpp` is the longest file you'll meet in this guide, about 300 lines. Don't read it top to bottom: read it in this order, one numbered section at a time. Each answers one question.

1. **`main.cpp`, all of it.** *What does the app consist of?* An `App`, and nothing else yet. When `main()` ends, for any reason, C++ destroys the objects in **reverse order**: the last one made goes first. The steps that follow add components after the `App`, so they are always taken down before it.
2. **`app.h`, the classes `Settings`, `Source`, `Sink` and `App`.** *What can a component do with the app?* Read only the `public:` parts. A source or sink gets the settings in `on_settings()`; a sink gets results in `on_message()`; anything may call `app.post()`.
3. **`app.cpp`, section 2, "Start and stop": `App::App()` and `App::run()`.** *What happens at start?* The same things as in Foundations lessons 1 and 2 (`main()` has already called `openlog()`): `ax_parameter_new()`, a callback for every setting, `g_unix_signal_add()` for SIGTERM, and, in `run()`, `g_main_loop_run()`. One thing is new: a file descriptor, `wake_fd_`, that other threads use to wake the main loop (section 4).
4. **Section 2, `App::shutdown()`.** *What happens at stop?* Read the comment above it: four steps, always in the same order. You'll see why the order matters in the MQTT step, if you add MQTT.
5. **Section 3, "Settings changes": `on_param_changed()` and `on_apply_settings()`.** *How does a new setting reach the components?* This is the pattern from Foundations lesson 2: the callback runs on axparameter's thread, so it only notes the change and schedules `on_apply_settings()` on the main loop, 300 ms later. That reads each changed setting with `ax_parameter_get()`, makes a new snapshot with the new values and hands it to every source and sink. Why read again? Callbacks can arrive late and out of order, so the value the last one brought isn't always the current one. One exception: a call that only echoes a value the app saved itself (`set_param()`) in the last 5 seconds keeps that value, because right after the app's own change some cameras still return the old value for a moment.
6. **Section 4, "Messages from other threads": `App::push()`, `App::on_wake()` and `App::drain()`.** *How does a result get from another thread to the sinks?* `push()` puts it in a queue under a lock and writes to `wake_fd_`; the main loop wakes in `on_wake()`, and `drain()` hands every message to every sink. Readings and detections are kept per name, newest only; state changes are kept in order. A rule is a sink that answers some messages with new ones, through the same queue; that is why `shutdown()` drains until nothing is left. Each sink can have a route, a setting that lists the results it gets (`Route`, `App::add_sink(sink, "Mqtt_Send")`); `App::deliver()` checks it, and when a route opens up for a state, `App::settings_changed()` gives that sink the state's current value.
7. **Section 1, "The settings snapshot".** *How do components read a setting?* `settings.text("Name")` and `settings.number("Name", fallback, min, max)`, which never fail: a missing or bad value gives the fallback.

Check yourself before the next step:

- Which thread runs `on_message()`? (The main thread, always.)
- A component on another thread calls `app.post()` while the app is stopping. What happens to the message? (Step 3 of `shutdown()` still delivers it, if it came before the stop; after that, `push()` drops it.)
- Why does `main()` need no cleanup code? (The objects clean up after themselves when `main()` ends, in reverse order.)

C++ you'll meet here, if you only know C from the Foundations lessons:

- A **class** keeps a component's data and functions together. Its **constructor** (the function with the class's name) sets it up; its **destructor** (`~Name`) cleans up. A constructor that fails *throws* an exception, which `main()` catches and logs.
- A **reference** (`App& app`) is like a pointer that can't be NULL and doesn't need `*` or `->`.
- `std::string`, `std::vector` and `std::map` are text, a growing array and a lookup table that free their own memory.
- `Handle` and `std::unique_ptr` free a C library's object for you, at the right moment.
- `std::shared_ptr<const Settings>` is a pointer to a snapshot that stays valid for as long as anyone still holds it, even after a newer snapshot replaces it.

## Try it

Build and install it as in Foundations lesson 1, then read the log:

```sh
./build.sh
cam.sh install build/*.eap
cam.sh start {{appName}}
cam.sh logs {{appName}}
```

You should see `Running`. Stop it with `cam.sh stop {{appName}}`, and the log ends with `Stopped`. It doesn't do anything else yet: that's the next step.
