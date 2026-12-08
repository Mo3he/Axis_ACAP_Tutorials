# claim BOXES-DRAWN: Draws a box for every object the detector reports
# claim BOXES-LABELS: Boxes_Labels limits the boxes to the chosen objects, without a restart


def detected_something(device, mark):
    """True once the detector logs an object; skips if it sees nothing."""
    lines = wait_log(device, APP, mark, r"\]: \[[\d.]+ ms\] \d+ objects?: ", timeout=60, count=5)
    if not any(re.search(r"\] [1-9]\d* objects?: ", m.string) for m in lines):
        pytest.skip("the detector sees nothing in this camera's view")


@pytest.mark.claim("BOXES-DRAWN")
def test_boxes_drawn(started, device):
    detected_something(device, started)
    wait_log(device, APP, started, r"\]: Boxes: [1-9]\d* drawn: ", timeout=30)


@pytest.mark.claim("BOXES-LABELS")
def test_boxes_labels(started, params, device):
    mark = device.log_mark(APP)
    detected_something(device, mark)
    wait_log(device, APP, started, r"\]: Boxes: [1-9]\d* drawn: ", timeout=30)
    mark = device.log_mark(APP)
    params.set(Boxes_Labels="no-such-object")
    try:
        wait_log(device, APP, mark, r"\]: Boxes: 0 drawn", timeout=20)
    finally:
        params.set(Boxes_Labels="")
