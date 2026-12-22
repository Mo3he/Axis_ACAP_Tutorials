# ACAP Tutorials for Axis devices

[![Build](https://github.com/Mo3he/Axis_ACAP_Tutorials/actions/workflows/build.yml/badge.svg)](https://github.com/Mo3he/Axis_ACAP_Tutorials/actions/workflows/build.yml)
[![License](https://img.shields.io/github/license/Mo3he/Axis_ACAP_Tutorials?style=flat)](LICENSE)
[![Super-Linter](https://github.com/Mo3he/Axis_ACAP_Tutorials/actions/workflows/super-linter.yml/badge.svg)](https://github.com/Mo3he/Axis_ACAP_Tutorials/actions/workflows/super-linter.yml)
[![Sponsor](https://img.shields.io/badge/Sponsor%20My%20Work-EA4AAA?style=flat&logo=github&logoColor=white)](https://github.com/sponsors/Mo3he)
[![Buy Me A Coffee](https://img.shields.io/badge/Buy%20Me%20A%20Coffee-FFDD00?style=flat&logo=buy-me-a-coffee&logoColor=black)](https://www.buymeacoffee.com/mo3he)

Hands-on tutorials for [ACAP](https://developer.axis.com/acap/), the platform for apps that run on Axis devices: cameras, door stations, speakers and more. Start from zero, build real apps in C and C++, and run them on your own camera, on Windows, Linux or macOS with Docker or Podman.

**[Read the tutorials](https://axis.mohome.net/Axis_ACAP_Tutorials/)**

-----
> **Disclaimer:** Independent, community-developed tutorials. Not an official
> Axis product and not affiliated with, endorsed by, or supported by Axis
> Communications AB. Use at your own risk.

## Overview

This repository is the starting point of a series. It holds the **foundations**, the skills every ACAP needs, and the website that ties the series together. Each lesson is a small, complete app with a step-by-step guide:

| Lesson | You learn to |
| --- | --- |
| [0. Set up your computer and camera](lessons/00-setup/README.md) | Install Docker or Podman, get the code, allow your own apps (including AXIS OS 13 Developer Mode) |
| [1. Your first app](lessons/01-hello/README.md) | Build, install, start and read the log; list the camera's AI devices |
| [2. Settings with parameters](lessons/02-parameters/README.md) | Declare settings, read them, react to changes; use a GLib main loop |
| [3. Events the camera can act on](lessons/03-events/README.md) | Send stateful and stateless events and use them in the camera's rules |
| [4. A web page for your app](lessons/04-web-ui/README.md) | Serve a page and an API through the camera's authenticated reverse proxy |
| [5. Debugging](lessons/05-debugging/README.md) | Recognize crashes, error exits and hangs in the log, and track them down |
| [6. Code with an AI assistant](lessons/06-ai/README.md) | Set up VS Code with GitHub Copilot, give it the real SDK APIs, and change an app together, safely |

After the foundations, pick a **track**, each in its own repository:

| Track | Topics |
| --- | --- |
| [Computer vision](https://github.com/Mo3he/Axis_ACAP_Tutorial_CV) | Video frames, AI models on the accelerator, object detection, acting on detections, training your own YOLOv5 detector |
| [OpenCV](https://github.com/Mo3he/Axis_ACAP_Tutorial_OpenCV) | Computer vision without AI: check a color, read a gauge, notice a change |
| [Overlays and video](https://github.com/Mo3he/Axis_ACAP_Tutorial_Overlays) | Text, live values and graphics on the live video, drawing detections |
| [IoT and integrations](https://github.com/Mo3he/Axis_ACAP_Tutorial_IoT) | MQTT, Home Assistant, commands, REST API and dashboard |
| [Inputs and outputs](https://github.com/Mo3he/Axis_ACAP_Tutorial_IO) | Read the camera's digital inputs, switch its outputs and relays, and link the two |
| [Industrial](https://github.com/Mo3he/Axis_ACAP_Tutorial_Industrial) | Modbus TCP, OPC UA and EtherNet/IP: serve readings to a PLC, read a PLC, a stack light and a gauge read by the camera, alarms for SCADA, and PLC values on the video |
| [Storage and recordings](https://github.com/Mo3he/Axis_ACAP_Tutorial_Storage) | Files on the SD card or a network share, and finding and exporting the camera's recordings |
| [Web apps](https://github.com/Mo3he/Axis_ACAP_Tutorial_WebApps) | A web API with FastCGI, a web server in your app, and a settings page |
| Scene metadata (coming soon) | Objects and tracks from the camera's analytics, through the Device Data Hub |
| GPU image processing (coming soon) | OpenCL filters on the camera's GPU |
| Cloud (coming soon) | Events, readings and pictures to AWS, Azure and Google Cloud |
| Audio (coming soon) | Capture and play sound with PipeWire |
| PTZ (coming soon) | Pan, tilt and zoom from your app, and following objects |
| Security (coming soon) | TLS, certificates, VAPIX access and signed video |
| Beyond C: scripts, Go, Rust and ready-made programs (coming soon) | Shell scripts, Go, Rust with acap-rs, and packaging existing programs |
| From lesson to product (coming soon) | Versions, signing with Axis, license keys and updates |

## Compatibility

| | |
| --- | --- |
| AXIS OS | 11.11 up to 13. AXIS OS 13 needs [Developer Mode](lessons/00-setup/README.md#axis-os-13-and-newer-turn-on-developer-mode) for apps you build yourself. |
| Architectures | `aarch64` (default) and `armv7hf` (`ARCH=armv7hf ./build.sh`). Every release includes `armv7hf` packages, but the tests run on `aarch64` cameras only. |
| Tested on | AXIS OS 11.11, 12.11 and 13 |
| Your computer | Windows 10/11 (WSL 2), Linux, macOS (Intel and Apple silicon), with Docker or Podman |

## Installation

Follow [lesson 0](lessons/00-setup/README.md), then build any lesson:

```sh
mkdir -p ~/acap && cd ~/acap
git clone https://github.com/Mo3he/Axis_ACAP_Tutorials.git
cd Axis_ACAP_Tutorials
cd lessons/01-hello
./build.sh
cam.sh install build/Tutorial_Hello_1_0_1_aarch64.eap
```

Signed, ready-to-install packages of every lesson are published on the [releases page](https://github.com/Mo3he/Axis_ACAP_Tutorials/releases), for trying a lesson before building it.

### With an AI assistant

The repository is set up for VS Code and AI coding assistants such as GitHub Copilot: [`AGENTS.md`](AGENTS.md) tells an assistant how the lessons build and run, `tools/sdk-headers.sh` copies the SDK's header files into `.sdk/` for code completion, and `.vscode/` has tasks to build, install and read the log. Every lesson ends with a *Build it with AI* section. [Lesson 6](lessons/06-ai/README.md) explains it all.

## Configuration

Lesson 1's app has no settings. The apps in the other lessons are configured through their own settings in the camera's web interface (**Apps -> (app) -> Settings**) or with `cam.sh set`. The lesson pages describe the settings.

The tools read these environment variables:

| Variable | Used by | Meaning |
| --- | --- | --- |
| `CAM` | `cam.sh`, screenshots | Camera address |
| `CAM_USER`, `CAM_PASS` | `cam.sh`, screenshots | Administrator account |
| `CAM_SCHEME` | `cam.sh`, screenshots | `http` (default) or `https` |
| `CAM_INSECURE` | `cam.sh` | `1` accepts a self-signed HTTPS certificate |
| `CAM_QUIET` | `cam.sh` | `1` stops printing each `curl` request before it runs |
| `RUNTIME` | `build.sh`, `sdk-headers.sh` | Force `docker` or `podman` |
| `ARCH` | `build.sh`, `sdk-headers.sh` | `aarch64` (default) or `armv7hf` |
| `VENDOR` | `build.sh` | Your vendor name, exactly as on your Axis account (checked when signing) |
| `VENDOR_ID` | `build.sh` | Your vendor ID (checked by Developer Mode on AXIS OS 13, and when signing) |

Lesson 0 puts these in a `camera.env` file, which is ignored by Git.

## Ports & security

The lesson apps open **no network ports**. Lesson 4's web server listens on `127.0.0.1:2300` only and is reached through the camera's reverse proxy, which requires an administrator login. All apps run as the camera's unprivileged app user, never as root.

`cam.sh` sends the camera password to the camera only. Prefer HTTPS (`CAM_SCHEME=https`) on networks you don't control.

## How it works

```text
Axis_ACAP_Tutorials/
├── build-all.sh          maintainers: build every lesson into ./out (releases, CI)
├── lessons/NN-name/      one self-contained app per lesson
│   ├── README.md         the lesson text (also rendered on the website)
│   ├── build.sh          builds this lesson into ./build (identical in every lesson)
│   ├── Dockerfile        how to build the app with the ACAP Native SDK
│   ├── app/              manifest.json, LICENSE, Makefile, C code, web files
│   └── images/           WebP screenshots used by the lesson
├── tools/
│   ├── cam.sh            install, start, stop, logs and settings over VAPIX
│   ├── devtest.sh        installs every lesson on real cameras and checks it works
│   ├── build-site.mjs    builds the website in docs/ from the lesson READMEs
│   └── screenshots.mjs   captures the camera screenshots, straight to WebP
├── site/                 website config, start page and styles
└── docs/                 the generated website (served at axis.mohome.net)
```

## Build from source

```sh
lessons/03-events/build.sh                  # one lesson, into lessons/03-events/build
./build-all.sh                               # every lesson, both architectures, into ./out
RUNTIME=podman ./build-all.sh                # force Podman
```

### Website

The website is generated from the lesson READMEs. After editing a lesson:

```sh
npm ci
npm run site
```

Commit the regenerated `docs/` together with the change. To refresh the screenshots, install the lesson apps on a camera, run `npx playwright install chromium` once, and run `npm run screenshots` with `CAM`, `CAM_USER` and `CAM_PASS` set.

### CI

GitHub Actions builds every lesson, checks that `docs/` matches the Markdown, and that lesson images are WebP.

### Releases

For maintainers only. Release packages carry the maintainer's own vendor name and vendor ID, both of which the Axis signing service checks:

```sh
VENDOR='<maintainer vendor>' VENDOR_ID=<maintainer vendorId> ./build-all.sh
tools/devtest.sh out 'user:password@camera1' 'https://user:password@camera2'
```

The packages and `out/device-tests.json` go on a draft GitHub release, which the maintainer's signing tools sign and publish. See [CONTRIBUTING.md](CONTRIBUTING.md) to add a lesson or a new track.

## Links

- Tutorials website: <https://axis.mohome.net/Axis_ACAP_Tutorials/>
- ACAP documentation: <https://developer.axis.com/acap/>
- ACAP Native SDK examples: <https://github.com/AxisCommunications/acap-native-sdk-examples>
- ACAP Developer Mode: <https://www.axis.com/support/acap-developer-mode>
- More Axis projects: <https://axis.mohome.net/>
- Axis Communications: <https://www.axis.com/>

## License

The code and text in this repository are licensed under BSD 3-Clause (see [LICENSE](LICENSE)). Third-party components used to build and run the lessons are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
