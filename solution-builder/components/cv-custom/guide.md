## What it does

Five times a second a YOLOv5 model looks at the middle of the picture and finds the things **you** trained it on, and where they are. As it comes, it's the Computer vision track's sample from lesson 5: it finds `hardhat` (a head with a hard hat) and `no-hardhat` (a head without one). Objects at least `Custom_MinConfidence` percent sure are reported, in the same `Detections` message as the object detector's, so every part that uses detections works with your model too.

It's the app from the Computer vision track, lesson 5, turned into a component. Lesson 5 is also where you train your own model: this part is where you put it to work.

## How it works

`CustomDetector` is an analyzer. The model, preprocessing and jobs are lesson 3's, as in the object detector part: `CustomDetector::load()` does them at the first frame, on the pipeline's thread, and larod's preprocessing crops the middle square of the 640x360 frame and scales it to the model's 416x416. Two things come from lesson 5:

- **A model per chip.** ARTPEC-8 and ARTPEC-9 need slightly different YOLOv5 models, so the app carries one of each, `model/custom-artpec8.tflite` and `model/custom-artpec9.tflite`. `load()` goes through `DEVICES`, lesson 5's table of larod devices and the model for each, and takes the first device the camera has *and* that has a model in `model/`. The CPU can run either, slowly. Next to each model, a `.txt` file holds the two numbers the export step wrote: the output's **scale** and **zero point**.
- **The output is one big table.** YOLOv5 has no post-processing built in: for a 416x416 picture it always returns 10647 candidate boxes, each a row of `5 + classes` bytes. `CustomDetector::parse_yolo()` is the lesson's `parse_yolo()`, in C++: it **dequantizes** each byte (`(byte - zero_point) * scale`), **filters** the candidates by objectness times the best class score, and does **non-maximum suppression** (NMS): of boxes of the same class that overlap by more than 45% (`iou()`), only the best is kept.

As in the object detector, the boxes become fractions of the whole picture, from its top left corner, and the part also sends the reading `count` and logs the lesson's line once a second.

### Use your own model

The `Dockerfile` downloads the sample models from the tutorial's repository, pinned to a commit and checked by SHA-256, and names them `custom-*` so they can't clash with another part's model. To use your own, train and export it as in lesson 5 (`./train.sh train artpec9` and `./train.sh export artpec9` in `train/`), then copy its files into this app, with the names the app looks for:

```sh
mkdir -p app/model
cp train/out/artpec9.tflite app/model/custom-artpec9.tflite
cp train/out/artpec9.txt app/model/custom-artpec9.txt
cp train/out/labels.txt app/model/custom-labels.txt
```

The `Dockerfile` copies `app/` after the download, so your files replace the sample's. Train and export for ARTPEC-8 too if you have both kinds of camera, and copy those files the same way. If you only have one kind, remove the other chip's two names from the `for` line and the `SHA256SUMS` line in the `Dockerfile`, and its two `-a` lines from the `acap-build` line: as lesson 5 warns, a sample model left next to your labels would run on that chip and give nonsense. The app at least notices when a model's output doesn't fit `custom-labels.txt`, and stops with `The model's output doesn't match the ... labels`. Your model is made from YOLOv5, so the AGPL notice in the package's `LICENSE` still applies; change the lines about the training data, in the `LICENSE` step of the `Dockerfile`, to describe yours.

## How it connects

It sends `Detections`, like the object detector, so the count-and-hold rule and the overlays work with it unchanged: set the kind of object it counts to one of your labels, such as `no-hardhat`. It's the only AI model a solution can have in this version: it can't be combined with the object detector or the classifier.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

You should see `Using larod device a9-dlpu-tflite with model/custom-artpec9.tflite` (or the ARTPEC-8 one), `Model loaded in ... ms`, `Model input 416x416 RGB`, `Output: 10647 candidates x (5 + 2 classes), ...`, and then, once a second, what it finds: `[34.0 ms] 1 object: no-hardhat 71% at x 0.41-0.52 y 0.20-0.41`. An empty room logs `0 objects`, as in the lesson.
