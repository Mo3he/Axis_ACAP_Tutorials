## What it does

Makes the camera show up in Home Assistant as a device, by itself: a sensor for every reading (such as the gauge's value) and a binary sensor for every on/off state (such as "Color matches"). It needs the MQTT part, and Home Assistant's MQTT integration on the same broker.

## How it works

Home Assistant listens on `homeassistant/...` topics for *discovery* messages, as in the IoT track, lesson 3. `HomeAssistant::discovery()` builds one, for the whole device: its name, its availability (the MQTT part's `<prefix>/status`), and one component per reading and state, each with the topic the MQTT part publishes it on. States carry a `value_template` that turns `{"active":true}` into `ON`.

It publishes the message retained, from a small MQTT client of its own, each time that client connects, so Home Assistant has it again after a broker restart. It uses the MQTT part's settings: there's nothing more to set.

## How it connects

It sends no results: the MQTT part does that. It only tells Home Assistant where to find them. `main.cpp` gives it the list of readings and states of the parts you chose, so the device in Home Assistant has exactly those. It follows the MQTT part's route, `Mqtt_Send`: what MQTT doesn't send isn't offered, and a change to the route publishes the discovery again.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh set {{appName}} Mqtt_BrokerHost 192.168.0.10
```

The log says `Home Assistant: published discovery to homeassistant/device/axis_camera1/config`. In Home Assistant, open **Settings -> Devices & services -> MQTT**: the camera is there, with its sensors.
