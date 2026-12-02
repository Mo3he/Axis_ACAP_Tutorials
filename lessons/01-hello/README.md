---
title: Your first app
summary: Build a tiny app, install it on the camera, start it, and read what it says in the app log. It also lists the camera's AI devices.
time: 20 minutes
needs: Lesson 0
code: yes
---

# Lesson 1: Your first app

## What you'll learn

- The four files every ACAP is made of, and what each one does
- How to build an app into an installable package (an `.eap` file)
- How to install, start and stop it, from the web page and from the command line
- How to read your app's log, the most important debugging tool you have

## The files

Open the [`lessons/01-hello`](app/) folder. Everything the app needs is in four files:

| File | What it does |
| --- | --- |
| [`app/manifest.json`](app/manifest.json) | Describes the app to the camera: its name, version, how to run it, and which AXIS OS versions it supports. |
| [`app/main.c`](app/main.c) | The program itself, in C. |
| [`app/Makefile`](app/Makefile) | Tells the compiler how to turn `main.c` into a program, and which libraries to use. |
| [`Dockerfile`](Dockerfile) | The recipe for building: start from the Axis SDK image, copy the app in, run `acap-build`. |

Here is the manifest:

```json
{
  "schemaVersion": "2.0.0",
  "acapPackageConf": {
    "setup": {
      "appName": "tut_hello",
      "friendlyName": "Tutorial Hello",
      "vendor": "moshe@mohome.net",
      "vendorId": "70ee172dd9",
      "vendorUrl": "https://github.com/Mo3he/Axis_ACAP_Tutorials",
      "version": "1.0.0",
      "runMode": "never",
      "compatibleOsVersions": [{ "min": "12.10.68", "max": "13" }]
    }
  }
}
```

- **`appName`** is the app's ID on the camera: no spaces, and it must match the program file the `Makefile` builds. You use it in commands, such as `tools/cam.sh start tut_hello`.
- **`friendlyName`** is what people see in the web interface.
- **`runMode`** decides what happens when the program ends. `never` means "run once and stop", which suits this app: it prints a few lines and exits. Apps that should keep running use `respawn`, and the camera restarts them if they stop. You'll see that in lesson 2.
- **`compatibleOsVersions`** lists the AXIS OS versions the app may be installed on.
- **`vendorId`** identifies who made the app. On AXIS OS 13 it must match your Developer Mode app (see [lesson 0](../00-setup/README.md#axis-os-13-and-newer-turn-on-developer-mode)).

## Build it

From the top folder of the tutorial code:

```sh
./build.sh 01-hello
```

The first build downloads the ACAP SDK image (about 2 GB), so give it a few minutes. When it's done you have a package:

```text
Packages in ./out:
/home/you/Axis_ACAP_Tutorials/out/Tutorial_Hello_1_0_0_aarch64.eap
```

The file name is `friendlyName`, `version` and the architecture. An `.eap` file is a compressed archive with your program, the manifest and the license, ready to install.

> [!TIP]
> On AXIS OS 13 with Developer Mode, build with your vendor ID: `VENDOR_ID=yourid ./build.sh 01-hello`. To build for an older `armv7hf` camera, add `ARCH=armv7hf`.

## Install and run it

You can do this with the camera's web page or with `tools/cam.sh`. Try both once; after that, use whichever you like.

<!-- tabs:install -->
### Command line

```sh
tools/cam.sh install out/Tutorial_Hello_1_0_0_aarch64.eap
tools/cam.sh start tut_hello
tools/cam.sh logs tut_hello
```

### Web page

1. Open the camera's web page and go to **Apps**.
2. Click **Add app**, pick `out/Tutorial_Hello_1_0_0_aarch64.eap` and click **Install**.
3. Find **Tutorial Hello** in the list and switch it on to start it.

   ![The Tutorial Hello app in the Apps list, with its on/off switch and menu button](images/app-card.webp)

   The warning triangle next to the name means the app is **unsigned**. That's expected for apps you build yourself.

4. Open the app's menu (the three dots) and choose **App log**. The log opens in a new browser tab.

   ![The app menu with Open-source license, App log and Delete](images/app-menu.webp)
<!-- /tabs -->

## What you should see

```text
tut_hello[3043681]: Hello from your first ACAP!
tut_hello[3043681]: This camera has 6 larod devices:
tut_hello[3043681]:   cpu-tflite
tut_hello[3043681]:   a9-dlpu-native
tut_hello[3043681]:   armnn-cpu-tflite
tut_hello[3043681]:   cpu-proc
tut_hello[3043681]:   a9-dlpu-tflite
tut_hello[3043681]:   a9-gpu-proc
tut_hello[3043681]: Done. Next: foundations 2 adds settings.
```

The number in brackets is the process ID; yours will differ. `tools/cam.sh logs` also shows what the system says about your app, such as `acapctl` installing and starting it, and `systemd` noting that it finished. You can ignore those lines for now; [lesson 5](../05-debugging/README.md) shows how useful they are. The device list depends on your camera. This one is an ARTPEC-9 camera: `a9-dlpu-tflite` is its AI accelerator (DLPU, deep learning processing unit). An ARTPEC-8 camera lists `axis-a8-dlpu-tflite`, and every camera has `cpu-tflite`, which runs models on the main processor.

Because `runMode` is `never`, the app stops by itself after printing. That's expected.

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

## How the build works

The [`Dockerfile`](Dockerfile) does three things:

```dockerfile
FROM docker.io/axisecp/acap-native-sdk:${SDK_VERSION}-${ARCH}-ubuntu${UBUNTU_VERSION} AS build
COPY lessons/01-hello/app/ ./
RUN . /opt/axis/acapsdk/environment-setup* && acap-build .
```

1. Start from the official SDK image for the target architecture.
2. Copy the app folder in.
3. Load the cross-compiling environment and run `acap-build`. It checks the manifest, runs `make`, and packs the result into an `.eap`.

`build.sh` then copies the `.eap` out of the container into `out/`. It works the same with Docker and Podman, and picks whichever is installed.

## Try it yourself

1. **Change the message.** Edit the `"Hello from your first ACAP!"` line in `main.c`, rebuild, reinstall and start. Installing a package with the same `appName` replaces the old one.
2. **Bump the version.** Change `version` in the manifest to `1.0.1` and rebuild. Look at the new file name in `out/`, and at the version shown under **Apps** after installing.
3. **Log levels.** Add `syslog(LOG_WARNING, "This is a warning");` and `syslog(LOG_DEBUG, "This is debug");`. Which ones show up in the log? (Lesson 5 explains why.)
4. **Make it keep running.** Change `runMode` to `respawn` and reinstall. The app now prints its list again and again, because the camera restarts it each time it exits. Stop it with `tools/cam.sh stop tut_hello`, and change it back.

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
<summary>Install fails on AXIS OS 13</summary>

Either Developer Mode is not installed, or the app's `vendorId` doesn't match it. Check `https://<camera address>/developer_mode/index.html` and rebuild with `VENDOR_ID=<that id> ./build.sh 01-hello`.

</details>

<details>
<summary>Install fails on AXIS OS 11 or 12</summary>

Make sure **Apps -> Allow unsigned apps** is on. If it is, check the architecture: an `aarch64` package can't be installed on an `armv7hf` camera. `tools/cam.sh info` tells you which one you have.

</details>

<details>
<summary><code>tools/cam.sh logs</code> prints nothing</summary>

The app hasn't run yet, or its lines have scrolled out of the log. Start it again and run `tools/cam.sh logs tut_hello` right after.

</details>

## Next

You can build, install and read logs: the loop you'll repeat in every lesson. In [lesson 2](../02-parameters/README.md) the app gets settings that users can change while it runs.
