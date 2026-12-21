# claim OVERLAY-PANEL: Shows a panel on every video stream
# claim OVERLAY-POSITION: Overlay_Position moves the panel without a restart

OVERLAY_SIZE = (320, 180)
OVERLAY_CORNERS = {"bottomLeft": (0.0, 0.8, 0.25, 1.0), "topRight": (0.75, 0.0, 1.0, 0.2)}


@pytest.mark.claim("OVERLAY-PANEL")
def test_overlay_panel_on_every_stream(started, device):
    mark = device.log_mark(APP)
    frames(device, seconds=2, size=OVERLAY_SIZE, new_stream=True)
    m = wait_log(device, APP, mark, r"\]: Stream \d+ \((\d+)x(\d+)\): panel is (\d+)x(\d+)", timeout=15)[0]
    assert 0 < int(m.group(3)) < int(m.group(1)) and 0 < int(m.group(4)) < int(m.group(2)), m.string


@pytest.mark.claim("OVERLAY-POSITION")
def test_overlay_position_moves_the_panel(started, params, device):
    needs_picture(device)
    params.set(Overlay_Position="bottomLeft", Overlay_BackgroundOpacity=100)
    time.sleep(2)
    before = frames(device, seconds=2, size=OVERLAY_SIZE, skip=3)[-1]
    mark = device.log_mark(APP)
    params.set(Overlay_Position="topRight")
    wait_log(device, APP, mark, r"\]: Settings changed", timeout=10)
    time.sleep(2)
    after = frames(device, seconds=2, size=OVERLAY_SIZE, skip=3)[-1]
    moved = {c: difference(before, after, OVERLAY_SIZE, box) for c, box in OVERLAY_CORNERS.items()}
    quiet = difference(before, after, OVERLAY_SIZE, (0.3, 0.4, 0.7, 0.6))
    params.set(Overlay_Position="bottomLeft", Overlay_BackgroundOpacity=60)
    assert min(moved.values()) > max(8, 2 * quiet), f"panel moved: {moved}, middle {quiet:.1f}"
