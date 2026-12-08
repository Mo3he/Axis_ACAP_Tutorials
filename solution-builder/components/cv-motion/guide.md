## What it does

Once a second it measures two numbers, as the app in the Computer vision track, lesson 1, does: the picture's **brightness** (0 is black, 255 is white) and its **motion**, how much the picture changed since the second before. It turns them into two states: "Scene is dark" while the brightness is below `Scene_DarkBelow`, and "Motion" while something moves.

It's lesson 1's app turned into a component. Lesson 1 only logged the numbers; the states are the lesson's last exercise, "a light meter", done for you.

## How it works

`SceneMeter` is an analyzer, like every part that looks at the video. Lesson 1 opened its own VDO stream and ran its own frame loop; here the `FramePipeline` (`pipeline.cpp`) does both, with the same calls: `vdo_stream_new()` with a 640x360 NV12 stream, `vdo_stream_get_buffer()` for each frame, and `vdo_stream_buffer_unref()` to give it back. Lesson 1 asked for 10 frames a second and looked at one a second; the pipeline asks for 5, the rate every analyzer in this builder shares, and calls `analyze()` once a second (`interval()`).

`SceneMeter::measure()` is lesson 1's `measure()`, unchanged except for the types: it reads only the Y plane, the gray part of the NV12 frame, row by row with the frame's `pitch`, and averages it into a grid of 32x18 blocks. The brightness is the average of all blocks. The motion is how much the blocks changed since the last time, on average: comparing blocks rather than single pixels means that camera noise doesn't count as motion. No OpenCV, no copies: the frame is read where VDO put it.

The states differ in how they wait:

- **Dark** follows a new answer only once it has lasted two seconds, as the OpenCV parts do, so a shadow passing by doesn't count.
- **Motion** goes on at once, at the first second above `Scene_MotionAbove`, and off only after three quiet seconds. That is lesson 4's "hold" idea: one still second in the middle of movement doesn't switch it off and on again.

Lesson 1 says it: the first second after the stream starts often shows motion, because the camera is still adjusting its exposure. Expect "Motion started" right after a start.

## How it connects

It reports the readings `brightness` and `motion_level` and the states `dark` and `motion`, with the number behind each as a detail. (A reading and a state never share a name: MQTT, Home Assistant and the other parts that send results tell them apart by name.) With the camera events part, "Motion" becomes a camera event: a rule can record while something moves. With the OpenCV parts, it shares the same video stream, so the picture is read once for all of them.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

Once a second the log shows the lesson's line, `brightness 132.4 / 255   motion   0.8`. Wave your hand in front of the camera: `<-- something moved` and `Motion started`, and three seconds after you stop, `Motion stopped`. Cover the lens: two seconds later, `The picture is dark`.
