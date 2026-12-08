## What it does

Once a second it measures the picture: how bright it is (0 to 255), the color in its middle, and how much of it is edges, the outlines of things. While the brightness is below `Measure_DarkBelow`, the state "Picture is dark" is on: the lights went out, or the camera was covered.

These are the measurements of the OpenCV track, lesson 1.

## How it works

`PictureMeasure` is an analyzer. It wraps the frame in `cv::Mat` images without copying anything, as lesson 1 shows: the Y plane is a gray picture, the UV plane holds the color. `cv::mean()` gives the brightness; only a 40x40 square in the middle is turned into color, with `cv::cvtColorTwoPlane()`, for the center color; `cv::Canny()` marks the edges.

## How it connects

It shares the video stream with the other OpenCV parts, and reports three readings, `brightness`, `center_color` and `edges`, and the state `dark`.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

The log shows `brightness ... center #...... edges ...%` once a second. Cover the lens: the brightness drops, and two seconds later the log says `The picture is dark`.
