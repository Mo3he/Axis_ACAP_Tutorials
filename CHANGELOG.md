# Changelog

## Unreleased

- Lesson 5: the app read its `Bug` setting every 3 seconds. A change at that same moment made the camera and the app wait for each other for 20 seconds, and the line "Bug changed to" was missing from the log. The app now keeps the setting in a variable, which the callback updates; the lesson names this cause of a hang.
- Lessons 2 and 3 (Parameters 1.0.2, Events 1.0.2) and their exercises: changing settings shortly after each other could make the app, and the request that changed them, stand still for 20 seconds or more. The app asked the camera for its settings while the camera was sending it the next change. It now keeps the values the camera sends.
- Lessons 2 and 3 say what to do when a setting changed right after a start doesn't reach the app: restart it.
- Lesson 3 (Events 1.0.2) and its exercise: the app stops about 4 seconds sooner. It no longer undeclares its events at stop, which waits 2 seconds for each one.
- Solution builder: the last "off" of a state now arrives when the app stops, so a camera rule no longer stays on after the app is gone. The app also stops 2 seconds sooner for each event.
- Solution builder: camera rules work with every state. AXIS OS refuses a rule on an event with more than one data field, so a state with details (such as the color seen) is now two events: **Color matches** (topic `ColorMatchRule`, `active` only) for rules, and **Color matches: details** (topic `ColorMatch`, sent as before) for MQTT and other apps.
- New tracks on the start page: **Storage and recordings** and **Web apps**, three lessons each.
- Solution builder: two new parts from the Industrial track, **PLC tags over EtherNet/IP** (named tags from a ControlLogix) and **OPC UA client**, with two ready-made ideas that show the values on the video. When a value can't be read any more, the panel shows `--`, never the last number.
- Solution builder: new part **Objects from the camera's analytics**: people and vehicles from AXIS Scene Metadata, through Device Data Hub, without a neural network in the app. It needs AXIS OS 12.11.147; an app with it is built with SDK 12.11.1. New idea: a people counter with it.
- Solution builder: new part **Counts from AXIS Object Analytics**: how many people or objects are in an area, how many crossed a line, or in minus out for a room with one door. The number comes from the camera's own app, so your app needs no neural network. When the count can't be trusted, it shows `--` and turns a state on. A scenario's number can also be negative, or above 1000. New idea: the count on the video and over MQTT.
- Solution builder: two parts can't be set to the same I/O port any more, and the camera list has the AXIS Q1961-TE.
- Solution builder: the Modbus client reads up to three more values, 16 or 32 bits, whole or floating point.
- Solution builder: **Threshold** finds another reading at once when `Threshold_Signal` changes, also one that only reports changes.
- Solution builder: when the address of a PLC or server changes, the "unreachable" state is reported again with the new address.
- Solution builder, the parts that read a PLC or OPC UA server: after a change of settings, the video shows `--` until there is a new number, and a value always has its own name, also when the tags or nodes change places. The Modbus client's main value becomes `--` too when the PLC is away.
- Solution builder, PLC tags: a tag that has another type in the PLC than in `Enip_Tags` is reported, not shown as a wrong number. One tag the PLC refuses no longer makes the whole PLC "unreachable".
- Solution builder, OPC UA client: a server that disappears without a goodbye is noticed within about 15 seconds, also with a high `Opc_PublishMs`.
- Solution builder, **Watch camera events**: changing an event no longer blocks the app for a moment.
- Solution builder: large whole numbers are shown in full, such as 1234567, not as 1.23457e+06.
- Lesson 4 (Web UI 1.0.3): the app refuses a `POST` without the header `X-Tut-Action`, which its page sends, so that another website can't change something in the app with the login of an administrator. The lesson explains why, and the `curl` examples send the header.
- Lesson 2: how an app keeps something of its own, in a parameter it adds itself (`ax_parameter_add`, `ax_parameter_remove`) or in a file in `localdata`.
- Solution builder: open62541 updated from 1.5.10 to 1.5.11, as in the Industrial track.
- Lessons 2, 3 and 4: a new *Build it yourself* section and an `exercise` folder: the lesson's app with the important pieces taken out and a `TODO` comment in their place, including the manifest and Makefile lines. Made from the lesson by `tools/exercises.mjs`, so the two can't drift apart.
- Lesson 2: what happens to the settings on an upgrade, a reinstall and an uninstall, and which camera accounts can read and change them, checked on an AXIS P3288-LV with AXIS OS 13.0.
- Lesson 3: one event for several things of the same kind with a **source** field (two doors), with an exercise.
- The coming-soon Web apps track names FastCGI, CivetWeb and an Angular settings page; the Industrial track is OPC UA and Modbus (serial is in the backlog).
- Exercises: each step has a hint that opens on click, and each exercise has `check.sh`, which compares your files with the lesson's and shows only the lines that differ, without the TODO comments.
- The Industrial track is out: seven lessons on Modbus TCP and OPC UA, linked from the README and the site's track list.
- `BACKLOG.md` lists what's planned for later.
- Solution builder: six components from the Industrial track (Modbus server, Modbus client, event source, OPC UA server, OPC UA alarms, stack light reader) and seven ready-made ideas that use them, such as a temperature a PLC reads over Modbus and a gauge for a SCADA system over OPC UA.

## 1.0.2

- Lesson apps in this release: Hello 1.0.1, Parameters 1.0.1, Events 1.0.1, Web UI 1.0.2, Debugging 1.0.1. Lesson 1's exercise now bumps the version to 1.0.2.
- New **solution builder** (`/builder/`): pick components from the tracks and get a step-by-step guide that has you build the combined app yourself, in C++20, with each step's files and a device-tested reference solution. 24 components cover every lesson of the Foundations, OpenCV, Computer vision, Overlays and IoT tracks and the new Inputs and outputs track; 18 ready-made ideas. Parts that can't work together are greyed out, with the reason.
- The new **Inputs and outputs** track is listed with the others.
- The lesson apps declare AXIS OS 11.11 as their minimum (`compatibleOsVersions`), as the README already said; they declared 12.10.68. AXIS OS before 12.10 ignores the field.
- Lesson 5: the Verbose section says what really happens: the app sends its `LOG_DEBUG` tick lines, but AXIS OS keeps debug-level messages out of the system log, so only the heartbeats show. The hang tip now points at the heartbeat lines.
- Lessons 2 and 3: a setting change no longer takes 20 seconds or more to answer. The camera reports the changes of one save one at a time, and the apps read their settings while it was still reporting, which blocked both until a timeout. They now wait 300 ms (`g_timeout_add` instead of `g_idle_add`); lesson 2 explains why. Found by the device tests.

## Documentation updates, AXIS OS 11, December 2026

- The lessons now support AXIS OS 11.11 up to 13, tested on an AXIS P1467-LE (ARTPEC-8) with AXIS OS 11.11. The "what you need" lists and the tested cameras say so, and lesson 0's "allow unsigned apps" step covers AXIS OS 11.

## AI assistants, December 2026

- New lesson 6, *Code with an AI assistant*: set up VS Code with GitHub Copilot on Windows (WSL), Linux and macOS, give it the real SDK APIs, and change an app together, safely. With screenshots and a tested example.
- Every lesson ends with a new *Build it with AI* section: prompts to understand the app, change it (one of the *Try it yourself* exercises) and debug it, and what to check. Each *change* prompt was run with GitHub Copilot, built, and tested on a camera; the sections say what we saw, including the assistant's mistakes.
- New `AGENTS.md` tells AI assistants how the lessons build and run, where the real APIs are, and to keep changes small. `tools/sdk-headers.sh` copies the SDK's header files into `.sdk/` for code completion, and `.vscode/` has tasks to build, install, start and read the log.

## Documentation updates, final review, December 2026

- Lesson 1's manual build passes your vendor details, so it installs on AXIS OS 13; lesson 2 describes the settings callback accurately; lesson 5 points to all three tracks.
- `cam.sh logs` matches the app name in any case and keeps core dump IDs, so lesson 5's crash shows its `Core dump ID`; `cam.sh install` explains error codes 29 and 54.
- Long file names no longer widen pages on phones. Found by an independent review.

## 1.0.1

- Lesson 4's web UI app (1.0.1) no longer uses a GLib function that older GLib versions lack, so it also runs where the camera's GLib is older than the SDK's.
- The learning hub says which cameras the overlays track needs.

## Documentation updates, second review, December 2026

- Fixed for all AXIS OS versions: an install for the wrong architecture fails with `Error: 5`, not `Error: 10` as `cam.sh` said, and the Developer Mode page is at `/local/developer_mode/index.html` (Developer Mode also runs on AXIS OS 12.11). `cam.sh install` now explains error codes 2, 5, 10, 27 and 53, and lesson 1 lists them.
- Tested on AXIS OS 13.0 (HTTPS only, Developer Mode): every lesson passes. Lesson 0 shows how to use HTTPS, which AXIS OS 13 requires by default, and warns that upgrading to AXIS OS 13 with unsigned apps is rolled back.
- Lesson 1 explains `runMode: never` correctly, and why the lessons use SDK 12.10.
- Every lesson's `cd` works from a new terminal.
- Smaller fixes from a second independent review.

## Documentation updates, December 2026

- Every `cam.sh` command has its `curl` request next to it, and `cam.sh` prints each request it sends; lesson 1 lists the VAPIX API behind every command.
- Lesson 0: the code lives in `~/acap`, `camera.env` works from any folder, the camera tool is set up before the steps that use it, and the AXIS OS versions the lessons are tested on are stated.
- `build.sh` says when Docker is installed but not running.
- Real, current logs in lessons 2, 3 and 5; clearer steps for rules, hangs, SSH and manual builds, after an independent review.

## 1.0.0

- Foundations lessons 0 to 5: setup (Windows, Linux and macOS with Docker or Podman, AXIS OS 13 Developer Mode), first app, parameters, events, web UI, debugging.
- Every lesson is a self-contained folder with its own `build.sh` (Docker or Podman); `VENDOR` and `VENDOR_ID` replace the placeholder vendor details.
- `tools/cam.sh` installs, controls and reads logs and settings of apps over VAPIX.
- Website generated from the lesson READMEs, with WebP screenshots captured by `tools/screenshots.mjs`.
