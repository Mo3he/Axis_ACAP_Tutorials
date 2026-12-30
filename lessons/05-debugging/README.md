---
title: Debugging
summary: Learn to read an app's log like a detective. Switch on real bugs (a crash, an error exit, a hang), see what each looks like, and track them down.
time: 45 to 90 minutes
needs: Lesson 2
code: yes
---

# Lesson 5: Debugging

## What you'll learn

- How to read the app log, including what the **system** says about your app
- What the **log levels** are, and how to add a "verbose" mode that shows extra detail on demand
- What the three ways an app fails (crash, error exit and hang) look like, and the **signature** each leaves in the log
- How `runMode: respawn` affects a crashing app, and why a crash loop is easy to miss
- Where to go for step-by-step debugging with gdb

## The idea

Your app runs on a device with no screen and no debugger attached. Most of the time, **the log is all you have**. The good news: when you know what to look for, the log tells you a lot more than your own `syslog` lines. The kernel and **systemd**, the service manager that starts and stops apps, report every crash and restart.

This lesson's app has a setting called **Bug** that switches on a real bug. You'll switch each one on, read what happens, and learn to recognize it.

![Several writers fill the camera's system log. 1. Your app, tut_debug, writes its own lines with syslog; setlogmask decides what it sends, and the camera leaves LOG_DEBUG lines out. 2. When the app crashes or exits, the kernel, systemd (sdktut_debug.service) and dbg-cgi (Core dump ID) report it, and with runMode respawn systemd restarts the app. 3. cam.sh logs or follow reads the system log with systemlog.cgi and keeps the lines about the app.](images/how-it-works.webp)

## Build, install and run

If you opened a new terminal, load `camera.env` first. Then move to this lesson's folder, and build, install and start the app.

The last command, `cam.sh follow`, keeps running and prints new log lines, so it holds the terminal. Keep it running, and change settings from a second terminal. Run `. ~/acap/Axis_ACAP_Tutorials/camera.env` there too.

<!-- tabs:install -->
### cam.sh

```sh
cd ~/acap/Axis_ACAP_Tutorials/lessons/05-debugging
./build.sh
cam.sh install build/Tutorial_Debugging_1_0_1_aarch64.eap
cam.sh start tut_debug
cam.sh follow tut_debug
```

### curl

```sh
cd ~/acap/Axis_ACAP_Tutorials/lessons/05-debugging
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/Tutorial_Debugging_1_0_1_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=tut_debug"
# cam.sh follow repeats this every 2 seconds and prints only new lines
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/admin/systemlog.cgi" | grep -i -E 'tut_debug|Core dump ID'
```
<!-- /tabs -->

## What you should see

The app logs this:

```text
tut_debug[3096357]: Started (pid 3096357)
tut_debug[3096357]: Heartbeat 1: inside is 21 C
tut_debug[3096357]: Heartbeat 2: outside is 4 C
```

> [!TIP]
> `cam.sh logs` shows **every** log line that mentions your app, not just the ones it wrote itself. That's on purpose: the most useful lines in this lesson come from the kernel and systemd.

## Log levels and a verbose mode

The app writes a `LOG_DEBUG` "tick" line every 3 seconds, but you haven't seen any: its code drops messages below `LOG_INFO` unless the **Verbose** setting is on. Turn it on:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh set tut_debug Verbose yes
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.tut_debug.Verbose=yes
```
<!-- /tabs -->

The app now sends the tick lines, but the system log of the Axis device still doesn't show them: AXIS OS keeps debug-level messages out of the system log, whatever the app sends. You only see the heartbeats:

```text
tut_debug[3096357]: root.Tut_debug.Verbose changed to 'yes'
tut_debug[3096357]: Heartbeat 7: inside is 21 C
```

That is how log levels work in practice: the app decides what it sends, and the system decides what it keeps. Keep the detail you want to see on an Axis device at `LOG_INFO` or above, and use `LOG_DEBUG` for detail you only need while developing.

The code uses `setlogmask` to drop messages below a chosen level before they're sent:

```c
setlogmask(g_strcmp0(verbose, "yes") == 0 ? LOG_UPTO(LOG_DEBUG) : LOG_UPTO(LOG_INFO));
```

Use the levels consistently and the log stays readable:

| Level | Use it for |
| --- | --- |
| `LOG_ERR` | Something failed and the app can't do its job |
| `LOG_WARNING` | Something is wrong, but the app carries on |
| `LOG_INFO` | Important, normal events: started, connected, settings changed |
| `LOG_DEBUG` | Detail you only want while developing (the system log of the device leaves it out) |

Switch Verbose off again before you continue:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh set tut_debug Verbose no
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.tut_debug.Verbose=no
```
<!-- /tabs -->

## Bug 1: the crash

<!-- tabs:install -->
### cam.sh

```sh
cam.sh set tut_debug Bug crash
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.tut_debug.Bug=crash
```
<!-- /tabs -->

The log shows this:

```text
tut_debug[3090731]: root.Tut_debug.Bug changed to 'crash'
tut_debug[3090731]: Looking up the 'garage' sensor...
kernel: tut_debug: tut_debug: potentially unexpected fatal signal 11.
dbg-cgi[1560]: Core dump ID: Axis-P3288_1796196897_3090731.core
systemd[1]: sdktut_debug.service: Main process exited, code=dumped, status=11/SEGV
systemd[1]: sdktut_debug.service: Failed with result 'core-dump'.
systemd[1]: sdktut_debug.service: Scheduled restart job, restart counter is at 6.
tut_debug[3090758]: Started (pid 3090758)
tut_debug[3090758]: Looking up the 'garage' sensor...
kernel: tut_debug: tut_debug: potentially unexpected fatal signal 11.
```

How to read it:

- **`fatal signal 11`** and **`status=11/SEGV`**: a *segmentation fault*. The program touched memory it doesn't own, almost always a `NULL` pointer or a pointer to freed memory.
- **`Core dump ID`**: the Axis device saved a snapshot of the crashed program (a *core dump*). Axis support can use it.
- **`Scheduled restart job, restart counter is at 6`**: because the app uses `runMode: respawn`, systemd restarts it. It crashes again, and again. This is a **crash loop**. The counter goes up by one with every crash, so yours shows however many crashes it has seen so far.
- **The process ID changes** every time (`3090731`, `3090758`, ...). In a healthy app it stays the same.

> [!WARNING]
> **A crash loop can look like a working app.** The Apps page may still show **Running**, because the app is restarted within a second. If something seems off, check the log for a climbing restart counter or a changing process ID.

### Find the line

The last line the app logged before crashing was `Looking up the 'garage' sensor...`. That narrows it down to the code right after it:

```c
syslog(LOG_INFO, "Looking up the 'garage' sensor...");
Sensor* sensor = find_sensor("garage");
syslog(LOG_INFO, "Garage is %d C", sensor->celsius);
```

`find_sensor` returns `NULL` for a sensor it doesn't know, and the next line reads `sensor->celsius` through it. **Fix:** check the result before using it.

```c
Sensor* sensor = find_sensor("garage");
if (!sensor) {
    syslog(LOG_WARNING, "No sensor called 'garage'");
} else {
    syslog(LOG_INFO, "Garage is %d C", sensor->celsius);
}
```

This is the most common way to find a bug on a device: **log before and after the risky part, then read where the log stops.**

## Bug 2: the error exit

<!-- tabs:install -->
### cam.sh

```sh
cam.sh set tut_debug Bug exit
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.tut_debug.Bug=exit
```
<!-- /tabs -->

The log shows this (these lines are from a different run than the crash above, so the restart counter differs):

```text
tut_debug[3092917]: Could not open /does/not/exist.conf, giving up
systemd[1]: sdktut_debug.service: Main process exited, code=exited, status=1/FAILURE
systemd[1]: sdktut_debug.service: Failed with result 'exit-code'.
systemd[1]: sdktut_debug.service: Scheduled restart job, restart counter is at 14.
```

`code=exited, status=1/FAILURE` means the app ended *on purpose* by returning or calling `exit()` with a non-zero code. Unlike a crash, the app had a chance to say why, so the line just before it is the answer. **Always log the reason before exiting with an error.**

## Bug 3: the hang

<!-- tabs:install -->
### cam.sh

```sh
cam.sh set tut_debug Bug stuck
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.tut_debug.Bug=stuck
```
<!-- /tabs -->

```text
tut_debug[3093412]: Entering a loop that never ends...
```

Then nothing. No crash, no restart. The Apps page still says **Running**. Now try to change a setting. This time the command takes about 20 seconds to answer: that wait is the first symptom.

<!-- tabs:install -->
### cam.sh

```sh
cam.sh set tut_debug Bug none
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.tut_debug.Bug=none
```
<!-- /tabs -->

```text
parhand[644]: Could not send dbus message: ... com.axis.Param.ChangeNotification
  string:'root.Tut_debug.Bug' string:'none' : Did not receive a reply.
```

That's the clue. The device's parameter service tried to tell the app about the change and got no answer, because the app's **main loop is stuck** and can't process anything: not timers, not settings, not web requests, not even the request to stop.

Restart it:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh restart tut_debug
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=restart&package=tut_debug"
```
<!-- /tabs -->

It takes **20 to 40 seconds**. systemd first asks the app to stop (SIGTERM, a polite request to stop), waits, and only then forces it (SIGKILL, which the app can't ignore), because a stuck app can't react to the polite request.

How hangs happen in real apps:

- A loop whose exit condition is never met
- A blocking call (a network read, a file on a missing share) without a timeout
- Calling `ax_parameter_*` from inside a parameter callback (the deadlock from [lesson 2](../02-parameters/README.md))
- Reading a setting with `ax_parameter_get` on a timer. If the setting changes at that moment, the device waits for your app and your app waits for the device, for 20 seconds. Read settings once at the start and let the parameter callback update your own variable, as this app does with `bug`.
- Doing heavy work inside a main loop callback. Even if it finishes eventually, everything else waits.

> [!TIP]
> A regular heartbeat line at `LOG_INFO`, like this app's, makes hangs obvious: when the heartbeats stop, the main loop is stuck.

Set the bug back to normal before you leave:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh set tut_debug Bug none
cam.sh restart tut_debug
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.tut_debug.Bug=none
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=restart&package=tut_debug"
```
<!-- /tabs -->

## Going further: gdb

When the log isn't enough, you can attach a debugger to the app **on the camera** and step through the code line by line. This needs:

- **SSH as your app's user.** On AXIS OS 13, Developer Mode (see [lesson 0](../00-setup/README.md#axis-os-13-and-newer-turn-on-developer-mode)) creates an SSH account for each of your apps, named `acap-<appName>`, for example `acap-tut_debug`. Under **System -> Accounts -> SSH accounts**, switch on **Enable SSH**, then give that account a password. On AXIS OS 12, app SSH accounts need Axis's `axis-unlock-acap-devmode` certificate instead; see Axis's [device setup guide for ACAP 12](https://developer.axis.com/acap/12/get-started/set-up-developer-environment/set-up-device-advanced/).
- A `gdbserver` built for the camera, running next to your app, and gdb on your computer.

The official [remote debug example](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/remote-debug-example) walks through it step by step, including how to build `gdbserver` and connect from VS Code. This lesson's `Makefile` already builds with `-g`, so gdb can show source lines.

## Try it yourself

1. **Fix bug 1** as shown above, rebuild and check that `Bug crash` now logs a warning instead of crashing.
2. **Make the hang visible.** Add a timer that logs a `LOG_WARNING` if no tick has happened for 10 seconds. Does it work? (Hint: think about which thread runs that timer.)
3. **Crash on purpose, differently.** Add a fourth bug that writes past the end of an array: `char name[4]; strcpy(name, "garage");`. Does it always crash? What does that tell you about memory bugs?

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Lesson 6](../06-ai/README.md) sets up VS Code with GitHub Copilot for these lessons and shows how to review what it does; if you haven't done it yet, come back to this section afterwards. The prompts work in other AI assistants too. Try the *Change it* exercise below yourself first, then with the assistant, and compare.

**Understand it.** In **Ask** mode:

```text
Here is the log of lessons/05-debugging after I set Bug to crash. What happened, and in which function? How would I find the exact line?
<paste the log lines>
```

**Change it.** This is exercise 1 from *Try it yourself*. In **Agent** mode:

```text
In lessons/05-debugging, fix bug 1, the crash, so that the app logs a warning instead of crashing. Explain what caused it. Then build the lesson with ./build.sh and fix any errors.
```

**Check its work** before you keep it:

- Compare the fix with the one in this lesson. The cause is that `find_sensor()` returns `NULL` for an unknown name, and the code reads `->celsius` through it.
- The assistant may also remove the comments that mark the bug on purpose. Fine in your own copy; keep them if others use the lesson.

**When it goes wrong**, paste the exact lines, not a description of them:

```text
With the fix, setting Bug to crash still logs this:
<paste the log lines>
```

> [!NOTE]
> **What we saw.** Copilot's fix worked: `cam.sh set tut_debug Bug crash` then logged `No sensor called 'garage'` every few seconds instead of a crash.

## If something goes wrong

<details>
<summary><code>cam.sh set</code> hangs for a long time</summary>

That happens when the app is stuck (bug 3): the camera waits for the app to answer before giving up. Restart the app.

</details>

<details>
<summary>The log shows <code>Last message '...' repeated 1 times, suppressed by syslog-ng</code></summary>

The system log merges identical lines that arrive in a burst. It's harmless, but it means a line may appear fewer times than your app logged it.

</details>

## Axis's examples

Axis's own example code for the same thing, to compare with:

- [`remote-debug-example`](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/remote-debug-example): debugging an app on the camera with gdb.

## Next

You can build, configure, connect and debug an ACAP. In [lesson 6](../06-ai/README.md) you set up VS Code with an AI assistant that helps you write and fix apps like these. Or skip it, **pick a track**, and build something real: [computer vision](https://axis.mohome.net/Axis_ACAP_Tutorial_CV/), [OpenCV](https://axis.mohome.net/Axis_ACAP_Tutorial_OpenCV/), [overlays](https://axis.mohome.net/Axis_ACAP_Tutorial_Overlays/), [IoT and integrations](https://axis.mohome.net/Axis_ACAP_Tutorial_IoT/), [inputs and outputs](https://axis.mohome.net/Axis_ACAP_Tutorial_IO/) or [industrial](https://axis.mohome.net/Axis_ACAP_Tutorial_Industrial/).
