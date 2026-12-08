## What it does

Once a second it takes the average color of an area of the picture and compares it with a target color. If red, green and blue are all within `Color_Tolerance` of the target, the color *matches*. With no target color set, it learns the area's color and saves it as the target.

It's the app from the OpenCV track, lesson 2, turned into a component.

## How it works

`ColorMatch` is an **analyzer**: it looks at video frames. The frames come from a `FramePipeline` (`pipeline.h` and `pipeline.cpp`, which come with the first analyzer you add), which runs the same frame loop as the OpenCV lessons, on its own thread:

- It opens a 640x360 NV12 stream, as the OpenCV lessons do.
- For every frame, it calls `analyze()` on each analyzer that is due. The color check asks for one frame a second (`interval()`).
- It waits at most half a second for a frame, so it notices quickly when the app is stopping.

`ColorMatch::analyze()` is lesson 2's loop body: the area's color with `cv::cvtColorTwoPlane()` and `cv::mean()`, the comparison, and the two-second wait before the answer changes. What's different is how it reports:

- `app.post(Observation{...})` for the color it sees and the difference, every second.
- `app.post(StateChange{...})` when the match starts or ends.
- `app.set_param("Color_Color", ...)` when it learns a color: the main thread saves it, because only the main thread uses axparameter.

## How it connects

The pipeline runs on its own thread, so `analyze()` must never call a sink or axparameter directly. It hands results to `App`, which delivers them on the main loop. In `main.cpp` you'll see the order: first the sinks (nothing yet), then the analyzer, then the pipeline that drives it. `app.add_worker(video)` tells the app to stop the pipeline before the sinks when the app stops.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

You should see `First frame`, then `Learned the target color #......`, then `The color matches`. Point the camera at something else, or set another target, and two seconds later the log says the color no longer matches:

```sh
cam.sh set {{appName}} Color_Color "#ff0000"
```

Set `Color_Color` to empty (`""`) to learn the area's color again.
