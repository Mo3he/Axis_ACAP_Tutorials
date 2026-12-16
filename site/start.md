---
title: Start here
---

## What is ACAP?

**ACAP** (AXIS Camera Application Platform) lets you write your own programs that run on Axis devices: cameras, door stations, speakers and more. Your app sits next to the camera's own software. It can read the video, run AI models on the built-in accelerator, react to events, talk to other systems over the network, and serve its own web page, all without a separate computer.

Some things people build with ACAP:

- Count people or vehicles and send the numbers to a dashboard
- Detect a specific object with your own AI model and trigger a recording
- Send camera events to MQTT, Home Assistant or a building management system
- Draw live data, like temperatures or queue lengths, on the video
- Connect the camera to a VPN so it can be reached from anywhere

How an app fits in the camera, and which part of the tutorials teaches each piece:

![Inside the camera, your app uses the camera's services: video frames, the AI accelerator, overlays, parameters, the web server, the event system, the system log and the I/O ports. A browser shows your app's page through the web server, your app sends data to an MQTT broker for Home Assistant, sensors and lights are wired to the I/O ports, and your computer builds the app and installs it. Each part names the track or lesson that teaches it.](images/how-it-connects.webp)

## How these tutorials work

The tutorials are **hands-on**. Every lesson is a small, complete app that you build on your computer and install on a real camera. You read the code, change it, and see what happens.

1. **Foundations** (this page). The skills every ACAP needs: setting up your computer, building and installing, settings, events, a web page, debugging, and working with an AI assistant. Plan a day or two in total; take each lesson at your own pace.
2. **Tracks.** Once you know the foundations, pick a topic and go deeper. Each track is its own set of lessons in its own repository.

Most lesson pages have the same parts: *what you'll learn*, *build and run*, *what you should see*, *how the code works*, *try it yourself* (small exercises), *build it with AI* (prompts for an AI assistant, tested on a camera), and *if something goes wrong*.

## What you need

| You need | Details |
| --- | --- |
| An Axis device | A camera with an **ARTPEC-7, -8 or -9** chip and **AXIS OS 11.11 up to 13**.<br>Cameras with an Ambarella CV25 or CV75 chip don't work with every lesson.<br>`cam.sh info` (lesson 0) shows your camera's chip. |
| Administrator access | An admin account on the device, and permission to install apps. |
| A computer | Windows 10 or 11, Linux, or macOS (Intel or Apple silicon), with about 10 GB of free disk space. |
| Docker or Podman | Both work. Lesson 0 shows how to install either one. |
| Some C | You don't need to be an expert. If you can read a `for` loop and a function call, you can follow along. Every lesson explains its code. The OpenCV track uses a little C++, which its first lesson explains. |

> [!IMPORTANT]
> **AXIS OS 13 and newer only install signed apps.** The apps you build yourself are not signed, so on AXIS OS 13 you need to turn on **Developer Mode** first. It's free and takes a few minutes. [Lesson 0](00-setup/README.md#4-allow-your-own-apps-on-the-camera) shows how. On AXIS OS 11 and 12 you just switch on "Allow unsigned apps".

## Don't want to build yet?

Every lesson is also published as a **signed, ready-to-install package**. Each track has its own releases page: [Foundations](https://github.com/Mo3he/Axis_ACAP_Tutorials/releases), [Computer vision](https://github.com/Mo3he/Axis_ACAP_Tutorial_CV/releases), [OpenCV](https://github.com/Mo3he/Axis_ACAP_Tutorial_OpenCV/releases), [Overlays and video](https://github.com/Mo3he/Axis_ACAP_Tutorial_Overlays/releases), [IoT and integrations](https://github.com/Mo3he/Axis_ACAP_Tutorial_IoT/releases), [Inputs and outputs](https://github.com/Mo3he/Axis_ACAP_Tutorial_IO/releases) and [Industrial](https://github.com/Mo3he/Axis_ACAP_Tutorial_Industrial/releases). Install one from the camera's web interface (**Apps -> Add app**) to see what the lesson does before you build it yourself. Signed packages install on AXIS OS 12 and 13 without Developer Mode. Before you install your own build of the same lesson, remove the signed one (**Apps -> (app menu) -> Delete**): the two have different vendor IDs, and the camera won't replace one with the other (`Error: 27`).

## Vibe coding?

> [!TIP]
> **Vibe coding your own ACAP?** We strongly recommend doing at least the Foundations lessons first, 0 to 3, a few hours in all. An AI assistant can write an ACAP app quickly, but it often guesses at functions that don't exist, gets the manifest wrong, or blocks the app in ways that only show on a real device, and without the basics you can't tell what went wrong. If you still let an assistant write the whole app, at least point it to [axis.mohome.net/llms.txt](https://axis.mohome.net/llms.txt) first: a short page made for AI assistants, with how ACAP apps are built and the traps that make them fail. Paste the link into your first prompt, such as `Read https://axis.mohome.net/llms.txt, then ...`. It's also in this repository as [ACAP_FOR_AI.md](https://github.com/Mo3he/Axis_ACAP_Tutorials/blob/main/ACAP_FOR_AI.md).

## Getting help

- Each lesson ends with **If something goes wrong**, covering the problems people hit most often.
- Ask an AI assistant. Paste the error and the app log, and point it to [axis.mohome.net/llms.txt](https://axis.mohome.net/llms.txt) and the lesson's README, so it answers from how ACAP really works. [Lesson 6](06-ai/README.md) shows how to set one up in VS Code with the SDK headers, so it can check the real functions instead of guessing. Check what it suggests against the lesson before you rely on it.
- Stuck anyway? [Open an issue](https://github.com/Mo3he/Axis_ACAP_Tutorials/issues) with the lesson number, your camera model and AXIS OS version, and the app log.
- The official [ACAP documentation](https://developer.axis.com/acap/) and [example apps](https://github.com/AxisCommunications/acap-native-sdk-examples) go deeper on every API used here.
