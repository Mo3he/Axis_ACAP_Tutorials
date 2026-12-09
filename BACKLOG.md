# Backlog

Ideas for later, roughly in order. Nothing here is promised; open an issue if you'd like one sooner.

## Lessons and tracks

- **Video in depth** (Computer vision track): non-blocking VDO streams with `poll`, DMA-BUF buffers, the rules for getting and returning buffers, and stream events. Then larod with tracked tensors, and checking a model on your computer before writing C.
- **Multi-view bounding boxes** (Overlays lesson 4): several views at once, scene versus frame coordinates, `bbox_video_output`.
- **Overlays extras:** a short Cairo primer, a PNG logo overlay, and drawing something different in each stream.
- **Parameters at runtime** (Foundations lesson 2): `ax_parameter_add` and `ax_parameter_remove`, and keeping state that isn't a setting in `localdata`.
- **Web apps track:** a web API with FastCGI, a CivetWeb server behind the camera's login, and a modern front end (Angular) packaged as the settings page.
- **Serial (RS-485)** as a sixth Industrial lesson, once a test camera with a serial port is available.
- **Fill-in-the-TODO exercises** for IoT lesson 2 (MQTT publish) and Inputs and outputs lesson 2 (a VAPIX request), after Foundations 2 to 4.
- **Links to the [ACAP SDK APIs course](https://losamtz.github.io/acap-sdk-tip-course-site/)** as "going deeper" from the lessons on VDO, larod, events and web servers.

## Checks still to do

- **Event sources in the rule editor:** Foundations lesson 3 shows how the camera lists an event with a source; check that the rule editor offers the source as a choice, with a screenshot.
- **Parameter access on AXIS OS 11 and 12:** lesson 2's table of who can read settings was checked on AXIS OS 13.0 only.
