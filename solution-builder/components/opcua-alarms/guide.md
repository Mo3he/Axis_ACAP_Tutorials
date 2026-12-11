## What it does

Turns each on/off state into an alarm in the OPC UA alarm list, the way a SCADA system expects it. Each alarm is an OPC UA OffNormalAlarm under the Camera object:

- It is active while the state is on, with the message `<label> is on`, the time, and a severity from `Alarms_Severity` (1 to 1000).
- When the state goes off, the message becomes `<label> is off`, but the alarm stays on the list until an operator acknowledges it. So a short event is not lost when nobody was looking.
- When the operator acknowledges it, the alarm leaves the list if the state is off already. If the state is still on, the alarm stays until it goes off.

An alarm is made the first time its state is reported. Which states become alarms is a setting, `Alarms_Send`. Take a state off that list and its alarm ends at once, as if the state went off; put it back and the app hands over the state again, so an alarm that is on comes back.

It is the Industrial track, lesson 7.

## How it works

The alarm code is lesson 7's, built on open62541's Alarms & Conditions. For each alarm, `make_alarm()` creates a condition node with `UA_Server_createCondition()`, enables it and gives it the severity. Then `raise()` and `end()` follow the state:

- `raise()` sets the message, puts the alarm on the lists (the Retain field), clears its acknowledged state, sets the time, and sets its active state, which makes the server send the event to every client that subscribed.
- `end()` clears the active state and changes the message. The server sends no event for that change by itself, so `end()` sends one with `UA_Server_triggerConditionEvent()`.
- An acknowledgement comes from the client. open62541 sets the acknowledged state and calls `on_acknowledged()`, which marks the alarm and, if the state is off, takes it off the lists.

The server runs on the main loop, and so do the sinks, so the alarm is changed directly, with no hand-over between threads.

## How it connects

It builds on the OPC UA server part, and needs it: `main.cpp` makes it right after that part and hands it by reference, `(app, opcua, {...})`. The alarms live in the server's address space, under the Camera object that part makes, which is an event notifier, so a client that subscribes to events on the Server object gets every alarm.

If the server could not start, the log says so and there are no alarms. In the reverse order at the end, the alarms go first: the destructor takes the alarm nodes' pointers back, so the server can't call into an alarm that is gone.

## Try it

Use an OPC UA client that shows alarms and conditions, such as UaExpert's Alarms & Conditions view, or Python's asyncua with an event subscription on the Server object.

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

At the start the log says which states can become alarms, and makes each alarm when its state is first reported:

```text
Alarms: gauge/above (Gauge above limit) becomes an alarm when it is reported
Alarms: made the alarm Gauge above limit (severity 500)
```

Make a state turn on, for example by setting a low limit on the gauge, and the alarm goes active. The client gets an event with the message `Gauge above limit is on`, severity 500, not acknowledged. Acknowledge it in the client, then make the state turn off again. The log follows each step:

```text
Alarms: Gauge above limit is on
Alarms: Gauge above limit acknowledged, still active
Alarms: Gauge above limit is off
```

The alarm was acknowledged while the state was on, so when the state went off it left the list. Had nobody acknowledged it, the alarm would have stayed on the list after the state went off. Change the severity with `cam.sh set {{appName}} Alarms_Severity 900`: the alarms take the new severity without a restart.
