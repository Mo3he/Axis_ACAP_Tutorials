## What it does

Draws the date and time in a corner of the video, in a dark, see-through box: in the live view, in recordings, in every stream at every size.

It's the clock from the Overlays track, lesson 1, with two settings added: what to show (`Clock_Format`) and where (`Clock_Position`).

## How it works

`OverlayClock` is lesson 1's `main.c`, turned into a class. The steps are the same:

1. **Connect, and listen for streams.** The constructor asks VDO for stream 0, the stream that never carries video but reports other streams starting and stopping, with the filter `overlay`. `g_io_add_watch()` makes the main loop call `on_stream_event()` when VDO has news.
2. **One overlay per stream.** `add_overlay()` makes an overlay sized as a fraction of *that* stream (30% of its width), placed with a position and an anchor point: `topRight` is position (1, -1) and anchor (1, 0), as in the lesson. `axo_get_aligned_size()` rounds the size up to what the hardware wants.
3. **Draw, then hand it over.** `update()` gets a free buffer with `axo_get_buffer()`, draws in an ordinary Cairo surface with `draw()`, copies it into the buffer and submits it.
4. **Redraw when the text changes.** Five times a second, `on_tick()` formats the time; only when the text differs from what's shown does it draw a new picture. With `%H:%M` that's once a minute.

What's new compared with the lesson:

- **The format.** `now_text()` formats the time with `strftime()`, the C function, so `Clock_Format` takes the same codes: `%H:%M:%S` for the time, `%Y-%m-%d` for the date, `%A` for the day's name. A date and time is longer than the lesson's `17:47:58`, so `draw()` makes the font smaller until the text fits the box.
- **The corner.** A new `Clock_Position` can't move an existing overlay here; `on_settings()` removes the overlays and makes them again in the new corner, as the text panel does.
- **Sharing Axoverlay.** The lesson calls `axo_start()` at the start of `main()` and `axo_stop()` at the end. But `axo_stop()` removes *every* overlay of the program, including another part's, such as the text panel's. So each part that draws holds an `OverlayService` (in `overlay_service.h`): the first one starts Axoverlay, the last one to go stops it. Each part still has its own overlays, so the clock and the panel can sit in different corners.

## How it connects

The clock needs nothing from the other parts: it is a **sink** that ignores every message (`on_message()` is empty). Being a sink still gives it what it needs from the app: the settings, in `on_settings()`, on the main thread, the only thread that may use Axoverlay; and its place in the stop order, after the parts that produce results.

The manifest gets `"overlay": { "enabled": true, "required": true }`, and the app needs AXIS OS 12.10.68 or later and an ARTPEC chip, as Axoverlay 2 does. On AXIS OS 11, lesson 1's `legacy/` folder has the same clock written with the older axoverlay API.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
cam.sh logs {{appName}}
```

The log has a `Stream ... clock is ...` line for each stream. Open the live view: the date and time are in the top right corner. Change them while the app runs:

```sh
cam.sh set {{appName}} Clock_Format "%H:%M"
cam.sh set {{appName}} Clock_Position bottomLeft
```
