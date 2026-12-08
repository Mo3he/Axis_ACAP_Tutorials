# claim CLOCK-STREAMS: Draws a clock on every video stream
# claim CLOCK-FORMAT: Clock_Format changes what the clock shows, without a restart
# claim CLOCK-POSITION: Clock_Position moves the clock without a restart

CLOCK_SIZE = (320, 180)
CLOCK_CORNERS = {"topRight": (0.72, 0.0, 1.0, 0.08), "topLeft": (0.0, 0.0, 0.28, 0.08)}


@pytest.mark.claim("CLOCK-STREAMS")
def test_clock_on_every_stream(started, device):
    mark = device.log_mark(APP)
    frames(device, seconds=2, size=CLOCK_SIZE)
    m = wait_log(device, APP, mark, r"\]: Stream \d+ \((\d+)x(\d+)\): clock is (\d+)x(\d+)", timeout=15)[0]
    assert 0 < int(m.group(3)) < int(m.group(1)) and 0 < int(m.group(4)) < int(m.group(2)), m.string


@pytest.mark.claim("CLOCK-FORMAT")
def test_clock_format(started, params, device):
    mark = device.log_mark(APP)
    params.set(Clock_Format="%H:%M")
    try:
        wait_log(device, APP, mark, r"\]: Clock: '%H:%M' in the \w+ corner", timeout=15)
    finally:
        params.set(Clock_Format="%Y-%m-%d %H:%M:%S")
    assert device.app_status(APP) == "Running"


@pytest.mark.claim("CLOCK-POSITION")
def test_clock_position(started, params, device):
    needs_picture(device)
    params.set(Clock_Position="topRight")
    time.sleep(2)
    before = frames(device, seconds=2, size=CLOCK_SIZE, skip=3)[-1]
    mark = device.log_mark(APP)
    params.set(Clock_Position="topLeft")
    wait_log(device, APP, mark, r"\]: Clock: .* in the topLeft corner", timeout=10)
    time.sleep(2)
    after = frames(device, seconds=2, size=CLOCK_SIZE, skip=3)[-1]
    moved = {c: difference(before, after, CLOCK_SIZE, box) for c, box in CLOCK_CORNERS.items()}
    quiet = difference(before, after, CLOCK_SIZE, (0.3, 0.4, 0.7, 0.6))
    params.set(Clock_Position="topRight")
    assert min(moved.values()) > max(8, 2 * quiet), f"clock moved: {moved}, middle {quiet:.1f}"
