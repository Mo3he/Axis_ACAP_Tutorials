## What it does

It turns what the object detector finds into a simple answer: *are there people in view right now, yes or no?* It counts the objects of one kind, `Count_Object` (`person` by default), that are at least `Count_MinConfidence` percent sure, and reports the count. While at least `Count_MinCount` of them are in view, the state "Object present" is on.

Detectors flicker: a person at 52% in one frame may be at 48% in the next, or hidden behind someone for a moment. So "Object present" goes on **at once**, but off only after the objects have been gone for `Count_HoldSeconds`.

It's the logic of the app from the Computer vision track, lesson 4, turned into a component, with the same four settings: `ObjectType`, `MinConfidence`, `MinCount` and `HoldSeconds` in the lesson.

## How it works

`CountAndHold` is a new kind of part: a **rule**. A rule is a sink, so the app hands it every message on the main thread, in `on_message()`; and it answers some of them with new messages of its own, with `app.post()`, which reach every sink in turn. It's the same `post()` an analyzer uses from its thread; here it's called on the main thread, and the app delivers the new messages a moment later, from its queue. A rule must ignore its own messages: `on_message()` returns at once for anything that isn't `Detections`, or comes from the rule itself.

`CountAndHold::on_message()` is lesson 4's loop body:

1. **Count** the objects whose label is `Count_Object` and whose score is at least `Count_MinConfidence`.
2. **On at once, off after the hold time**: with enough of them, it notes the time (`last_seen_`) and, if "present" was off, turns it on. Without enough, it turns "present" off only once `Count_HoldSeconds` have passed since then. Like the lesson, it reports the state only when it **changes**, not for every frame.

The lesson read its settings once a second in its frame loop. Here they come to `on_settings()`, as for every sink: once when `main()` adds the rule, and again after every change, so a change applies at once, without a restart. The first call also reports the state at the start, off, so the other parts know it before the model has even loaded.

What the lesson did with the state, declaring the camera event "Object present" and sending it, isn't here: that's the camera events part's job, and it does the same for every state. The rule only decides; other parts tell the world.

## How it connects

It needs a part that finds objects, such as the object detector, and works with any of them: it only reads `Detections` messages, their labels and scores. The detector only reports objects above its own minimum confidence, so the rule can't count what the detector left out: to count less certain objects, lower both. It reports the reading `count` and the state `present`, with the object and the count as details, which become the camera event's data, MQTT's JSON fields or Home Assistant's sensors, as with any other part.

In `main.cpp` it's made after the sinks and before the analyzers: `CountAndHold count(app, "count")`, then `app.add_sink(count)`. When the app stops, it's taken down before the sinks, after the detector.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

The log says `Watching for person (at least 1, 50% sure, held 3 s)`. Walk into the middle of the view: `1 person in view (best 87%): present`. Walk out, and three seconds later: `No person for 3 s: not present`. To try it with something the camera already sees, count that instead, for example:

```sh
cam.sh set {{appName}} Count_Object chair
```
