# claim GRAPHICS-STREAMS: Draws the graph panel on every video stream, for a number reading
# claim GRAPHICS-POSITION: Graphics_Position moves the panel without a restart

GRAPHICS_SIZE = (320, 180)
GRAPHICS_CORNERS = {"bottomRight": (0.7, 0.82, 1.0, 1.0), "topLeft": (0.0, 0.0, 0.3, 0.18)}


@pytest.mark.claim("GRAPHICS-STREAMS")
def test_graphics_on_every_stream(started, device):
    wait_log(device, APP, started, r"\]: Graphics: showing .+ \(\S+/\S+\)", timeout=60)
    mark = device.log_mark(APP)
    frames(device, seconds=2, size=GRAPHICS_SIZE)
    m = wait_log(device, APP, mark, r"\]: Stream \d+ \((\d+)x(\d+)\): graphics are (\d+)x(\d+)", timeout=15)[0]
    assert 0 < int(m.group(3)) < int(m.group(1)) and 0 < int(m.group(4)) < int(m.group(2)), m.string


@pytest.mark.claim("GRAPHICS-POSITION")
def test_graphics_position(started, params, device):
    needs_picture(device)
    params.set(Graphics_Position="bottomRight")
    time.sleep(2)
    before = frames(device, seconds=2, size=GRAPHICS_SIZE, skip=3)[-1]
    params.set(Graphics_Position="topLeft")
    time.sleep(4)
    after = frames(device, seconds=2, size=GRAPHICS_SIZE, skip=3)[-1]
    moved = {c: difference(before, after, GRAPHICS_SIZE, box) for c, box in GRAPHICS_CORNERS.items()}
    quiet = difference(before, after, GRAPHICS_SIZE, (0.35, 0.4, 0.65, 0.6))
    params.set(Graphics_Position="bottomRight")
    assert min(moved.values()) > max(8, 2 * quiet), f"panel moved: {moved}, middle {quiet:.1f}"
