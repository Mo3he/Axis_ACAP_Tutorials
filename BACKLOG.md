# Backlog

Ideas for later, roughly in order. Nothing here is promised; open an issue if you'd like one sooner.

## Lessons and tracks

- **Video in depth** (Computer vision track): non-blocking VDO streams with `poll`, DMA-BUF buffers, the rules for getting and returning buffers, and stream events. Then larod with tracked tensors, and checking a model on your computer before writing C.
- **Multi-view bounding boxes** (Overlays lesson 4): several views at once, scene versus frame coordinates, `bbox_video_output`.
- **Overlays extras:** a short Cairo primer, a PNG logo overlay, and drawing something different in each stream.
- **Parameters at runtime** (Foundations lesson 2): `ax_parameter_add` and `ax_parameter_remove`, and keeping state that isn't a setting in `localdata`.
- **Web apps track:** a web API with FastCGI, a CivetWeb server behind the camera's login, and a modern front end (Angular) packaged as the settings page.
- **Serial (RS-485)** as a sixth Industrial lesson, once a test camera with a serial port is available.
- **Fill-in-the-TODO exercises** in the other lessons where the new idea is a few lines, one track at a time with its next release: IoT 2 (MQTT publish), IoT 5 (an API handler), Inputs and outputs 2 (a VAPIX request), OpenCV 1 and 2, Overlays 1. Not for setup, debugging, the AI lesson, YOLO training or CV 2 to 5.
- **Exercise extras:** a hint per step that opens on click, and `check.sh`, which compares your filled-in files with the lesson's and shows only what differs.
- **Links to the [ACAP SDK APIs course](https://losamtz.github.io/acap-sdk-tip-course-site/)** as "going deeper" from the lessons on VDO, larod, events and web servers.

## Checks still to do

- **Event sources in the rule editor:** Foundations lesson 3 shows how the camera lists an event with a source; check that the rule editor offers the source as a choice, with a screenshot.
- **Parameter access on AXIS OS 11 and 12:** lesson 2's table of who can read settings was checked on AXIS OS 13.0 only.

## Maintenance

- **pymodbus 3.16:** it is held at 3.11.3 in the hub runner (`tools/devtest/py/requirements.txt`) and the Industrial plant image (`tools/plant/Dockerfile`), because 3.16 replaced the server datastore with SimData. Move `devlib/servers.py` and `tools/plant/plc.py` to SimData together, then retest the `ind_plc` and `acap_event_engine` suites and `plant.sh plc` with Industrial lesson 2. Do it when 3.11 misses a security fix or stops installing on a newer Python.
- **`test_waiting_at_start` race (ind_gauge, ind_light):** the test connects after `restart_app()` sees the app running, which can be over a second after it started on a fast camera such as the AXIS Q1961-TE; by then the app has decided (`BadNoData`), and the test fails instead of skipping. Measure from the app's own start, for example its first log line.
