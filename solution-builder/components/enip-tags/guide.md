## What it does

Reads named tags from a ControlLogix PLC. A programmer gives each value in such a PLC a name and a type, such as **Tank_Level**, a DINT. Every `Enip_PollSeconds` the camera asks for the tags in `Enip_Tags`, up to four, and reports each one as a reading with the tag's name. The other parts take it from there: the panel shows it on the video, a threshold watches it, a message carries it.

It also reports the on/off state **PLC unreachable**, with the address as data, so a lamp, a message or a camera rule can say that the PLC itself is the problem.

It only reads. It never writes a tag.

It's the app from the Industrial track, lesson 10, turned into a component. The protocol, CIP over EtherNet/IP, is spoken by the library **libplctag**, which the `Dockerfile` builds from source.

| Setting | What it does |
| --- | --- |
| `Enip_Address` | The PLC's IP address or host name. Empty: the camera doesn't read. |
| `Enip_Port` | Its EtherNet/IP port: 44818 for a real PLC. |
| `Enip_Path` | The route to the PLC's CPU. `1,0` means through the backplane (`1`) to slot 0 (`0`), where a ControlLogix's CPU usually sits. |
| `Enip_Tags` | Up to four `NAME:TYPE` entries, separated by `;`. The type is `DINT` or `INT` (whole numbers), `REAL` (a number with decimals) or `BOOL` (on or off). |
| `Enip_PollSeconds` | How often to ask, from 1 to 60 seconds. |

> [!NOTE]
> This part was tested with libplctag's own PLC simulator, not with a real ControlLogix. Try it with your PLC before you count on it.

## How it works

`EnipReader` is a **source**, and libplctag waits for the network, which the main loop must never do. So it has a thread of its own. The thread never touches the app's settings or the other parts: it hands over what it found with `app.post()`, which is safe from any thread, and the main loop delivers it.

`on_settings()` runs on the main loop. `parse_tags()` turns the text in `Enip_Tags` into a list, and logs each entry it can't use. The list goes into a `Config` under a mutex, and the thread wakes up.

`poll()` is the thread. Each tag has an `OpenTag`, which holds libplctag's number for it and closes it when it goes. `open()` opens a tag; the first one also connects to the PLC. Then `poll()` reads each open tag. The PLC sends the value's type along, and `wrong_type()` compares it with the type in `Enip_Tags`: the bytes of an INT, read as a DINT, would make a number that looks real and is wrong. `value_of()` takes the value out as the tag's type. A REAL has about 7 digits, so 24.8 comes as 24.7999992; it's rounded to those 7.

Two kinds of problems look alike in libplctag, a status below 0, but need different answers. `is_connection_problem()` tells them apart:

- **One tag**, such as a name the PLC doesn't have, an array index past the end, or another type than `Enip_Tags` says. It's logged once, the other tags go on, and the tag is tried again every 5 seconds.
- **The PLC or the network.** All tags are closed, the state **PLC unreachable** goes on, and the camera tries again every 5 seconds.

Either way, and also when the settings change, `no_value()` reports `--` for a tag that had a value. Otherwise the last number would stay on the video as if it were still true.

The class is also a `Worker`: when the app stops, `App::shutdown()` calls `stop_and_join()` first, before the sinks send their last messages. A request that waits for its answer ends within 2 seconds.

## How it connects

The readings are called `enip/tag1` to `enip/tag4`, in the order of `Enip_Tags`, and the state `enip/offline`. A route or a signal setting takes those names. The threshold's signal setting also takes the tag's own name, such as **Tank_Level**.

A BOOL is a yes or no, not a number, so a threshold can't watch it. The Modbus server and OPC UA server parts offer a reading's last number, and don't know `--`; let the PLC or SCADA system read **PLC unreachable** too.

## Try it

You need a ControlLogix PLC, or the simulated one from the Industrial track, lesson 10. Set where it is, and which tags to read:

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh set {{appName}} Enip_Address 192.168.2.14
cam.sh set {{appName}} Enip_Tags 'Tank_Level:DINT;Temp:REAL;Pump:BOOL'
cam.sh logs {{appName}}
```

Here the PLC was a simulated one on a computer. The log said:

```text
Enip: 192.168.2.14:53849, path 1,0, 3 tag(s) every 1 s
Enip: read Tank_Level 50
Enip: PLC reachable (192.168.2.14:53849)
Enip: read Temp 24.8
Enip: read Pump yes
```

(The simulated PLC used another port than 44818, set with `Enip_Port`.) Stop the PLC, and the camera says so once, and tries again every 5 seconds:

```text
Enip: no answer from the PLC at 192.168.2.14:53849: PLCTAG_ERR_TIMEOUT; trying again every 5 s
Enip: PLC unreachable (192.168.2.14:53849)
```

A tag that isn't in the PLC is about that tag only, and the others go on:

```text
Enip: can't read tag No_Such_Tag: PLCTAG_ERR_BAD_PARAM
Enip: read Temp 24.8
```
