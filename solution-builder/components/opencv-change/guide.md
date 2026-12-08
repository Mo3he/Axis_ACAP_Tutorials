## What it does

Once a second it compares an area of the picture with how it looked when it was normal, and counts how much of it is different. While that's at least `Change_MinChange` percent, the state "Area changed" is on: a door left open, a shelf emptied, a camera turned or covered.

It's the app from the OpenCV track, lesson 4, turned into a component.

## How it works

`AreaChange` is an analyzer. The first time, it saves the whole gray picture as the reference, in the app's own folder, with `app.storage()`: the file stays when the app is upgraded, and goes when it's removed. Then, every second, `cv::absdiff()` gives the difference of each pixel from the reference, `cv::threshold()` marks the ones that differ by more than 30, and `cv::countNonZero()` counts them.

Set `Change_NewReference` to `yes` while the area looks as it should, and it saves a new reference. It then sets the setting back to `no` itself, with `app.set_param()`, as the color check saves a learned color.

## How it connects

It shares the video stream with the other OpenCV parts. It reports the reading `percent` and the state `changed`, with the percentage as a detail.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh set {{appName}} Change_NewReference yes
cam.sh logs {{appName}}
```

The log says `Saved this view as the reference`, then how much of the area differs, once a second. Put something in the area: two seconds later it says `The area changed`.
