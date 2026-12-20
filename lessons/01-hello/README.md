---
title: Your first app
summary: Build a tiny app, install it on the camera, start it, and read what it says in the app log. It also lists the camera's AI devices.
time: 20 to 40 minutes
needs: Lesson 0
code: yes
---

# Lesson 1: Your first app

## What you'll learn

- What the four files every ACAP is made of, plus the two that build it, do
- How to build an app into an installable package (an `.eap` file)
- How to install, start and stop it, from the web page and from the command line
- How to read your app's log, the most important debugging tool you have

## The idea

An ACAP app is a program that runs inside an Axis device, next to the device's own software. It uses the device's services: the video, the AI accelerator, settings, events, the web server, the log. Each lesson and track teaches one or more of them. This lesson is the bottom of the picture: building on your computer and installing.

![Inside the Axis device, your app uses the device's services: video frames, the AI accelerator, overlays, parameters, the web server, the event system, the system log and the I/O ports. A browser shows your app's page through the web server, your app sends data to an MQTT broker for Home Assistant, sensors and lights are wired to the I/O ports, and your computer builds the app and installs it. Each part names the track or lesson that teaches it.](images/how-it-connects.webp)

### The files

Every lesson is one folder with one complete app in it. This is lesson 1:

```tree
lessons/01-hello/
├── README.md                             this page
├── build.sh                              builds the app (the same script in every lesson)
├── Dockerfile                            the build recipe build.sh uses
├── app/                                  the app: everything that ends up on the camera
│   ├── manifest.json                     name, version and settings of the app
│   ├── LICENSE                           the license the app is shipped under
│   ├── Makefile                          how to compile main.c
│   └── main.c                            the program
└── build/                                (built) output folder
    └── Tutorial_Hello_1_0_1_aarch64.eap  (built) the app package
```

You only edit what's in `app/`. Building hands that folder to the ACAP SDK, which compiles `main.c` and packs the program, the manifest and the license into one `.eap` package. `acap-build` refuses to build an app without a `LICENSE` file, so every app has one.

Because the folder is complete, it's also a template: to start your own app later, copy a lesson folder and change it.

| File | What it does |
| --- | --- |
| [`app/manifest.json`](app/manifest.json) | Describes the app to the camera: its name, version, who made it, how to run it, and which AXIS OS versions it supports. |
| [`app/main.c`](app/main.c) | The program itself, in C. |
| [`app/Makefile`](app/Makefile) | Tells the compiler how to turn `main.c` into a program, and which libraries to use. |
| [`app/LICENSE`](app/LICENSE) | The license the app is shipped under. It's packed into the `.eap`, and the camera shows it under the app's **Open-source license** menu. |
| [`Dockerfile`](Dockerfile) | The build recipe: start from the Axis SDK image, copy `app/` in, run `acap-build`. |
| [`build.sh`](build.sh) | Runs the build with Docker or Podman and copies the result into `build/`. |

### The manifest

This is the app's `manifest.json`:

```json
{
  "schemaVersion": "2.0.0",
  "acapPackageConf": {
    "setup": {
      "appName": "tut_hello",
      "friendlyName": "Tutorial Hello",
      "vendor": "Your name",
      "vendorId": "0000000000",
      "vendorUrl": "https://example.com",
      "version": "1.0.1",
      "runMode": "never",
      "compatibleOsVersions": [{ "min": "11.11", "max": "13" }]
    }
  }
}
```

- **`appName`** is the app's ID on the camera: no spaces, and it must match the program file the `Makefile` builds. You use it in commands, such as `cam.sh start tut_hello`, which sends `control.cgi?action=start&package=tut_hello`.
- **`friendlyName`** is what people see in the web interface.
- **`runMode`** decides what happens when the program ends. `never` means the camera never starts it by itself, not even after a reboot: it runs only when you start it, and isn't restarted when it ends. That suits this app: it prints a few lines and exits. Apps that should keep running use `respawn`, and the camera restarts them if they stop. You'll see that in lesson 2.
- **`compatibleOsVersions`** lists the AXIS OS versions the app may be installed on.
- **`vendor`**, **`vendorId`** and **`vendorUrl`** say who made the app. The lessons ship with placeholders, because the right values are yours, not the tutorial's. `build.sh` fills in `VENDOR` and `VENDOR_ID` from your `camera.env`. On AXIS OS 13 the `vendorId` must match your Developer Mode app (see [lesson 0](../00-setup/README.md#axis-os-13-and-newer-turn-on-developer-mode)). When you later have an app signed by Axis, the signing service checks that both `vendor` and `vendorId` match your Axis vendor account, so use the exact values from your account for both.

The whole path, from your folder to a line in the log:

![1. build.sh hands the app folder, with manifest.json, main.c, Makefile and LICENSE, to the ACAP SDK container in Docker or Podman, where acap-build compiles and packs it. 2. The result is build/Tutorial_Hello_1_0_1_aarch64.eap. 3. cam.sh install, curl or the Apps page uploads it to the camera. 4. Start the app tut_hello. 5. It writes lines with syslog to the camera's log, which cam.sh logs reads back.](images/how-it-works.webp)

## Build, install and run

You build the app, then install and start it on your device. The steps below show each part, with the commands that `build.sh` and `cam.sh` run for you.

### Build it

If you opened a new terminal, load `camera.env` first. Then go into the lesson folder and run its build script:

```sh
cd ~/acap/Axis_ACAP_Tutorials/lessons/01-hello
./build.sh
```

The first build downloads the ACAP SDK image (about 2 GB), so give it a few minutes. When it's done, you have a package:

```text
Package:
build/Tutorial_Hello_1_0_1_aarch64.eap
```

The file name is the `friendlyName` (spaces and dots become `_`), the `version` and the architecture. An `.eap` file is a compressed archive with your program, the manifest and the license, ready to install.

### What build.sh runs

`build.sh` only saves you typing. These are the two commands it runs, and you can run them yourself:

<!-- tabs:runtime -->
### Docker

```sh
docker build --platform linux/amd64 --tag tut-hello \
  --build-arg VENDOR="$VENDOR" --build-arg VENDOR_ID="$VENDOR_ID" .
rm -rf build
docker cp "$(docker create --platform linux/amd64 tut-hello)":/opt/app ./build
```

### Podman

```sh
podman build --platform linux/amd64 --tag tut-hello \
  --build-arg VENDOR="$VENDOR" --build-arg VENDOR_ID="$VENDOR_ID" .
rm -rf build
podman cp "$(podman create --platform linux/amd64 tut-hello)":/opt/app ./build
```
<!-- /tabs -->

1. **`build`** follows the `Dockerfile`: it starts the Axis SDK, copies `app/` in and runs `acap-build`. The result is a container *image* called `tut-hello`, with the finished app in its `/opt/app` folder.
2. **`rm`, `create` and `cp`** remove the old `build` folder (otherwise `cp` would put the new one *inside* it), make a container from the image, and copy `/opt/app` out to `./build` on your computer. The `.eap` is in there, next to the compiled program and some build files.

`--platform linux/amd64` is there because the SDK image only exists for Intel and AMD processors. On Apple silicon or other ARM computers, Docker and Podman run it through emulation.

The `--build-arg` options pass your vendor details from `camera.env` into the build. Without them the app keeps the placeholders, and AXIS OS 13 refuses to install it (`Error: 53`).

`build.sh` also passes the architecture (`--build-arg ARCH=armv7hf` for 32-bit devices), names the image after the lesson folder, and removes the temporary container afterwards. Run by hand, the container stays: `docker ps -a` (or `podman ps -a`) lists it, and `docker container prune` (or `podman container prune`) removes stopped ones.

### Install and run it

You can do this with `cam.sh`, with plain `curl`, or with the camera's web page. Try each once; after that, use whichever you like.

<!-- tabs:install -->
### cam.sh

```sh
cam.sh install build/Tutorial_Hello_1_0_1_aarch64.eap
cam.sh start tut_hello
cam.sh logs tut_hello
```

### curl

The same three steps, as the VAPIX requests `cam.sh` sends:

```sh
# Upload and install the package
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/Tutorial_Hello_1_0_1_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
# Start the app (use its appName)
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=tut_hello"
# Read the camera's log and keep the lines about the app (-s: no progress meter)
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/admin/systemlog.cgi" | grep -i tut_hello
```

Each answers `OK`, or an error such as `Error: 6`; the log request answers with the log itself. Use `https://` if your camera only accepts HTTPS (add `-k` for its self-signed certificate).

### Web page

1. Open the camera's web page and go to **Apps**.
2. Click **Add app**, pick `build/Tutorial_Hello_1_0_1_aarch64.eap` in the lesson folder and click **Install**.
3. Find **Tutorial Hello** in the list and switch it on to start it.

   ![The Tutorial Hello app in the Apps list, with its on/off switch and menu button](images/app-card.webp)

   The warning triangle next to the name means the app is **unsigned**. That's expected for apps you build yourself.

4. Open the app's menu (the three dots) and choose **App log**. The log opens in a new browser tab.

   ![The app menu with Open-source license, App log and Delete](images/app-menu.webp)
<!-- /tabs -->

### What cam.sh runs

`cam.sh` prints each request before running it, so you can watch it work:

```text
$ cam.sh start tut_hello
$ curl -sS --fail --anyauth -u 'root:****' 'http://192.168.0.90/axis-cgi/applications/control.cgi?action=start&package=tut_hello'
start tut_hello: OK
```

`--anyauth` lets `curl` use whichever login method the camera asks for (Digest or Basic), `-sS` hides the progress bar but shows errors, and `--fail` makes `curl` report HTTP errors. Every command maps to one VAPIX API:

| cam.sh command | VAPIX request |
| --- | --- |
| `info` | `GET /axis-cgi/param.cgi?action=list&group=Brand.ProdFullName,...` |
| `list` | `GET /axis-cgi/applications/list.cgi` |
| `install <file>` | `POST /axis-cgi/applications/upload.cgi` with the file as form field `packfil` |
| `start`, `stop`, `restart`, `remove <app>` | `GET /axis-cgi/applications/control.cgi?action=<command>&package=<app>` |
| `logs <app>`, `follow <app>` | `GET /axis-cgi/admin/systemlog.cgi`, then keep the lines that mention the app, in upper or lower case, and core dump IDs (`follow` repeats every 2 seconds) |
| `params <app>` | `GET /axis-cgi/param.cgi?action=list&group=root.<app>` |
| `set <app> <name> <value>` | `GET /axis-cgi/param.cgi?action=update&root.<app>.<name>=<value>` |
| `allow-unsigned` | `GET /axis-cgi/applications/config.cgi?action=set&name=AllowUnsigned&value=true` |
| `devmode-info` | the serial number from `param.cgi`, and `POST /axis-cgi/oak.cgi` with `{"apiVersion":"1.0","method":"getOAK"}` |

The [VAPIX documentation](https://developer.axis.com/vapix/) describes these and many more. Set `CAM_QUIET=1` to hide the requests.

## What you should see

The app logs this:

```text
tut_hello[260959]: Hello from your first ACAP!
tut_hello[260959]: This camera has 7 larod devices:
tut_hello[260959]:   cpu-tflite
tut_hello[260959]:   axis-ace-proc
tut_hello[260959]:   cpu-proc
tut_hello[260959]:   axis-a8-dlpu-tflite
tut_hello[260959]:   axis-a8-dlpu-native
tut_hello[260959]:   axis-a8-dlpu-proc
tut_hello[260959]:   axis-a8-gpu-proc
tut_hello[260959]: Done. Next: lesson 2 adds settings.
```

The number in brackets is the process ID; yours will differ.

In the real log, each line also starts with the date, time, the device's name and the log level; these pages leave them out to keep the lines short.

`cam.sh logs` also shows what the system says about your app, such as `acapctl` installing and starting it, and `systemd` noting that it finished. You can ignore those lines for now; [lesson 5](../05-debugging/README.md) shows how useful they are.

The device list depends on your camera. On our camera, `axis-a8-dlpu-tflite` is the AI accelerator (DLPU, deep learning processing unit). On a camera with an ARTPEC-9 chip, the list has `a9-dlpu-tflite` instead, and every camera has `cpu-tflite`, which runs models on the main processor.

Because `runMode` is `never`, the app stops by itself after printing. That's expected.

## How the build works

The [`Dockerfile`](Dockerfile) is short. Leaving out the vendor details, it does three things:

```dockerfile
FROM docker.io/axisecp/acap-native-sdk:$SDK_VERSION-$ARCH-ubuntu$UBUNTU_VERSION
WORKDIR /opt/app
COPY app/ ./
RUN . /opt/axis/acapsdk/environment-setup* && acap-build .
```

1. Start from the official SDK image for the target architecture (`aarch64` or `armv7hf`).
2. Copy the `app/` folder into `/opt/app`.
3. Load the cross-compiling environment and run `acap-build`. It checks the manifest, runs `make`, and packs the result into an `.eap`.

Every lesson's `Dockerfile` follows this pattern. Later lessons add a step or two, for example downloading an AI model.

The lessons use SDK 12.10 and manifest schema `2.0.0` on purpose: one package then installs on every AXIS OS version from 11.11 up to 13. The official Axis examples use SDK 13, which only builds apps for AXIS OS 13 and newer: if you copy their version numbers into a lesson, also raise `min` in `compatibleOsVersions` to `13.0`, or the build fails.

## How the code works

The whole program is [`app/main.c`](app/main.c). Three things in it come back in every lesson.

**1. Logging with `syslog`.** An ACAP has no screen or terminal. Everything it wants to tell you goes to the system log:

```c
openlog("tut_hello", LOG_PID, LOG_USER);
syslog(LOG_INFO, "Hello from your first ACAP!");
```

`openlog` labels every line with the app name and process ID. `syslog` works like `printf`, plus a level: `LOG_ERR`, `LOG_WARNING`, `LOG_INFO` or `LOG_DEBUG`. The camera shows these lines in the app log.

**2. Using an Axis library.** The rest of `main` talks to **larod**, the service that runs AI models:

```c
larodConnection* conn = NULL;
larodError* error     = NULL;
if (!larodConnect(&conn, &error)) {
    syslog(LOG_ERR, "Could not connect to larod: %s", error->msg);
    larodClearError(&error);
    return EXIT_FAILURE;
}
```

Most Axis APIs follow this pattern: a function returns `false` (or `NULL`) when it fails and fills in an error object that says why. Always check, and log the message. It is the difference between "it doesn't work" and "larod says: permission denied".

**3. Linking the library.** The [`Makefile`](app/Makefile) asks `pkg-config` for the compiler and linker flags for each library listed in `PKGS`:

```make
PKGS = liblarod
CFLAGS += -Wall -Wextra -Werror $(shell pkg-config --cflags $(PKGS))
LDLIBS += $(shell pkg-config --libs $(PKGS))
```

Using another Axis API later is usually just a matter of adding its name to `PKGS` and including its header.

## Try it yourself

1. **Change the message.** Edit the `"Hello from your first ACAP!"` line in `main.c`, rebuild, reinstall and start. Installing a package with the same `appName` replaces the old one.
2. **Bump the version.** Change `version` in the manifest to `1.0.2` and rebuild. Look at the new file name in `build/`, and at the version shown under **Apps** after installing.
3. **Log levels.** Add `syslog(LOG_WARNING, "This is a warning");` and `syslog(LOG_DEBUG, "This is debug");`. Which ones show up in the log? (Lesson 5 explains why.)
4. **Make it keep running.** Change `runMode` to `respawn` and reinstall. The app now prints its list again and again, because the camera restarts it each time it exits. Stop it with `cam.sh stop tut_hello` (that's `control.cgi?action=stop&package=tut_hello`), and change it back.

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Lesson 6](../06-ai/README.md) sets up VS Code with GitHub Copilot for these lessons and shows how to review what it does; if you haven't done it yet, come back to this section afterwards. The prompts work in other AI assistants too. Try the *Change it* exercise below yourself first, then with the assistant, and compare.

**Understand it.** In **Ask** mode:

```text
Explain lessons/01-hello/app/main.c line by line, for someone new to C. Where does the list of AI devices come from, and who frees its memory?
```

**Change it.** These are exercises 2 and 3 from *Try it yourself*. In **Agent** mode:

```text
In lessons/01-hello, log one line at LOG_WARNING and one at LOG_DEBUG after the list of AI devices, and change the version to 1.0.2. Then build the lesson with ./build.sh and fix any errors.
```

**Check its work** before you keep it:

- The new version changes the package's file name to `Tutorial_Hello_1_0_2_aarch64.eap`. The commands above still say `1_0_1`: use the new name, or the VS Code task from [lesson 6](../06-ai/README.md), which installs whatever is in `build/`.
- Only the warning shows up in the log. The camera's system log leaves out `LOG_DEBUG` messages, as lesson 5 explains. That's expected, not a bug in the assistant's code.

**When it goes wrong**, paste the exact lines, not a description of them:

```text
The install fails with this message. What does it mean?
<paste the output of the install command>
```

> [!NOTE]
> **What we saw.** Copilot made exactly this change, and it built and ran on the first try.

## If something goes wrong

<details>
<summary><code>'vendorId' is a required property</code> (or another manifest error) during the build</summary>

`acap-build` checks the manifest against the ACAP schema before compiling. The message names the field that's missing or wrong. Compare with the manifest above.

</details>

<details>
<summary>Build fails with <code>tar: ... Error is not recoverable</code></summary>

The `friendlyName` contains a character that can't be in a file name, most often a colon (`:`). Use letters, digits, spaces, `-` and `_` only.

</details>

<details>
<summary>Install fails with <code>Error: 27</code></summary>

An app with the same `appName` is already installed, but with different vendor details: for example after you set or change `VENDOR_ID`, or when the signed package from the releases page is installed. The camera won't replace an app with one from another vendor. Remove the old one first, then install again:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh remove tut_hello
cam.sh install build/Tutorial_Hello_1_0_1_aarch64.eap
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=remove&package=tut_hello"
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/Tutorial_Hello_1_0_1_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
```
<!-- /tabs -->

</details>

<details>
<summary>Install fails with <code>Error: 53</code> (AXIS OS 13)</summary>

The app's `vendorId` doesn't match the Developer Mode app. If Developer Mode isn't installed at all, the error is `Error: 2`, as below. Open `https://<camera address>/local/developer_mode/index.html`, put the vendor ID it shows in `camera.env` as `export VENDOR_ID=...`, run `. ~/acap/Axis_ACAP_Tutorials/camera.env` and build again.

</details>

<details>
<summary>Install fails with <code>Error: 2</code> or <code>Error: 5</code></summary>

`Error: 2` means the package isn't signed and the camera doesn't accept unsigned apps. On AXIS OS 11 and 12, turn on **Apps -> Allow unsigned apps**; on AXIS OS 13, install Developer Mode (see [lesson 0](../00-setup/README.md)).

`Error: 5` means the package doesn't fit the camera: the architecture is wrong (an `aarch64` package can't be installed on an `armv7hf` camera), or the AXIS OS version is outside `compatibleOsVersions`. `cam.sh info` shows both. The lessons are written for AXIS OS 11.11 up to 13.

</details>

<details>
<summary><code>cam.sh logs</code> prints nothing</summary>

The app hasn't run yet, or its lines have scrolled out of the log. Start it again and read the log right after, with `cam.sh logs tut_hello` or the `systemlog.cgi` request from *Install and run it*.

</details>

## Axis's examples

Axis's own example code for the same thing, to compare with:

- [`hello-world`](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/hello-world): the smallest app, logging a line.

## Next

You can build, install and read logs: the loop you'll repeat in every lesson. In [lesson 2](../02-parameters/README.md) the app gets settings that users can change while it runs.
