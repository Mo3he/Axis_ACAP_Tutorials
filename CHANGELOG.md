# Changelog

## 1.0.1

- Lesson 4's web UI app (1.0.1) runs on AXIS OS 11 too: it no longer uses a GLib function that AXIS OS 11 lacks. Tested on an ARTPEC-7 device with AXIS OS 11.11, where every foundations lesson passes.
- The learning hub and lesson 0 say which cameras the overlays track needs.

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
