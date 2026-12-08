## What it does

Once a second a neural network, **MobileNetV2**, looks at the middle of the picture and names what it sees: one of the 1000 kinds of things in the ImageNet photo collection, such as "coffee mug", "keyboard" or "studio couch", with a score for how sure it is. Set `Classify_Watch` to one of those names, and the state "Watched thing seen" is on while the model sees it.

It's the app from the Computer vision track, lesson 2, turned into a component: the same model, the same AI accelerator, the same four steps.

## How it works

`Classifier` is an analyzer. Its code follows lesson 2's four steps, which are marked in `classifier.cpp`:

1. **Load the model.** `Classifier::load()` connects to larod, picks the first device in `PREFERRED_DEVICES` the camera has (the ARTPEC-9 or ARTPEC-8 DLPU, or `cpu-tflite` on any camera), and loads `model/classify.tflite`. In the lesson, `main()` did this before anything else. Here it happens on the pipeline's thread, at the first frame: the first load on a camera can take a minute, and the rest of the app, such as the settings page and the other parts, runs meanwhile. If the accelerator isn't powered yet (`LAROD_ERROR_POWER_NOT_AVAILABLE`, right after the camera starts), the lesson waited in a loop; `load()` returns instead, and `analyze()` tries again two seconds later, so the app can still stop at once.
2. **Tensors.** larod allocates the model's input and output, and `map_tensor()` maps them into the app's memory, as in the lesson. The input's shape is read from the model (224x224 RGB), not assumed.
3. **Frames in, RGB out.** `nv12_to_rgb()` is the lesson's conversion, pixel by pixel, with the same BT.601 formulas, written straight into the input tensor. One thing differs. The lesson asked VDO for a 224x224 stream, and the camera cropped the middle of its view to make it square. Here every analyzer shares one 640x360 stream, so `nv12_to_rgb()` takes the middle square of the frame itself, 360x360, and each pixel of the model's picture takes the nearest pixel of that square. The model sees the same middle square as in the lesson. Lesson 3 hands this work to larod's preprocessing; this part keeps the lesson's hand conversion, because showing how it's done is the point of lesson 2.
4. **Read the scores.** `larodRunJob()` runs the model; the output is one score per class, 0 to 255 for 0 to 100%. The three highest are logged as in the lesson, and their names come from `model/classify-labels.txt`, where the line number is the class number.

`Classify_Watch` is lesson 2's last exercise, "watch for one thing": the thing counts as seen when it's among the three best answers and at least `Classify_MinConfidence` percent sure. A label can have several names, such as `dining table, board`; either name matches. The state then waits two steady seconds before it changes, as the other analyzers do.

The model comes with the build, not with your code: the `Dockerfile` downloads it from Google's Coral test data, pinned to a commit and checked by SHA-256, exactly as lesson 2's does. Its files are named `classify*` so they can't clash with another part's model, and `acap-build -a` adds them to the package. Its license is added to the package's `LICENSE`. The manifest asks for the AI accelerator (`deepLearningProcessor`), but doesn't require it: on a camera without one, the model runs on the processor, slowly.

## How it connects

It reports the readings `top` (the best answer's name) and `score` (in percent), and the state `seen`, with the watched name and the score as details. The readings are text and a number: MQTT and Home Assistant show them as they are.

It's the only AI model a solution can have in this version: it can't be combined with the object detectors. It shares the video stream with the parts that don't use a model, such as the OpenCV parts.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

You should see `Using larod device ...`, `Model loaded in ... ms`, `Model input 224x224 RGB, 1 output`, and then, once a second, the three best answers, as in lesson 2: `[2.7 ms] jigsaw puzzle 72% | dining table, board 13% | quilt, comforter, comfort, puff 3%`. Point the camera at something with a clear subject, then watch for it:

```sh
cam.sh set {{appName}} Classify_Watch "coffee mug"
```

Two seconds after it's among the answers, the log says `Seen: coffee mug`.
