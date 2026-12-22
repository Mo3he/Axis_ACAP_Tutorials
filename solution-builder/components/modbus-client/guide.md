## What it does

Reads a PLC. Every `Plc_PollSeconds` the camera asks one holding register of the PLC at `Plc_Address`, as a SCADA system does, and reports it as the reading **PLC value**. It can read up to three more values, each with a name of its own. The other parts take it from there: a threshold can watch it, an output can switch with it, the panel can show it.

It also reports the on/off state **PLC unreachable**, with the address as data. The state is on while the camera can't reach the PLC, or the PLC refuses to answer, so a lamp, a message or a camera rule can say that the PLC itself is the problem. It is reported after the first try, so a part that listens knows from the start.

It's the app from the Industrial track, lesson 2, turned into a component. Lesson 2 compared the value with a limit; here a threshold part does that, so any reading can use it.

| Setting | What it does |
| --- | --- |
| `Plc_Address` | The PLC's IP address or host name. Empty: the camera doesn't read. |
| `Plc_Port` | Its Modbus TCP port: 502 for most PLCs. |
| `Plc_UnitId` | The unit ID, 1 for most PLCs. |
| `Plc_Register` | The holding register to read, counted from 0. |
| `Plc_PollSeconds` | How often to ask, from 1 to 60 seconds. |
| `Plc_Scale` | The value is the register divided by this. 10 turns 523 into 52.3. |
| `Plc_Signed` | `yes` reads the 16 bits as a number from -32768 to 32767, `no` as 0 to 65535. |
| `Plc_More` | Up to three more values, as `NAME:REGISTER:TYPE:SCALE`, separated by `;`, such as `Temp:1:s16:10;Total:10:u32`. The type is `u16` or `s16` for one register, or `u32`, `s32` or `f32` (a number with decimals) for two registers. Without a type it's `u16`, without a scale 1. |
| `Plc_WordOrder` | Which of the two registers of a 32-bit value comes first: the high word in most PLCs, the low word in some. If a 32-bit value makes no sense, try the other one. |

## How it works

`PlcReader` is a **source**, and the network can block, which the main loop must never do. So it has a thread of its own, as lesson 2 did, and the thread never touches the app's settings or the other parts. It only hands over what it found with `app.post()`, which is safe from any thread, and the main loop delivers it.

`on_settings()` runs on the main loop. It puts the settings in a `Config` under a mutex and wakes the thread. `poll()` is the thread: it connects, calls `read_registers()`, hands over the answer, waits `Plc_PollSeconds`, and repeats. The wait is a condition variable, so a new setting or a stop wakes the thread at once, instead of after a sleep.

`read_registers()` writes a Modbus request (function 3) and reads the answer, as in lesson 2. The answer is one of three things:

- **A value.** `poll()` reads the 16 bits as signed or not, divides by `Plc_Scale` and posts the reading.
- **A refusal.** The PLC answered with an exception, such as "illegal data address" for a register it doesn't have. The connection is fine, so the camera keeps asking every `Plc_PollSeconds`, and reports the PLC as unreachable. The log says why.
- **A lost connection.** The PLC closed the connection, or didn't answer in 5 seconds. Many PLCs close a connection that was idle for a while, so on a connection that had worked before, the camera first connects again and asks once more at once. Only if that fails too is the PLC unreachable; then the camera connects again after 5 seconds, and again every 5 seconds until it works.

`read_more()` asks for the values in `Plc_More` on the same connection, one request each, and puts the two registers of a 32-bit value together. If the PLC refuses one of them, that value becomes `--` and the others go on. When the PLC is away, or the settings change, `no_values()` does that for all of them, the main value too: otherwise the last numbers would stay on the video as if they were still true.

`problem()` logs a problem once, not at every try, so a PLC that is switched off for an hour is one log line, not 720. `report()` posts the state only when it changes, or when it is about another address.

The class is also a `Worker`: the constructor registers it with `app.add_worker()`, so when the app stops, `App::shutdown()` calls `stop_and_join()` first. That stops the thread, and cancels a request that waits for an answer, before the sinks send their last messages.

## How it connects

The reading is called `plc/value`, the values of `Plc_More` are `plc/value2` to `plc/value4`, and the state `plc/offline`, wherever a setting asks for a result by name: the threshold's signal, the state an output follows, or the list of results a route sends. A threshold with no signal chosen takes the first number that arrives, which here is the PLC's value, unless another part measures something too.

This part only reads. To let a PLC read the camera, or change a setting of the camera, use the Modbus server part.

## Try it

You need a PLC, or any Modbus TCP server, such as the one in the Python package `pymodbus`. Set where it is:

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh set {{appName}} Plc_Address 192.168.2.14
cam.sh set {{appName}} Plc_Port 38229
cam.sh logs {{appName}}
```

Here the PLC was a test server on a computer, with 50 in register 0. The log said:

```text
Plc: 192.168.2.14:38229, unit 1, register 0 every 1 s, scale 1, unsigned
Plc: connected to the PLC at 192.168.2.14:38229
Plc: read 50 (register 0)
Plc: PLC reachable (192.168.2.14:38229)
```

Stop the PLC, and the camera says so once, and tries again every 5 seconds:

```text
Plc: lost the PLC: the PLC closed the connection
Plc: PLC unreachable (192.168.2.14:44191)
Plc: can't reach the PLC at 192.168.2.14:44191: Could not connect to 192.168.2.14: Connection refused; trying again every 5 s
```

When the PLC is back, the camera connects by itself (`Plc: connected to the PLC at ...`, `Plc: read 42 (register 0)`, `Plc: PLC reachable (...)`). Ask for a register the PLC doesn't have (`cam.sh set {{appName}} Plc_Register 500`) to see a refusal:

```text
Plc: the PLC refused to read register 500: exception 2, illegal data address
Plc: PLC unreachable (192.168.2.14:50711)
```
