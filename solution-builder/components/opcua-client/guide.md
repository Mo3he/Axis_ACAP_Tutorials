## What it does

Watches values in an OPC UA server, such as a PLC, a gateway or a SCADA system. The camera connects as a client and subscribes to the nodes in `Opc_Nodes`, up to four. The server then sends a message each time one changes, so the camera doesn't ask again and again. Each value is a reading with the label you gave it, for the panel, a threshold or a message.

It also reports the on/off state **OPC UA server unreachable**, with the address as data.

It only reads. It never writes to the server.

It's the app from the Industrial track, lesson 9, turned into a component.

| Setting | What it does |
| --- | --- |
| `Opc_Endpoint` | The server's address, such as `opc.tcp://192.168.2.12:4840`. Empty: the camera doesn't connect. |
| `Opc_Nodes` | Up to four `label=nodeid` entries, separated by `\|`, such as `Level=ns=2;s=Tank/Level`. The label is the part before the first `=`. |
| `Opc_PublishMs` | How often the server may send changes, from 100 to 60000 milliseconds. |

> [!WARNING]
> The connection has no login and no encryption, as in the lesson. Use it only on a network you trust.

## How it works

`NodeWatcher` is a **source**, and connecting can block, which the main loop must never do. So the connection lives on a thread of its own, which hands over the values with `app.post()`.

`on_settings()` runs on the main loop. `parse_nodes()` turns the text in `Opc_Nodes` into a list, and the thread gets it in a `Config` under a mutex.

The compiler warns about one variable in open62541's own client code, so the `Makefile` leaves that one kind of warning as a warning, as in the lesson.

`run()` is the thread. It makes a `Node` for each entry, and calls `session()` again and again, with 5 seconds in between while the server is away. `session()` is one connection, from start to end: it connects, makes a subscription, calls `watch()` for each node, and then listens with open62541's `UA_Client_run_iterate`. It returns what went wrong, or nothing when the app stops or the settings changed.

When a value changes, open62541 calls `on_data()`, which passes it to `received()`. In OPC UA each value comes with a **status**. Only a value with the status Good counts: a sensor that failed may still have a number, such as 0, and that number must not be shown. For anything else `no_value()` reports `--` and logs the status once. It does the same for all nodes when the connection is lost or the settings change.

A server that loses its power says no goodbye, and a server with nothing new to say is quiet too. So every 10 seconds the client asks it for its state (`connectivityCheckInterval`). Without an answer within 5 seconds, the connection counts as lost.

A node the server refuses, such as one that doesn't exist, is about that node only. The others go on, and the refused one is tried again every 30 seconds.

The class is also a `Worker`: when the app stops, `App::shutdown()` calls `stop_and_join()` first, before the sinks send their last messages.

## How it connects

The readings are called `opc/node1` to `opc/node4`, in the order of `Opc_Nodes`, and the state `opc/offline`. A route or a signal setting takes those names. The threshold's signal setting also takes your own label, such as `Level`.

A Boolean is a yes or no, not a number, so a threshold can't watch it. The Modbus server and OPC UA server parts offer a reading's last number, and don't know `--`; let the other side read **OPC UA server unreachable** too.

To offer the camera's own values to a SCADA system instead, use the OPC UA server part.

## Try it

You need an OPC UA server. The Industrial track, lesson 9, has a simulated one. Set where it is:

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh set {{appName}} Opc_Endpoint opc.tcp://192.168.2.14:4840
cam.sh set {{appName}} Opc_Nodes 'Level=ns=2;s=Tank/Level|Temp=ns=2;s=Tank/Temperature'
cam.sh logs {{appName}}
```

Here the server was a test server on a computer. The log said:

```text
Opc: opc.tcp://192.168.2.14:56267, 3 node(s), changes every 500 ms
Opc: server reachable (opc.tcp://192.168.2.14:56267)
Opc: Level is 50
Opc: Temp is 24.8
Opc: Pump is yes
```

Stop the server, and the camera says so once, and tries again every 5 seconds:

```text
Opc: lost the server: the connection was closed; trying again every 5 s
Opc: server unreachable (opc.tcp://192.168.2.14:56267)
```
