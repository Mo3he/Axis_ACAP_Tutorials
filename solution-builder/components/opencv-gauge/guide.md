## What it does

Once a second it finds the needle of a dial gauge and turns its angle into a value on the gauge's scale, such as 4.7 bar. While the value is above `Gauge_AlarmAbove`, the state "Gauge above limit" is on.

It's the app from the OpenCV track, lesson 3, turned into a component.

## How it works

`GaugeReader` is an analyzer, like the color check. `find_needle()` is lesson 3's method: cut out the gauge, mark the parts darker than their surroundings with `cv::adaptiveThreshold()`, then walk round the scale and count the dark points on each ray from the center. The ray that is dark nearly all the way is the needle. The position along the scale becomes the value, between `Gauge_MinValue` and `Gauge_MaxValue`.

You tell it where the gauge is with three points, in percent of the picture: `Gauge_Center`, `Gauge_Min` (the lowest mark) and `Gauge_Max` (the highest mark).

## How it connects

It needs the same frames as the other OpenCV parts, 640x360, so they share one video stream: `main.cpp` adds every analyzer to the same `FramePipeline`, which hands each frame to each of them in turn. It reports the reading `value` and the state `above`, with the value as a detail.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

Point the camera at a gauge and set the three points, for example `cam.sh set {{appName}} Gauge_Center 50,50`. The log shows `Needle at ...% of the scale: value ...` once a second, or `No needle found` until the points are right.
