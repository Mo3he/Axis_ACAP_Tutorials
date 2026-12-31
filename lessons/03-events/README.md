---
title: Events the camera can act on
summary: Send your own events, then use the camera's built-in rules to react to them, with no extra code. Learn the difference between stateful and stateless events.
time: 45 to 90 minutes
needs: Lesson 2
code: yes
---

# Lesson 3: Events the camera can act on

## What you'll learn

- What events are, and why they're the most useful thing an app can send
- What the difference is between **stateful** events (on/off) and **stateless** events (a pulse)
- How to declare and send events with the **axevent** library
- How one event can cover several things of the same kind with a **source** field, such as which door
- How to use them in the device's **rules** to show text on the video, publish MQTT, record, and more

## The idea

Axis devices are built around **events**. Motion is detected, a door opens, a schedule starts, an input goes high: each is an event. **Rules** connect them to **actions**: when *this* happens, do *that*.

When your app declares its own events, they appear in the same rule editor as the built-in ones. Anything the Axis device can already do, such as record video, send an email, publish to MQTT, call a webhook, switch an output, or show text on the video, your app can now trigger. That's often all an app needs to do: detect something, then send an event.

This lesson's app sends two events:

| Event | Kind | When |
| --- | --- | --- |
| **Switch** | Stateful | Follows the app's `Switch` setting: on or off. Rules can act *while* it's on. |
| **Heartbeat** | Stateless | Every `HeartbeatSeconds`, with a counter. Rules act *once per pulse*. |

> [!TIP]
> **Which kind should I use?** If it has a *state* that lasts (a door is open, a person is in the zone, a temperature is too high), use a **stateful** event. If it's a moment (a button was pressed, a car crossed a line, a barcode was read), use a **stateless** event.

![1. You set the app's Switch setting to yes, with cam.sh set or param.cgi. 2. The app, tut_events, sends its Switch event (stateful, on or off) to the camera's event system; it also sends a Heartbeat event (stateless) on a timer. 3. A rule you made, Tutorial switch, has Switch as its condition. 4. While the rule is active, its action shows the overlay text Switch is ON. Other actions could publish MQTT or flash the status LED.](images/how-it-works.webp)

## Build, install and run

If you opened a new terminal, load `camera.env` first. Then move to this lesson's folder, and build, install and start the app:

<!-- tabs:install -->
### cam.sh

```sh
cd ~/acap/Axis_ACAP_Tutorials/lessons/03-events
./build.sh
cam.sh install build/Tutorial_Events_1_0_2_aarch64.eap
cam.sh start tut_events
cam.sh set tut_events HeartbeatSeconds 5
cam.sh set tut_events Switch yes
cam.sh logs tut_events
```

### curl

```sh
cd ~/acap/Axis_ACAP_Tutorials/lessons/03-events
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/Tutorial_Events_1_0_2_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=tut_events"
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.tut_events.HeartbeatSeconds=5
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.tut_events.Switch=yes
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/admin/systemlog.cgi" | grep -i tut_events
```
<!-- /tabs -->

## What you should see

> [!NOTE]
> The commands above change settings right after the start. In the first second or two the camera can save the new value without telling the app. If the log doesn't show your `Heartbeat every 5 s` or `Switch is now ON`, restart the app: it reads all settings when it starts.

```text
tut_events[3326053]: Switch is now OFF
tut_events[3326053]: Heartbeat every 5 s
tut_events[3326053]: Switch is now OFF
tut_events[3326053]: Heartbeat every 5 s
tut_events[3326053]: Switch is now ON
tut_events[3326053]: Heartbeat every 5 s
tut_events[3326053]: Heartbeat 1
tut_events[3326053]: Heartbeat 2
```

`HeartbeatSeconds` is 60 by default and can be 0 to 3600. Set it to 0 to turn the heartbeat off.

The app logs its settings when it starts and each time one changes, so the first lines repeat: once at startup, then as you set `HeartbeatSeconds` and `Switch`.

The heartbeats come every few seconds, so if you read the log right after the `set` commands, wait ten seconds and read it again. Or watch it live with `cam.sh follow tut_events` (the same `systemlog.cgi` request as above, repeated every 2 seconds).

The log only shows that the app *sent* the events. To see the camera *use* them, make a rule.

## Make a rule: show text on the video while the switch is on

The overlay text action fills in a text overlay that contains the `#D` code. `#D` is a placeholder: the action replaces it with the rule's text. Without such an overlay, the rule works but nothing appears on the video.

1. Add the overlay: go to **Video -> Overlays**, add a **Text** overlay, and type `#D` in it.
2. On the camera's web page, go to **System -> Events** and open the **Rules** tab.
3. Click **Add a rule** and name it `Tutorial switch`.
4. Under **Condition**, open **Select a condition** and pick **Switch** in the **Application** group. Leave **Invert this condition** off.
5. Under **Action**, pick **Use overlay text while the rule is active**. Choose the video channel and type `Switch is ON`.
6. Click **Save**.

![The Add rule dialog with the Switch condition and the overlay text action](images/rule.webp)

Now open the live view and flip the switch:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh set tut_events Switch yes
cam.sh set tut_events Switch no
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.tut_events.Switch=yes
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.tut_events.Switch=no
```
<!-- /tabs -->

The text appears while the switch is on and disappears when it's off. Your app is now driving the Axis device's own features.

> [!TIP]
> No live view handy? Use the action **Flash status LED while the rule is active** instead, and watch the LED on the camera.

### Try a stateless event too

Make a second rule with **Heartbeat** as the condition. A good action to try is **Send MQTT publish message**, if you have an MQTT broker (set it up under **System -> MQTT**). The camera then publishes a message every time your app sends a heartbeat. The [IoT track](https://axis.mohome.net/Axis_ACAP_Tutorial_IoT/) goes much further with this.

## How the code works

Open [`app/main.c`](app/main.c).

### 1. A topic: where the event lives

Every event has a **topic**, a path that sorts it into the device's event tree. Apps use this layout:

```text
tnsaxis:CameraApplicationPlatform / tut_events / Switch
```

`new_topic()` builds it, and gives each level a **nice name**: the text people see in the rule editor.

```c
ax_event_key_value_set_add_key_value(set, "topic0", "tnsaxis", "CameraApplicationPlatform",
                                     AX_VALUE_TYPE_STRING, NULL);
ax_event_key_value_set_add_key_value(set, "topic1", "tnsaxis", APP_NAME,
                                     AX_VALUE_TYPE_STRING, NULL);
ax_event_key_value_set_add_nice_names(set, "topic1", "tnsaxis", APP_NAME, APP_LABEL, NULL);
ax_event_key_value_set_add_key_value(set, "topic2", "tnsaxis", event, AX_VALUE_TYPE_STRING, NULL);
ax_event_key_value_set_add_nice_names(set, "topic2", "tnsaxis", event, label, NULL);
```

`topic0` is `CameraApplicationPlatform`, `topic1` is the app and `topic2` is the event: the three levels of the path above.

### 2. Declare the event once, at startup

A **declaration** tells the camera "this app can send this event, with these fields". It's what makes the event appear in the rule editor, even before the app has sent it.

```c
gboolean off            = FALSE;
AXEventKeyValueSet* set = new_topic("Switch", "Switch");
ax_event_key_value_set_add_key_value(set, "active", NULL, &off, AX_VALUE_TYPE_BOOL, NULL);
ax_event_key_value_set_mark_as_data(set, "active", NULL, NULL);
app.switch_id = declare(app.events, set, FALSE);
```

The `stateless` argument of `ax_event_handler_declare` (inside `declare()`) says whether the event is **stateless**. `FALSE` here makes `Switch` stateful, and its `active` field becomes the state that rules check. `Heartbeat` is declared with `TRUE`.

### 3. Send it whenever something happens

```c
AXEventKeyValueSet* set = ax_event_key_value_set_new();
ax_event_key_value_set_add_key_value(set, "active", NULL, &active, AX_VALUE_TYPE_BOOL, NULL);
AXEvent* event = ax_event_new2(set, NULL);
ax_event_handler_send_event(app->events, app->switch_id, event, &error);
```

You send only the data fields; the camera adds the topic from the declaration.

> [!TIP]
> **Always send a stateful event's current state at startup.** The Axis device remembers the last state it saw, and a rule that triggers on "active" won't know the real state of a freshly started app until you tell it. This app sends `Switch` two seconds after starting, once the declarations are in place.
>
> **A VMS (video management system) that subscribes later gets the current state at once** (ONVIF, the open standard for network video, calls this "Initialized"), as long as it subscribes to your app's topic (`tnsaxis:CameraApplicationPlatform/tut_events//.`). A subscriber to *everything* gets the state of at most 50 stateful events, so on an Axis device with many apps it may not get yours.

### 4. One event, several sources

Some apps watch several things of the same kind: two doors, four zones, eight sensors. Instead of declaring `Door1` and `Door2`, declare one `Door` event with a **source** field that says which door, once for each door. The device's own events work this way: **Digital input** is one event, and its port is the source.

This lesson's app doesn't have a door event: the code below is an example to copy into your own app, not part of `app/main.c`.

```c
const char* names[] = {"Front door", "Back door"};
for (gint door = 1; door <= 2; door++) {
    set = new_topic("Door", "Door");
    ax_event_key_value_set_add_key_value(set, "door", NULL, &door, AX_VALUE_TYPE_INT, NULL);
    ax_event_key_value_set_mark_as_source(set, "door", NULL, NULL);
    ax_event_key_value_set_add_nice_names(set, "door", NULL, "Door", names[door - 1], NULL);
    ax_event_key_value_set_add_key_value(set, "open", NULL, &off, AX_VALUE_TYPE_BOOL, NULL);
    ax_event_key_value_set_mark_as_data(set, "open", NULL, NULL);
    app.door_id[door - 1] = declare(app.events, set, FALSE);
}
```

Each declaration gets its own id, so send each door's state with its id, and include the source field: `door` and `open` in the key-value set. The camera then lists one **Door** event with a **Door** field whose values are *Front door* and *Back door*, the same shape as its own **Digital input port** event and its port.

Use a source for *which one*, and a data field for *what happened*: the door is a source, open or closed is data. A rule can only use an event with **one** data field, so if you also want to send a value, give it an event of its own.

## Try it yourself

1. **Add a field.** Give `Heartbeat` a second data field, such as `"uptime"` in seconds (`AX_VALUE_TYPE_INT`). Declare it, send it, and check that the rule editor lets you filter on it.
2. **A real state.** Replace the `Switch` setting with something real: for example, make the event active between 08:00 and 17:00 ("office hours"). Use a timer to check the clock every minute.
3. **Chain lessons.** Combine lessons 2 and 3: add a `Threshold` setting, generate a random number every second, and send a stateful `TooHigh` event while the number is above the threshold.
4. **Two switches, one event.** Add a second setting, `Switch2`, and turn the two settings into one `Switch` event with a source field, as in section 4. Make a rule that only reacts to the second switch.

## Build it yourself

Would you rather write the code than read it? The `exercise` folder is this lesson's app with the important pieces taken out, and a `TODO` comment where each one was. Fill them in, with *How the code works* above as your guide, then build and install it as before:

```sh
cd ~/acap/Axis_ACAP_Tutorials/lessons/03-events/exercise
./build.sh
```

<!-- exercise-steps -->

1. `app/Makefile`: Add axevent to the libraries the app uses.

   <details><summary>Hint</summary>

   The event library's pkg-config name is `axevent`.

   </details>

2. `app/main.c`: Add the event's own name as topic2 in the tnsaxis namespace, like topic1 above, with label as its nice name.

   <details><summary>Hint</summary>

   topic1 above shows both calls: ax_event_key_value_set_add_key_value() for the value and ax_event_key_value_set_add_nice_names() for the label.

   </details>

3. `app/main.c`: Declare the stateful Switch event: new_topic("Switch", "Switch"), a bool field active (FALSE to start) marked as data, then declare() it as not stateless into app.switch_id.

   <details><summary>Hint</summary>

   The field's value is a pointer to a gboolean. ax_event_key_value_set_mark_as_data() makes active the event's data, which is what makes it the state. declare() takes FALSE for "not stateless".

   </details>

4. `app/main.c`: Declare the stateless Heartbeat event the same way, with an int field count (0 to start) marked as data, into app.heartbeat_id.

   <details><summary>Hint</summary>

   The same steps as Switch, with a gint and AX_VALUE_TYPE_INT, and TRUE for stateless. Reuse set: declare() frees the previous one.

   </details>

5. `app/main.c`: Make an AXEvent from values with ax_event_new2() and send it with ax_event_handler_send_event(). Log a warning if that fails, then free the event.

   <details><summary>Hint</summary>

   ax_event_new2() takes the key-value set and a timestamp; NULL means now. ax_event_free() frees the event, sent or not.

   </details>

6. `app/main.c`: Put active in the set as the bool field active and send it with send(app, app->switch_id, set).

   <details><summary>Hint</summary>

   Add the field as in the declaration: a pointer to active, AX_VALUE_TYPE_BOOL. send() frees the set.

   </details>

<!-- /exercise-steps -->

TODO 1 is in the Makefile: until it's done, the build ends with `undefined reference to 'ax_event_key_value_set_new'`. The header is found, but the library isn't linked: the error you'd get in your own app if you forgot it. Stuck? Open a step's hint above, or run `./check.sh` in the `exercise` folder: it shows only the lines where your files differ from the lesson's. The finished code is in [`app/`](app/).

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Lesson 6](../06-ai/README.md) sets up VS Code with GitHub Copilot for these lessons and shows how to review what it does; if you haven't done it yet, come back to this section afterwards. The prompts work in other AI assistants too. Try the *Change it* exercise below yourself first, then with the assistant, and compare.

**Understand it.** In **Ask** mode:

```text
In lessons/03-events/app/main.c, what is the difference between the Switch and the Heartbeat events? Show where each one is declared and where it is sent.
```

**Change it.** This is exercise 1 from *Try it yourself*. In **Agent** mode:

```text
In lessons/03-events, give the Heartbeat event a second data field, uptime: how many seconds the app has been running, as an integer. Declare it and send it. Check the axevent functions in .sdk/aarch64/include/axsdk/axevent/ before you use them. Then build the lesson with ./build.sh and fix any errors.
```

**Check its work** before you keep it:

- The field has the same name and type, `AX_VALUE_TYPE_INT`, where the event is declared and where it's sent. The camera drops values that don't match the declaration.
- The app must be reinstalled for a changed declaration to show up in the rule editor.

**When it goes wrong**, paste the exact lines, not a description of them:

```text
My Heartbeat rule no longer fires after the change. Here is the app's log:
<paste the log lines>
```

> [!NOTE]
> **What we saw.** Copilot's change was correct, but it also wrote in a comment that Heartbeat can no longer trigger rules, quoting a note in the axevent header that only events with one data field can trigger actions. On our camera, a rule with the two-field Heartbeat as its condition still fired on every pulse, and the rule editor let us filter on both fields. Assistants repeat documentation faithfully, even when the device behaves differently, so test claims like this on your camera.

## If something goes wrong

<details>
<summary>The event doesn't appear in the rule editor</summary>

Make sure the app is running: declarations disappear when it stops. Reload the rule editor page after starting the app.

</details>

<details>
<summary>The rule never triggers</summary>

Check that **Invert this condition** is off, then flip the switch off and on again: the rule reacts to changes.

</details>

<details>
<summary>The overlay text doesn't show</summary>

Add a text overlay with `#D` in it under **Video -> Overlays**, as described before the rule steps.

</details>

## Axis's examples

Axis's own example code for the same thing, to compare with:

- [`axevent`](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/axevent): sending events, and subscribing to them.

## Next

Your app can be configured and can talk to the rest of the Axis device. In [lesson 4](../04-web-ui/README.md) it gets its own **web page**.
