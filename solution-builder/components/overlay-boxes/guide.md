## What it does

Draws a box around every object the detector finds, on the live video, in every stream and recording. People get green boxes, everything else yellow. `Boxes_MinScore` hides objects the detector isn't sure of, and `Boxes_Labels` limits the boxes to the objects you care about, such as `person`.

It's the drawing half of the Overlays track, lesson 4. The detecting half, the model on the AI accelerator, is a part of its own here: the object detector.

## How it works

Lesson 4 uses the camera's **Bounding Box API** (`bbox.h`) instead of Axoverlay 2, and so does `OverlayBoxes`:

- The constructor opens a bbox session on a view with `bbox_view_new()`: the same view the detector looks at, `Video_Camera`. It switches to frame-normalized coordinates, so (0, 0) is the top left of the picture and (1, 1) the bottom right, and picks the outline style and the medium line. It makes the two colors once, because making a color is slow and switching between them is fast.
- `draw()` does what lesson 4's loop does for each frame: `bbox_clear()`, then `bbox_color()` and `bbox_rectangle()` for every object above the minimum score, then `bbox_commit()` to show them all at once. The camera draws them in every stream, at every size: there is no overlay per stream and no Cairo.
- bbox draws shapes, not text, so the labels can't go on the video. `draw()` logs them instead, when the number of boxes changes: `Boxes: 2 drawn: person 87%, car 61%`.

Two things are new compared with the lesson:

- **Boxes arrive as messages.** In the lesson, the drawing code sat in the detector's loop and used the model's output directly. Here the detector posts a `Detections` message: a list of objects, each with a label, a score and a box. `on_message()` keeps the newest list from each detector and calls `draw()`. The positions are fractions of the whole picture, from its top left corner, exactly what bbox wants. The detector looks at the middle square of the picture, as in the computer vision track, and turns the model's boxes into fractions of the whole picture before it posts them; lesson 4 instead squeezes the whole picture into the model, and explains why either way the boxes must be fractions of what the video shows.
- **Quiet detectors.** The lesson drew on every frame, so old boxes never stayed. Here a detector could stop, or slow down, and its last boxes would stay on the video. So `on_tick()` checks twice a second and takes away boxes older than 2 seconds.

## How it connects

It is a **sink** that needs a part that finds objects. The detector runs on the video pipeline's thread; its results reach `OverlayBoxes` on the main thread, through `app.post()`. Like readings, only the newest `Detections` is kept while the main loop is busy, so a slow main loop draws fewer times but never falls behind.

The manifest gets the `video` group, which bbox needs. bbox works on ARTPEC-7, -8 and -9 and on Ambarella CV25 and CV75 chips, which have no Axoverlay. On AXIS OS 11 the camera has bbox, but apps can't open it (`Could not start the Bounding Box API: Resource temporarily unavailable`), so the app needs AXIS OS 12.10.68 or later; lesson 4's `legacy/` folder draws the same boxes on AXIS OS 11.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

Point the camera at people or things, and open the live view: the boxes follow them. Draw only people, and only those the detector is sure of:

```sh
cam.sh set {{appName}} Boxes_Labels person
cam.sh set {{appName}} Boxes_MinScore 70
```
