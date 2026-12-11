## What it does

Makes the camera a Modbus TCP server, like a small field device. A PLC or a SCADA system connects to it and reads the results the other parts report, as numbered registers. It can also change some of the app's settings, such as a threshold, by writing a register.

It's the app from the Industrial track, lessons 1 and 6, turned into a component. Lesson 1 served the camera's temperature, and lesson 6 served camera events. Here it serves whatever parts you chose.

The address map is made from the parts in your app, in the order `main.cpp` lists them:

| What | Where | Function codes |
| --- | --- | --- |
| A number reading, such as the temperature | Input register 0, 1, 2 and so on, in order | 4 |
| An on/off state, such as "above threshold" | Discrete input 0, 1, 2 and so on, in order | 2 |
| How often that state turned on | Input register 100, 101, 102 and so on, in the order of the states | 4 |
| A setting a PLC may change | Holding register 0, 1, 2 and so on, in the order of `Modbus_Writable` | 3, 6 and 16 |

A number is sent as a signed 16-bit whole number: the reading times `Modbus_Scale`, rounded. With the default scale of 10, a temperature of 52.3 is 523. A reading that has not arrived yet is 0. Text readings, such as a color name, are not served. A count goes back to 0 after 65535.

## How it works

`ModbusServer` is a **sink**. `main.cpp` gives its constructor the list of everything the other parts report. `ModbusServer::ModbusServer()` walks that list once and gives each number the next input register and each state the next discrete input. The addresses are fixed when the app is built, so they never move: a reading that arrives late, or a route you change, can't shift the registers a PLC already uses. The log lists the map, one line for each address, and says what it leaves out (`Modbus: not served: color/seen_color (text)`).

`on_message()` keeps the latest value of every number and state it is given. It doesn't make the register yet: `input_register()` does that when a PLC asks, and `to_int16()` rounds the reading times `Modbus_Scale` and keeps it between -32768 and 32767. Because the value is kept as it came, a new `Modbus_Scale` applies to the next request, with no wait for a new reading.

The server runs on the main loop, with no thread of its own, like the other parts. `listen_on()` makes a `GSocketService`. Its "incoming" signal calls `accept()`, which makes each connection a source on the main loop; `on_ready()` and `serve()` read what came, and `answer()` makes the reply. A request is answered from the app's own data at once, so nothing needs a lock. That is a change from lessons 1 and 6, where each client had a thread and the registers were behind a mutex.

`answer()` knows functions 2, 3, 4, 6 and 16, as the lessons do. Another function gets exception 1, an address that doesn't exist gets exception 2, and a count that is not allowed gets exception 3. A client that says nothing for 60 seconds is dropped by `check_idle()`.

A write to a holding register goes through `write_holding()`. It checks that the setting exists, then calls `app.set_param()`, which is safe from anywhere and saves the setting on the main loop, like a change made on the settings page. Every part that has the setting hears about it, so a PLC that writes the threshold's level (Threshold_Level) changes the threshold at once. The value is a signed 16-bit whole number: writing 65531 sets -5. Until the new setting shows in the app's settings, a read of the register gives the value that was written. PLCs often write the same value at every scan; a write of the value the setting already has is not saved again, so it costs nothing.

## How it connects

Which results are served is a setting, `Modbus_Send`: `*` for all, or a list such as `health/memory,threshold/above`. `main.cpp` registers the part with it (`app.add_sink(modbus, "Modbus_Send")`), so the app only hands it those results. A result you take off the list goes back to 0 in its register. Put it back, and the app hands a state over again, so its discrete input is right at once; a reading comes back with its next value. The addresses stay where they are.

`Modbus_Writable` lists the settings a PLC may change, such as `Threshold_Level,Sys_IntervalSeconds`, and is empty by default. A name that is not a setting of this app keeps its address, and a write to it gets exception 4 and a log line (`Modbus: Nope_Setting is not a setting of this app (Modbus_Writable)`). List only what a PLC should change.

When something else on the camera already uses the port, the app keeps running and says so (`Modbus: could not listen on port 1502`). Set another `Modbus_Port` and it listens at once, with no restart.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

The log lists the map. This is the output of the temperature app on an AXIS D6310, where port 1502 was already in use, so the app was given port 1503:

```text
Modbus: input register 0 = health/temperature (x10)
Modbus: input register 1 = health/cpu_load (x10)
Modbus: input register 2 = health/memory (x10)
Modbus: discrete input 0 = threshold/above, count in input register 100
Modbus: holding register 0 = Threshold_Level (writable)
Modbus: could not listen on port 1502: Error binding to address [::]:1502: Address already in use. Set Modbus_Port to another number.
Modbus: server on port 1503
```

Read it like a PLC would, with Python and `pip install pymodbus`:

```python
from pymodbus.client import ModbusTcpClient
c = ModbusTcpClient("192.168.0.246", port=1503)
c.connect()
print(c.read_input_registers(0, count=3).registers)
print(c.read_holding_registers(0, count=1).registers)
c.write_register(0, 65)
```

On that camera the first line printed `[0, 16, 490]`: the camera has no chip temperature sensor, so register 0 is 0; the CPU load is 1.6 (16 at the scale of 10) and 49 percent of the memory is in use (490). The second line printed `[70]`, the threshold's level. After the write, the log said `Modbus: 192.168.2.14 set Threshold_Level to 65 (holding register 0)`, and the threshold part followed with `Threshold: the first number above 65 (off below 63, after 5 s)`.
