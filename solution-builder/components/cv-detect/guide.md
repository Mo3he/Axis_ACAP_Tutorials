## What it does

Five times a second a neural network, **SSD MobileNet v2**, looks at the middle of the picture and finds the things it knows: people, cars, bicycles, dogs, chairs and 70 more kinds of everyday objects from the COCO dataset. For each one it says what it is, how sure it is, and where it is, as a box. Objects at least `Detect_MinConfidence` percent sure are reported.

It's the app from the Computer vision track, lesson 3, turned into a component: the same model, the same preprocessing, the same four lists.

## How it works

`ObjectDetector` is an analyzer. `ObjectDetector::load()` does what lesson 3's `main()` did before its frame loop, at the first frame, on the pipeline's thread (the first load can take a minute; the rest of the app runs meanwhile):

1. **The model**, as in lesson 2: the first larod device in `PREFERRED_DEVICES` the camera has, and `model/detect.tflite`. If the accelerator isn't powered yet, `load()` returns and is tried again two seconds later.
2. **The preprocessing model.** Instead of converting pixels itself, as lesson 2 did, the app describes the conversion in a `larodMap` (NV12 frame in, RGB picture of the model's size out) and loads it on `cpu-proc`, larod's image processor, as a "model" with no file (`-1`).
3. **Two jobs, chained by their tensors**: the preprocessing's output tensor is the model's input tensor, so the RGB picture is written once, straight where the model reads it.

One thing differs from the lesson. The lesson asked VDO for a 300x300 stream, and the camera cropped the middle of its wide view to make it square. Here every analyzer shares one 640x360 stream, so the crop is larod's job: the preprocessing job gets an `image.input.crop` setting, the middle 360x360 square, and scales it to 300x300. The model sees what it saw in the lesson.

Then, for each frame, `analyze()` copies the NV12 frame into the preprocessing's input (`memcpy`, as in the lesson), runs both jobs with `larodRunJob()`, and reads the model's four lists: boxes, classes, scores and how many are valid. This model returns ordinary floating-point numbers: its last layer did the post-processing.

What's new is how it reports. The lesson logged what it found; this part sends a `Detections` message with every object: its label, score and box. The lesson's boxes were fractions of the square the model saw; the message's are fractions of the **whole** picture, from its top left corner, so a part that draws them doesn't need to know about the crop. It also sends the reading `count`, how many objects it found, and logs the lesson's line once a second.

The model comes with the build: the `Dockerfile` downloads it from Google's Coral test data, pinned to a commit and checked by SHA-256, exactly as lesson 3's does, and `acap-build -a` adds `model/detect.tflite` and `model/detect-labels.txt` to the package. Its license is added to the package's `LICENSE`.

## How it connects

`Detections` are like readings: they change all the time, so the app keeps only the newest one, and a part that is slow to read them misses some frames, not the latest. No sink you've met so far uses them; a rule such as **Count and hold** turns them into a count and an on/off state, and an overlay can draw their boxes on the video. The reading `count` reaches every sink, like any reading.

It's the only AI model a solution can have in this version: it can't be combined with the classifier or your own detector. It shares the video stream with the parts that don't use a model.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

You should see `Using larod device ...`, `Model loaded in ... ms`, `Model input 300x300 RGB`, `Frames: 640x360 NV12, row pitch 640; the model sees the middle 360x360`, and then, once a second, the lesson's line: `[12.1 ms] 2 objects: couch 56% at x 0.34-0.65 y 0.28-0.58; ...`. Walk into the middle of the view and you appear as `person`. Lower values show more objects, and more mistakes:

```sh
cam.sh set {{appName}} Detect_MinConfidence 30
```
