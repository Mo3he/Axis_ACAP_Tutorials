# Changelog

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
