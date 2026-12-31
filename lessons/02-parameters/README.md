---
title: Settings with parameters
summary: Give your app settings that people can change in the web page of the Axis device, and react to changes while the app runs.
time: 30 to 60 minutes
needs: Lesson 1
code: yes
---

# Lesson 2: Settings with parameters

## What you'll learn

- How to declare settings in `manifest.json` so the Axis device stores them and shows them in the web interface
- How to read them from C with the **axparameter** library
- How to react the moment someone changes a setting, without restarting the app
- How to run code on a timer with a **GLib main loop**, the backbone of almost every ACAP
- What happens to settings when the app is upgraded, and which accounts can read and change them
- How an app keeps something of its own, in a parameter or a file

## The idea

Most apps need some configuration: a server address, a threshold, an on/off switch. ACAP **parameters** handle this for you. You list them in the manifest; the Axis device stores their values, keeps them across reboots and upgrades, shows them in the web interface, and lets scripts change them through its API.

This lesson's app logs a message on a timer. It has three settings:

```json
"paramConfig": [
  { "name": "Enabled", "default": "yes", "type": "bool:no,yes" },
  { "name": "Message", "default": "Hello from parameters", "type": "string" },
  { "name": "IntervalSeconds", "default": "10", "type": "int:min=1;max=3600" }
]
```

The `type` controls both what's allowed and how the web interface shows the setting: `bool` becomes a checkbox, `int` a number field with its limits, `string` a text box. The form also splits the name into words, so `IntervalSeconds` is shown as "Interval seconds". Other types include `enum` (a drop-down, used in lesson 5) and `password`, which hides its value.

An `enum` lists its choices after the colon, separated by commas, and writes each choice as `value|Label`. In lesson 5, the manifest has `enum:none|No bug,crash|Crash (segmentation fault),...`, and the app compares the setting with the value, for example `g_strcmp0(bug, "crash")`.

![1. You change a setting in the app's Settings dialog, with cam.sh set or with param.cgi. The camera stores it under root.Tut_params, with Enabled, Message and IntervalSeconds. 2. The camera calls the app's callback, on_param_changed, with the new value, and the callback keeps it. 3. 300 ms later, apply_settings uses the kept values and restarts the timer. 4. The timer, on_tick, logs Message every IntervalSeconds. Only at the start, the app reads the values from the camera itself.](images/how-it-works.webp)

## Build, install and run

If you opened a new terminal, load `camera.env` first. Then move to this lesson's folder, and build, install and start the app:

<!-- tabs:install -->
### cam.sh

```sh
cd ~/acap/Axis_ACAP_Tutorials/lessons/02-parameters
./build.sh
cam.sh install build/Tutorial_Parameters_1_0_2_aarch64.eap
cam.sh start tut_params
cam.sh logs tut_params
```

### curl

```sh
cd ~/acap/Axis_ACAP_Tutorials/lessons/02-parameters
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/Tutorial_Parameters_1_0_2_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=tut_params"
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/admin/systemlog.cgi" | grep -i tut_params
```
<!-- /tabs -->

## What you should see

> [!NOTE]
> Wait a few seconds after the app starts before you change a setting. In the first second or two the camera can save the new value without telling the app. A new `Settings:` line in the log shows that the app has it. If none comes, restart the app: it reads all settings when it starts.

The app logs this:

```text
tut_params[3066912]: Settings: Enabled=yes IntervalSeconds=10 Message='Hello from parameters'
tut_params[3066912]: Hello from parameters
tut_params[3066912]: Hello from parameters
```

The first line shows the settings the app read at startup, with the defaults from the manifest. Then it logs `Message` every `IntervalSeconds`.

This app's manifest uses `"runMode": "respawn"`, so it keeps running until you stop it.

## Change a setting while it runs

<!-- tabs:install -->
### cam.sh

```sh
cam.sh params tut_params
cam.sh set tut_params IntervalSeconds 2
cam.sh set tut_params Message 'Changed from cam.sh'
cam.sh follow tut_params
```

`follow` keeps printing new log lines. Press **Ctrl+C** to stop watching.

### curl

Settings live in the device's parameter list, under `root.` and the app's name. `param.cgi` lists and changes them:

```sh
# List the app's settings
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/param.cgi?action=list&group=root.tut_params"
# Change two of them (--data-urlencode takes care of spaces and other characters)
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.tut_params.IntervalSeconds=2 \
  --data-urlencode 'root.tut_params.Message=Changed from curl'
# Read the log (-s: no progress meter when the output goes to grep)
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/admin/systemlog.cgi" | grep -i tut_params
```

### Web page

1. Go to **Apps** and open the menu of **Tutorial Parameters**.
2. Choose **Settings**. The camera built this form from your `paramConfig`; you didn't write any HTML.

   ![The Settings dialog for Tutorial Parameters with Enabled, Interval seconds and Message](images/settings.webp)

3. Change **Message** and **Interval seconds**, and save.
4. Open the **App log** from the same menu.
<!-- /tabs -->

After you start the app and make the two changes (with the `set` commands or in the web page), the log shows the startup line, then a `changed to` line and a `Settings` line for each change:

```text
tut_params[3325491]: Settings: Enabled=yes IntervalSeconds=10 Message='Hello from parameters'
tut_params[3325491]: root.Tut_params.IntervalSeconds changed to '2'
tut_params[3325491]: Settings: Enabled=yes IntervalSeconds=2 Message='Hello from parameters'
tut_params[3325491]: root.Tut_params.Message changed to 'Changed from cam.sh'
tut_params[3325491]: Settings: Enabled=yes IntervalSeconds=2 Message='Changed from cam.sh'
tut_params[3325491]: Changed from cam.sh
tut_params[3325491]: Changed from cam.sh
```

Each change arrives on its own and is applied at once, without restarting: the process ID stays the same.

> [!NOTE]
> Look at the full parameter name: **`root.Tut_params.Message`**. The Axis device keeps every app's settings in a group named after the `appName`, and it capitalizes the first letter. When you read or write a parameter from outside the app, use that full name; `param.cgi` accepts it in any case.

## How the code works

Open [`app/main.c`](app/main.c). It has four parts.

### 1. Open the parameters

```c
app.params = ax_parameter_new(APP_NAME, &error);
```

Passing the app's own name lets you use short names like `"Message"` instead of the full `root.Tut_params.Message`.

The app's `get_param()` calls `ax_parameter_get` and returns the value. The app does this once for each setting, when it starts, and keeps the values in a **hash table**, a table of names and values:

```c
g_hash_table_replace(app.settings, g_strdup(names[i]), get_param(&app, names[i]));
```

The table owns its strings: it frees an old value when a new one takes its place. `get_setting()` looks a value up. It is always a **string**, which you convert yourself:

```c
app->interval = CLAMP(atoi(get_setting(app, "IntervalSeconds")), 1, 3600);
```

`CLAMP` keeps the number in a safe range even if someone bypasses the limits.

### 2. Run things on a timer with a main loop

Instead of a `while` loop with `sleep`, the app hands control to a **GLib main loop**:

```c
GMainLoop* loop = g_main_loop_new(NULL, FALSE);
g_main_loop_run(loop);
```

The loop waits, and calls your functions when something happens: a timer fires, a setting changes, a network request arrives, a signal asks the app to stop. The timer is one line:

```c
app->timer = g_timeout_add_seconds(app->interval, on_tick, app);
```

`on_tick` runs every `interval` seconds for as long as it returns `G_SOURCE_CONTINUE`. To change the interval, the app removes the old timer with `g_source_remove` and adds a new one.

Almost every ACAP is built this way: set things up, register callbacks, run the main loop. Lessons 3 and 4 add events and a web server to the same loop.

### 3. React to changes

```c
ax_parameter_register_callback(app.params, "Message", on_param_changed, &app, &error);
```

The Axis device calls `on_param_changed` whenever `Message` changes. There's one important rule:

> [!WARNING]
> **Never call `ax_parameter_*` functions from inside the callback.** The callback runs while axparameter is delivering the change, and calling back into the library from there deadlocks the app. You don't need to: the callback gets the new value. Keep it, and schedule your work on the main loop with `g_timeout_add`:

```c
static void on_param_changed(const gchar* name, const gchar* value, gpointer user_data) {
    syslog(LOG_INFO, "%s changed to '%s'", name, value);   // the "changed to" log lines
    App* app = user_data;
    const char* dot = strrchr(name, '.');
    g_hash_table_replace(app->settings, g_strdup(dot ? dot + 1 : name),
                         g_strdup(value ? value : ""));
    if (g_atomic_int_compare_and_exchange(&app->apply_pending, 0, 1)) {
        g_timeout_add(300, apply_settings, app);
    }
}
```

The name comes in full, as `root.Tut_params.Message`. `strrchr` finds the last dot, so `dot + 1` is the short name, `Message`.

`g_timeout_add(300, apply_settings, app)` calls `apply_settings` on the main loop 300 milliseconds later. It repeats until the function returns `G_SOURCE_REMOVE`, and `apply_settings` does, so it runs once.

When several settings change at once, which happens when you save the web form, the camera reports them one at a time and waits for each callback to return. The 300 milliseconds give it time to report them all.

`apply_settings` uses the kept values and doesn't call `ax_parameter_get` again. If the camera were just reporting one more change, it would wait for the app while the app waits for the camera, and both would stand still for 20 seconds.

The `apply_pending` flag makes sure the app then applies them once instead of three times. `g_atomic_int_compare_and_exchange(&app->apply_pending, 0, 1)` checks if the flag is 0 and, if so, sets it to 1 and returns `TRUE`. Otherwise it changes nothing and returns `FALSE`. So only the first callback schedules the work. `apply_settings` sets the flag back to 0.

### 4. Where the values live, and who can see them

The Axis device keeps the values, not your app, so they outlast the app's process:

| You do this | The values |
| --- | --- |
| Restart the app or the camera | Are kept |
| Install a newer version of the app, or the same one again | Are kept |
| Uninstall the app | Are deleted; the next install starts from the defaults in the manifest |

The device's user accounts decide who can see them, through `param.cgi` and the web page:

| Account | Can read the settings | Can change them |
| --- | --- | --- |
| Viewer | No | No |
| Operator | Yes | No |
| Administrator | Yes | Yes |

So an operator account can read every value your app stores. Keep that in mind before you put a password or an API key in a parameter.

### 5. Things the app itself wants to remember

The manifest is the place for settings that people change. Sometimes the app has something of its own to keep, such as a counter. It isn't in this lesson's app, but you can add either of these two ways in a few lines.

**A parameter the app makes itself.** `ax_parameter_add()` adds one while the app runs:

```c
// Count how often the app has started, in a setting the app makes itself.
static void count_start(App* app) {
    GError* error = NULL;
    if (!ax_parameter_add(app->params, "Starts", "0", "hidden:int", &error)) {
        // Normal from the second start on: the setting is already there.
        syslog(LOG_INFO, "%s", error->message);
        g_clear_error(&error);
    }
    gchar* value = get_param(app, "Starts");
    gchar* next  = g_strdup_printf("%d", atoi(value) + 1);
    if (!ax_parameter_set(app->params, "Starts", next, TRUE, &error)) {
        syslog(LOG_WARNING, "Could not store Starts: %s", error->message);
        g_clear_error(&error);
    }
    syslog(LOG_INFO, "Start number %s", next);
    g_free(value);
    g_free(next);
}
```

Call `count_start(&app)` in `main()`, before `apply_settings(&app)`. The arguments of `ax_parameter_add()` are the name, the first value and the type, written as in the manifest. `hidden:` in front of the type leaves the setting out of the app's settings form. The call fails if the parameter exists, so that isn't an error here: it's how every start but the first goes. `ax_parameter_set()` stores the new value; `TRUE` means at once.

`ax_parameter_remove(app->params, "Starts", &error)` takes a parameter away again, for example one that an older version of your app made and the new one doesn't use.

**A file.** Each app has its own folder on the camera, `localdata`, where it may write. Use it for anything longer than a short value:

```c
#define NOTE_FILE "/usr/local/packages/" APP_NAME "/localdata/note.txt"

static void read_and_write_note(void) {
    GError* error = NULL;
    gchar* text   = NULL;
    if (g_file_get_contents(NOTE_FILE, &text, NULL, &error)) {
        syslog(LOG_INFO, "The note says: %s", text);
        g_free(text);
    } else {
        syslog(LOG_INFO, "%s", error->message);
        g_clear_error(&error);
    }
    if (!g_file_set_contents(NOTE_FILE, "Written at an earlier start", -1, &error)) {
        syslog(LOG_WARNING, "%s", error->message);
        g_clear_error(&error);
    }
}
```

With both added, this is the log of the first start, and of a start later on:

```text
tut_params[870525]: Start number 1
tut_params[870525]: Failed to open file “/usr/local/packages/tut_params/localdata/note.txt”: No such file or directory
tut_params[870525]: Settings: Enabled=yes IntervalSeconds=10 Message='Hello from parameters'
```

```text
tut_params[871506]: The parameter is already added: Starts
tut_params[871506]: Start number 2
tut_params[871506]: The note says: Written at an earlier start
tut_params[871506]: Settings: Enabled=yes IntervalSeconds=10 Message='Hello from parameters'
```

Both last as long as the values in the table above: they are kept when the app restarts or a new version is installed, and deleted when the app is uninstalled. Don't write either of them every second: they are stored in the device's flash memory, which wears out.

## Try it yourself

1. **Add a setting.** Add `{ "name": "Prefix", "default": "[tut]", "type": "string" }` to the manifest and log it in front of the message. Add it to the list of names in `main()` too, so the app reads and watches it. Reinstall and change it from the web page.
2. **Use an enum.** Change `Enabled` to `"type": "enum:off|Off,quiet|Every minute,on|At the interval"` and make the app behave differently for each choice. Each choice is `value|Label`, as explained in *The idea*, and the app reads the value. What does the web form look like now?
3. **Change a default.** Change `Message` on the camera, then change its `default` in the manifest, raise the version and install the new package. Which value does the app use now, yours or the new default? And a setting you add in the new version?

## Build it yourself

Would you rather write the code than read it? The `exercise` folder is this lesson's app with the important pieces taken out, and a `TODO` comment where each one was. Fill them in, with *How the code works* above as your guide, then build and install it as before:

```sh
cd ~/acap/Axis_ACAP_Tutorials/lessons/02-parameters/exercise
./build.sh
```

<!-- exercise-steps -->

1. `app/manifest.json`: Declare a third setting, IntervalSeconds: a whole number from 1 to 3600, 10 by default. Add it after Message in paramConfig.

   <details><summary>Hint</summary>

   Copy the Message line and change it. The type for a whole number with limits is like `int:min=1;max=3600`. Mind the comma between entries: JSON allows none after the last one.

   </details>

2. `app/Makefile`: Add axparameter to the libraries the app uses.

   <details><summary>Hint</summary>

   PKGS lists the pkg-config names of the libraries; the parameter library's is `axparameter`.

   </details>

3. `app/main.c`: Open the app's parameters with ax_parameter_new(APP_NAME, &error) into app.params. If it fails, log the error and return EXIT_FAILURE.

   <details><summary>Hint</summary>

   ax_parameter_new() returns NULL when it fails, and fills in error. Check it like any call that can fail: log error->message, then return EXIT_FAILURE, which ends the app.

   </details>

4. `app/main.c`: Read the setting called name with ax_parameter_get() and return its value. If that fails, log a warning, free the error and return g_strdup("").

   <details><summary>Hint</summary>

   ax_parameter_get() returns FALSE on failure; on success value holds a new string that the caller frees. Use name in the warning, so the log says which setting failed.

   </details>

5. `app/main.c`: Call ax_parameter_register_callback() for Enabled, Message and IntervalSeconds, so on_param_changed runs when one changes. Then keep the first value of each in app.settings, with get_param().

   <details><summary>Hint</summary>

   Keep the three names in an array and loop over it with G_N_ELEMENTS(). Pass &app as the user data, so on_param_changed gets it back. on_param_changed() shows how to keep a value: g_hash_table_replace() with a copy of the name.

   </details>

6. `app/main.c`: Run apply_settings() on the main loop 300 ms from now with g_timeout_add(), only once even if several settings change: use the apply_pending flag.

   <details><summary>Hint</summary>

   g_atomic_int_compare_and_exchange(&app->apply_pending, 0, 1) is TRUE only for the first change; apply_settings() sets the flag back to 0.

   </details>

<!-- /exercise-steps -->

TODO 2 is in the Makefile: until it's done, the build ends with `undefined reference to 'ax_parameter_free'`. The header is found, but the library isn't linked: the error you'd get in your own app if you forgot it. Stuck? Open a step's hint above, or run `./check.sh` in the `exercise` folder: it shows only the lines where your files differ from the lesson's. The finished code is in [`app/`](app/).

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Lesson 6](../06-ai/README.md) sets up VS Code with GitHub Copilot for these lessons and shows how to review what it does; if you haven't done it yet, come back to this section afterwards. The prompts work in other AI assistants too. Try the *Change it* exercise below yourself first, then with the assistant, and compare.

**Understand it.** In **Ask** mode:

```text
Explain how lessons/02-parameters/app/main.c reacts when a setting changes, step by step, from the moment I change it on the camera until the app uses the new value. Name the functions involved.
```

**Change it.** This is exercise 1 from *Try it yourself*, the one [lesson 6](../06-ai/README.md#6-change-an-app-together) walks through in detail. In **Agent** mode:

```text
In lessons/02-parameters, add a new string setting called Prefix, with the default "[tut]". Log it in front of the message, and react when it changes, the same way the other settings do. Then build the lesson with ./build.sh and fix any errors.
```

**Check its work** before you keep it:

- A new setting needs three things: an entry in the manifest's `paramConfig`, its use in `apply_settings()`, and its name in the list of settings the app reads and watches. Without the last one, the app never gets its value.
- The old value is freed with `g_free()` before the new one is stored, and once more when the app stops.

**When it goes wrong**, paste the exact lines, not a description of them:

```text
I changed Prefix with cam.sh set, but the log still shows the old prefix:
<paste the log lines>
```

> [!NOTE]
> **What we saw.** Copilot added all three parts and the app logged `[AI] Hello from parameters` a few seconds after `cam.sh set tut_params Prefix '[AI]'`.

## If something goes wrong

<details>
<summary>The app freezes after a setting changes</summary>

The callback probably calls `ax_parameter_get` or another `ax_parameter_*` function directly. Move that work into a function scheduled with `g_timeout_add`, as above. If a setting change takes about 20 seconds to answer, the app read the settings while the camera was still reporting changes: use the value the callback gets, as this app does, and call `ax_parameter_get` only when the app starts.

</details>

<details>
<summary><code>cam.sh set</code> takes a long time</summary>

Saving a parameter can take a few seconds on a busy Axis device. The callback fires as soon as the camera has stored the value.

</details>

<details>
<summary>A setting with a line break breaks the next install</summary>

AXIS OS lets you *store* a line break in a parameter, but can't read it back when the app is reinstalled, so the upgrade fails. If your app saves user text into a parameter (lesson 4 does), strip line breaks first.

</details>

## Axis's examples

Axis's own example code for the same thing, to compare with:

- [`axparameter`](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/axparameter): settings, and reacting when they change.

## Next

Your app can be configured. In [lesson 3](../03-events/README.md) it learns to **tell the Axis device** when something happens, so its built-in rules can react.
