# Backlog

Ideas for later, roughly in order. Nothing here is promised; open an issue if you'd like one sooner.

## Lessons and tracks

- **Video in depth** (Computer vision track): non-blocking VDO streams with `poll`, DMA-BUF buffers, the rules for getting and returning buffers, and stream events. Then larod with tracked tensors, and checking a model on your computer before writing C.
- **Multi-view bounding boxes** (Overlays lesson 4): several views at once, scene versus frame coordinates, `bbox_video_output`.
- **Overlays extras:** a short Cairo primer, a PNG logo overlay, and drawing something different in each stream.
- **Parameters at runtime** (Foundations lesson 2): `ax_parameter_add` and `ax_parameter_remove`, and keeping state that isn't a setting in `localdata`.
- **Web apps track:** a web API with FastCGI, a CivetWeb server behind the camera's login, and a modern front end (Angular) packaged as the settings page.
- **Serial (RS-485)** as a new Industrial lesson, once a test camera with a serial port is available. Modbus RTU with libmodbus: Industrial lesson 1 ("Why no Modbus library?") promises a library is used here.
- **Links to the [ACAP SDK APIs course](https://losamtz.github.io/acap-sdk-tip-course-site/)** as "going deeper" from the lessons on VDO, larod, events and web servers.

## Checks still to do

- **Event sources in the rule editor:** Foundations lesson 3 shows how the camera lists an event with a source; check that the rule editor offers the source as a choice, with a screenshot.
- **Parameter access on AXIS OS 11 and 12:** lesson 2's table of who can read settings was checked on AXIS OS 13.0 only.

## Maintenance

- **pymodbus 3.16:** it is held at 3.11.3 in the hub runner (`tools/devtest/py/requirements.txt`) and the Industrial plant image (`tools/plant/Dockerfile`), because 3.16 replaced the server datastore with SimData. Move `devlib/servers.py` and `tools/plant/plc.py` to SimData together, then retest the `ind_plc` and `acap_event_engine` suites and `plant.sh plc` with Industrial lesson 2. Do it when 3.11 misses a security fix or stops installing on a newer Python.
