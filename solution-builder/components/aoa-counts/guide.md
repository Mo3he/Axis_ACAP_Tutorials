## What it does

Passes on what AXIS Object Analytics counts. Object Analytics is the camera's own app for people and vehicles. You draw an area or a line in it, and it counts. This part takes the number out, so the rest of your app can use it: show it on the video, send it over MQTT, or compare it with a limit.

There are three ways to count:

- **How many are in an area now.** Make an *occupancy in area* scenario in Object Analytics, and put its number in `Aoa_Scenario`.
- **How many crossed a line** since Object Analytics last reset its count. Make a *crossline counting* scenario.
- **How many are inside a room with one door.** A crossline scenario counts one direction. Make two on the same line, one for each direction. Put the way in in `Aoa_Scenario` and the way out in `Aoa_ScenarioOut`. The count is then in minus out.

`Aoa_Class` says what to count: people (`human`), or all objects of the scenario (`total`).

It isn't from one lesson. The detector in the Computer vision track runs your own model on the video. This part has no model and no video: the camera already does that work, and the part only asks for the result.

## How it works

`AoaCounts` is a **source**: it makes results on the main loop, with no thread of its own. It talks to Object Analytics in two ways, and needs both:

- **It asks.** `aoa_api()` sends a request to `control.cgi`, the API of Object Analytics, on the camera itself. The camera gives the app its own account for that, over D-Bus, so there is no password in the settings.
- **It listens.** Object Analytics sends a camera event at every change, and `on_event()` gets it at once.

`connect()` puts the two together. It reads the configuration, and `find_scenario()` checks that your scenario exists and is of a type that counts. Then it subscribes, and only then calls `read()` for the first count. In the other order, a change between the two would be lost.

An occupancy event has the new count in it. A crossline event only says that something crossed, so the part reads the total again. It waits 0.2 seconds first (`on_crossing()`), so a group of people costs one request and not ten.

To stop listening, `disconnect()` replaces the whole event handler. The function made for it, `ax_event_handler_unsubscribe()`, blocks the main loop.

**When there is no count.** `on_timer()` asks again every 30 seconds. If Object Analytics stopped, or somebody deleted the scenario, `fail()` sends "--" as the reading and turns the state `unavailable` on. So the reading never shows an old count, which looks just like a real one. (A Modbus register can't hold "--" and keeps the last number: look at `unavailable` there.) The same timer finds Object Analytics when it's back.

**In minus out.** Object Analytics only knows how many crossed each line, not how many are inside. `in_minus_out()` keeps that number: it adds what is new on the way in and takes off what is new on the way out. Two things can go wrong there, and it handles both:

- Object Analytics can set its totals back to 0, by hand or every day. The part sees that from the time of the reset, and counts on from the new total.
- Your app can restart. `save()` keeps the count and the totals in a file, and `load()` reads them back. The people who crossed in the meantime are the difference between the saved totals and the new ones. Only if Object Analytics also resets while your app is stopped, those from before the reset are lost.

A missed person stays in the count, though. Set `Aoa_ZeroHour` to an hour when nobody is inside, such as 4 for four in the morning, and `start_the_day()` starts at 0 again every day. The app must be running when that hour begins. The count starts at 0 the first time, and never goes below 0.

## How it connects

The reading `count` goes to every part that takes readings, such as MQTT or the text on the video. A threshold part can turn it into a state, such as "more than 20 inside". The state `unavailable` is for an alarm: it says that the number can't be trusted now.

## Try it

First make a scenario: open AXIS Object Analytics on the camera's Apps page, choose **Create scenario**, and then **Occupancy in area**. Object Analytics must be running.

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

`Aoa_Scenario` is the scenario's ID, 1 at first. On this camera, 1 was a motion scenario, and the log said:

```text
Aoa: no count: AXIS Object Analytics: scenario 1 is of type motion, which doesn't count
```

The ID of the new scenario was 2. An ID that isn't there gives a list of those that are:

```text
Aoa: no count: AXIS Object Analytics: there is no scenario 999. There is: 1 (motion), 2 (occupancyInArea)
```

Set the right one, with your own ID:

```sh
cam.sh set {{appName}} Aoa_Scenario 2
```

With `Aoa_Class` at `total`, and two objects in the area:

```text
Aoa: count 2
Aoa: using scenario 2 (occupancy in area), counting all objects
```
