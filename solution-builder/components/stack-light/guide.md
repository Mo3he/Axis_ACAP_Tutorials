## What it does

It watches a stack light, the tower of lamps on a machine, and says which lamp is lit and whether it blinks. You tell it where each lamp is with a box, in percent of the picture, top lamp first. A lamp counts as lit when it is clearly brighter than the others (`Light_MinContrast` times brighter). It reads up to three lamps.

It's the lamp reading of Industrial lesson 4, turned into a component. The lesson also serves the result over OPC UA. Here, the result goes to whichever sinks you add.

## How it works

`StackLight` is an **analyzer**, like the color check and the gauge reader. For every frame it does what lesson 4 does:

- `measure()` turns each lamp's box into color and takes its brightness and hue. A pixel with two of red, green and blue at the top is too bright to have a color, so the hue comes from the other pixels.
- `lit_lamp()` picks the lamp that is clearly the brightest in one frame, or none.
- `decide()` looks at the last four seconds of frames. One lamp that goes on and off at least twice is *blinking*. A lamp that has been the same for the last second is *steady* (or *off*). When the frames disagree, the earlier answer stands.
- The color check compares the lit lamp's hue with its name. If a lamp called green looks red, the log says to check the lamp boxes. In black and white (night mode) the log says the picture has no color.

It decides only after it has seen four seconds, so it reports nothing in that time.

## How it connects

It reports through `app.post()`, like every analyzer:

- The readings `lamp` (the lit lamp's name, or `off`) and `contrast` (how many times brighter it is than the next lamp).
- The states `lamp1`, `lamp2` and `lamp3`: the lamp is lit. At run time the state's label is the lamp's name, such as `red lit`, and it carries the details `name` and `blinking`.
- The state `blinking`: the lit lamp blinks.

The names come from `Light_Names`, top lamp first, such as `red,amber,green`. A change of `Light_Lamps`, `Light_Names` or `Light_MinContrast` takes effect at once, with no restart. More than three boxes: the log says so, and the extra ones are ignored.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

Point the camera at a stack light and set the boxes so each one sits inside a lamp, for example `cam.sh set {{appName}} Light_Lamps "45,15,10,18;45,38,10,18;45,61,10,18"`. For the first four seconds the log says nothing about the lamps. Then it says what it sees, and says it again only when that changes:

```text
Stack light: off
Stack light: green, steady
Stack light: green, blinking
```

With the log part added, each state change is a line such as `State: green lit on (blinking no, name green)` or `State: Lamp blinking on`.

If your lit lamp is not much brighter than the others in the picture, lower `Light_MinContrast`. A lamp called green that looks red gives `The green lamp looks the wrong color (hue ... degrees): check the lamp boxes`.
