## What it does

Lets other systems, such as Home Assistant or a script, send the app commands over MQTT, on topics under the MQTT part's prefix:

| Topic | Payload | What happens |
| --- | --- | --- |
| `<prefix>/set/<Setting>` | the new value | changes that setting of the app, and saves it, e.g. `camera1/set/Overlay_Title` → `Gate 2` |
| `<prefix>/set/alarm` | `ON` or `OFF` | turns the state "Alarm" on or off |

The alarm is an ordinary on/off state, like "Color matches": the MQTT part publishes it on `<prefix>/commands/alarm`, the panel shows it, and the camera events part turns it into a camera event that the camera's own rules can act on: record, switch an output, send an email.

It's the IoT track, lesson 4, where Home Assistant's switch turned a camera event on and off and its number box changed a setting.

## How it works

Lesson 4 subscribed to `<prefix>/set/#` with its own Paho client. Here the MQTT part already has a connection, so `MqttCommands` borrows it: `MqttPublish::subscribe()` takes the topic below the prefix, `set/#`, and a function to call. The MQTT part subscribes each time it connects, so the commands keep working after the broker restarts, and when the prefix changes they move with it.

Paho calls that function on its own thread, as it calls every callback. The lesson knew the rule from Foundations lesson 2: a callback on another thread must not touch the app's state, so it copied the command and handed it to the main loop with `g_idle_add()`. Here `command()` can do its work on Paho's thread directly, because everything it calls is made for that:

- `app.settings()` gives the current settings snapshot, which never changes under it.
- `app.set_param()` doesn't save the setting itself: it queues the change for the main loop, which saves it with `ax_parameter_set()` and hands the new snapshot to every part, just as if you had changed it in the camera's web interface.
- `app.post()` queues the alarm's new state, in order, for the sinks.

Only settings the app has are changed, and by default not the MQTT settings themselves (a wrong broker address sent over MQTT would cut the line the commands come on) nor passwords. `Commands_Allowed` narrows it down to a list. Anyone who can publish to the broker can send these commands: on a broker others can reach, give the app a login there, in the MQTT part's settings, and the broker access rules.

## How it connects

It builds on the MQTT part, and needs it: `main.cpp` makes it right after the MQTT part, and hands it that part by reference, `(app, mqtt, "commands")`. In the reverse order at the end, it goes first: its `Registration` stops the commands before the MQTT connection closes. If a command is running on Paho's thread at that moment, the `Registration` waits for it to finish.

It reports one state, "Alarm", so the parts that use states, such as camera events or Home Assistant, list it too.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh set {{appName}} Mqtt_BrokerHost 192.168.0.10
mosquitto_pub -h 192.168.0.10 -t camera1/set/alarm -m ON
mosquitto_pub -h 192.168.0.10 -t camera1/set/Sys_IntervalSeconds -m 2
```

The log shows `MQTT: listening on camera1/set/#`, then `Command: alarm 'ON'` and `Alarm is now ON`, and `mosquitto_sub -t 'camera1/#' -v` shows `camera1/commands/alarm {"active":true}`. The last line changes a setting, here the camera health part's interval (if your app has that part; any other setting works the same way): the log shows `Readings every 2 s`, and `cam.sh params {{appName}}` shows the new value.
