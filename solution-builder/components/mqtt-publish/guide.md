## What it does

Sends every reading and state to an MQTT broker:

| Topic | Payload |
| --- | --- |
| `<prefix>/status` | `online`, or `offline` when the app stops or disappears (retained) |
| `<prefix>/<source>/<name>` for a reading | the value as text, when it changes, e.g. `camera1/color/difference` → `12` |
| `<prefix>/<source>/<name>` for a state | JSON, retained, e.g. `camera1/color/match` → `{"active":true,"seen_color":"#7c6e5e"}` |

## How it works

The IoT lessons use Paho's *synchronous* client, which waits for the broker. An app that also draws on the video can't wait, so this component uses Paho's **asynchronous** client (`MQTTAsync`). Connecting, sending and reconnecting happen on Paho's own threads. The main loop only hands messages over, so a broker that is slow or gone never holds up the video or the panel.

Three things keep the broker up to date, whatever happens:

- **A last will.** The broker publishes `offline` for the app if the connection drops without a goodbye.
- **A buffer.** While the broker is away, up to 100 messages wait, and are sent after the reconnect.
- **States again on every connect.** The component remembers the latest state of everything and sends it, retained, each time it connects. So a broker that came up after the app, or restarted, still learns that the color matches.

## How it connects

`MqttPublish` is a sink, like the panel: it doesn't know who sends the messages. The topic is made from the message itself (`source` and `name`), so a new component's results get topics of their own without changes here.

What it sends is a setting, `Mqtt_Send`: `*` for all, or a list such as `color/match,health/temperature`. The app filters the messages before they reach `MqttPublish` (`app.add_sink(mqtt, "Mqtt_Send")` in `main.cpp`). When a state leaves the list, `MqttPublish::on_settings()` clears its retained message on the broker with an empty one.

Other parts can listen to the broker through this connection: `subscribe()` takes a topic below the prefix, such as `set/#`, and a function to call when a message arrives on it. MQTT commands uses it. The component asks the broker for those topics each time it connects, and `on_arrived()` calls the function on Paho's thread.

When the app stops, `finish()` sends `offline` and waits, with a deadline, until the broker has it. That's why the stop order matters: the analyzers stop first, their last state changes are delivered, and only then does MQTT say goodbye.

## Try it

You need an MQTT broker, for example Mosquitto on your computer. Point the app at it:

```sh
cam.sh set {{appName}} Mqtt_BrokerHost 192.168.0.10
mosquitto_sub -h 192.168.0.10 -t 'camera1/#' -v
```

You see `camera1/status online`, then the readings and states. Stop the broker for a minute: the app keeps running, the log says `MQTT: connection lost`, and when the broker is back the messages you missed arrive.
