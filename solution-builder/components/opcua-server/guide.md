## What it does

Offers the camera's results as an OPC UA server, so a SCADA system, a historian or any OPC UA client can browse them, read them and subscribe to changes. Every reading and state becomes a variable, in a folder for the part that reports it:

```text
Objects
└── Camera
    ├── gauge                 one folder for each part that reports results
    │   ├── value             Double: a number reading
    │   └── above             Boolean: an on/off state
    └── Settings              settings a client may change
        └── Gauge_AlarmAbove  Int32
```

The browse name is the result's name, the display name is its label, and the description says what it is and its unit. A number is a Double, a text is a String, and a state is a Boolean that is true while it is on. Until a result has its first value, the variable has the status Bad_WaitingForInitialData, so a client sees "no value yet" and not a made-up 0.

A client can also change settings. `Opcua_Writable` lists settings of the app that hold a whole number, such as the gauge's alarm limit. Each one appears under `Camera/Settings` as an Int32 that a client can read and write. A write is saved as the app's setting, exactly as if you had changed it on the settings page.

It is the Industrial track, lessons 3 and 5.

## How it works

OPC UA is a large standard, so the app uses the open source library open62541 and builds it from source in the `Dockerfile`. The same build has the alarm types too, which the OPC UA alarms part needs, so the library is built once with both.

The server runs on the main loop, with no thread of its own. `on_iterate()` calls `UA_Server_run_iterate()` every 50 ms, which accepts connections and answers requests without waiting. That is why the rule "only the main thread touches the sinks" costs nothing here: a message from a worker thread reaches `on_message()` on the main loop, and `write()` puts its value in the node with `UA_Server_writeDataValue()`, with the time the value was made.

The address space is made once, when the app starts, from the list of results that `main.cpp` hands to the constructor. The nodes never move: a variable is always at `Camera/<source>/<name>`, even when its result arrives late or a route changes.

A writable setting is a variable whose value is not stored in the node. Two callbacks, `read_setting()` and `write_setting()`, read the app's current setting and hand a write to `App::set_param()`, which saves it on the main loop. A write of the wrong type, such as a text, is refused with Bad_TypeMismatch. A write of the value the setting already has is not saved again, and if a write has not shown in the settings after 5 seconds, a read gives the setting's own value again.

The port is part of the server's configuration, so a new `Opcua_Port` makes the app stop and start again, which the camera does by itself. If another program already uses the port, the log says so and the app keeps running, so you can set another port.

## How it connects

`OpcuaServer` is a sink, like MQTT. It doesn't know who sends the messages: it makes a variable for everything `main.cpp` lists, which is everything the parts you chose report. What it offers is a setting, `Opcua_Send`: `*` for all, or a list such as `gauge/value`. A result taken off the list goes back to Bad_WaitingForInitialData, so a client doesn't take its last value as current. A state that comes back into the list shows its current value at once; a reading, with its next value.

The OPC UA alarms part builds on it. It uses `server()` and `camera()`, the server and the Camera object, to add its alarms to the same address space.

## Try it

Any OPC UA client works, for example UaExpert, or Python's asyncua.

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

The log lists the variables, then the server, then the writable settings:

```text
OPC UA: Camera/gauge/value = Gauge (Double)
OPC UA: Camera/gauge/above = Gauge above limit (Boolean)
OPC UA server at opc.tcp://<camera>:4840, namespace https://axis.mohome.net/Axis_ACAP_Tutorial_Industrial
OPC UA: Camera/Settings/Gauge_AlarmAbove is writable (now 80)
```

Connect a client to `opc.tcp://<camera>:4840`, browse to Objects, Camera, and read the variables. Write a new number to Gauge_AlarmAbove and the log says `OPC UA: Gauge_AlarmAbove set to 55 by a client`; `cam.sh params {{appName}}` shows the new setting.
