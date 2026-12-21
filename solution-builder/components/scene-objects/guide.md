## What it does

The camera already looks for people and vehicles all the time: AXIS Object Analytics and other functions need them. AXIS OS publishes what it finds, frame by frame, as **AXIS Scene Metadata**. This part listens to that. It reports every object with its kind, how sure the camera is, and where it is, as a box.

The object detector from the Computer vision track, lesson 3, gives the other parts the same thing, but with a neural network of its own in the app. Which one to choose:

| | Object detector | This part |
| --- | --- | --- |
| Finds | 80 kinds of everyday things, such as a chair or a dog | People, vehicles and what belongs to them |
| Looks at | The middle of the picture, still or moving | The whole picture, mostly things that move |
| Costs | A model in the package, and time on the AI accelerator | Almost nothing: the camera does this work anyway |
| Needs | AXIS OS 12.10.68 or later | AXIS OS 12.11.147 or later |

| Setting | What it does |
| --- | --- |
| `Scene_MinConfidence` | How sure, in percent, the camera must be of what an object is. |
| `Scene_Unclassified` | `yes` also reports things that move before the camera knows what they are, with the label `object`. |

## How it works

The metadata comes through **Device Data Hub**, a service inside the camera where one program publishes data under a **topic**, and others subscribe to it. The manifest asks for access to it with `deviceDataHub`. The topic here is `com.axis.scene.frame.v1`, and a filter on `channel_id` asks for the camera's first view only.

`SceneObjects` is a **source**. `subscribe()` makes a client, connects it, and makes a subscriber with a callback and the filter. Each call reports an error in a `DHError` that the caller must free; `check()` turns it into an exception.

Connecting can take a while, which the main loop must never do, so `run()` does it on a thread of its own. It looks every 5 seconds if the connection is still there, and connects again if not. That isn't only for bad luck: right after an install the camera is still setting up the app's access, and drops the first connection.

`on_data()` runs for every message, on a thread that belongs to the library. `received()` reads the JSON. Two things are easy to miss in it: a frame without objects has no `detections` at all, and an object has no `class` until the camera knows what it is. The boxes are already fractions of the whole picture, from its top left corner, as the `Detections` message wants them.

`label_of()` turns the camera's names into the ones the other parts know: `Human` becomes `person`, as the object detector calls it, and other names become small letters.

The Device Data Hub library in the SDK changed after 12.10, so an app with this part is built with SDK 12.11.1: see the first lines of the `Dockerfile`. That is also why it needs AXIS OS 12.11.147.

## How it connects

It sends `Detections`, as the object detector does, so **Count and hold** and **Boxes on the video** work with it unchanged. The reading `scene/count`, how many objects there are, reaches every sink. It can't be in one app with a detector, because the two would count the same person twice.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh set {{appName}} Scene_Unclassified yes
cam.sh logs {{appName}}
```

Move something in front of the camera. The log said here:

```text
Scene: subscribed to com.axis.scene.frame.v1, channel 1
Scene: 1 objects: object 100% at x 0.15-0.17 y 0.60-0.66
Scene: 0 objects
```

`object` is something that moved, and the camera didn't know what it was. With `Scene_Unclassified` at `no` you only see what it recognized. Set it back when you're done, or every shadow counts.
