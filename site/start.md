---
title: Start here
---

## What is ACAP?

**ACAP** (AXIS Camera Application Platform) lets you write your own programs that run on Axis cameras, door stations, speakers and other Axis devices. Your app sits next to the camera's own software. It can read the video, run AI models on the built-in accelerator, react to events, talk to other systems over the network, and serve its own web page, all without a separate computer.

Some things people build with ACAP:

- Count people or vehicles and send the numbers to a dashboard
- Detect a specific object with your own AI model and trigger a recording
- Send camera events to MQTT, Home Assistant or a building management system
- Draw live data, like temperatures or queue lengths, on the video
- Connect the camera to a VPN so it can be reached from anywhere

## How these tutorials work

The tutorials are **hands-on**. Every lesson is a small, complete app that you build on your computer and install on a real camera. You read the code, change it, and see what happens.

1. **Foundations** (this page). The skills every ACAP needs: setting up your computer, building and installing, settings, events, a web page, and debugging. About an afternoon in total.
2. **Tracks.** Once you know the foundations, pick a topic and go deeper. Each track is its own set of lessons in its own repository.

Most lesson pages have the same parts: *what you'll learn*, *build and run*, *what you should see*, *how the code works*, *try it yourself* (small exercises), and *if something goes wrong*.

## What you need

| You need | Details |
| --- | --- |
| An Axis device | Any camera with **AXIS OS 12.10 up to 13** works for the foundations; AXIS OS 11.11 works too. The computer vision track needs an **ARTPEC-8** or **ARTPEC-9** camera for the fast AI accelerator; it also works on others, just slower. The overlays track draws on the video with an API that only **ARTPEC-7, ARTPEC-8 and ARTPEC-9** cameras have; its last lesson, boxes around detected objects, also works on Ambarella CV25 and CV75 cameras. `cam.sh info` (lesson 0) shows your camera's chip. |
| Administrator access | An admin account on the device, and permission to install apps. |
| A computer | Windows 10 or 11, Linux, or macOS (Intel or Apple silicon), with about 10 GB of free disk space. |
| Docker or Podman | Both work. Lesson 0 shows how to install either one. |
| Some C | You don't need to be an expert. If you can read a `for` loop and a function call, you can follow along. Every lesson explains its code. |

> [!IMPORTANT]
> **AXIS OS 13 and newer only install signed apps.** The apps you build yourself are not signed, so on AXIS OS 13 you need to turn on **Developer Mode** first. It's free and takes a few minutes. [Lesson 0](00-setup/README.md#4-allow-your-own-apps-on-the-camera) shows how. On AXIS OS 12 you just switch on "Allow unsigned apps". The lessons are written and tested for AXIS OS 12.10 and newer.

## Don't want to build yet?

Every lesson is also published as a **signed, ready-to-install package** on the [releases page](https://github.com/Mo3he/Axis_ACAP_Tutorials/releases). Install one from the camera's web interface (**Apps -> Add app**) to see what the lesson does before you build it yourself. Signed packages install on AXIS OS 12 and 13 without Developer Mode. Before you install your own build of the same lesson, remove the signed one (**Apps**, the app's menu, **Delete**): the two have different vendor details, and the camera won't replace one with the other (`Error: 27`).

## Getting help

- Each lesson ends with **If something goes wrong**, covering the problems people hit most often.
- Stuck anyway? [Open an issue](https://github.com/Mo3he/Axis_ACAP_Tutorials/issues) with the lesson number, your camera model and AXIS OS version, and the app log.
- The official [ACAP documentation](https://developer.axis.com/acap/) and [example apps](https://github.com/AxisCommunications/acap-native-sdk-examples) go deeper on every API used here.
