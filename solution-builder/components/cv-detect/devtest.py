# claim DETECT-MODEL: Loads lesson 3's model on the chip's AI accelerator (the CPU elsewhere), with larod preprocessing of the middle square
# claim DETECT-OBJECTS: Logs the objects found, with boxes inside the picture, about once a second
# claim DETECT-CONFIDENCE: Detect_MinConfidence decides which objects are reported, without a restart

DETECT_LINE = r"\]: \[([\d.]+) ms\] (\d+) objects?: (.+)"
DETECT_OBJECT = re.compile(r"(.+?) (\d+)% at x ([\d.]+)-([\d.]+) y ([\d.]+)-([\d.]+)$")
DETECT_DEVICES = {"artpec-9": "a9-dlpu-tflite", "artpec-8": "axis-a8-dlpu-tflite"}


def detect_objects(m):
    """[(label, percent, x0, x1, y0, y1)] of one log line."""
    n, text = int(m.group(2)), m.group(3).strip()
    if n == 0:
        assert text == "none above the minimum confidence", m.string
        return []
    found = [DETECT_OBJECT.match(part) for part in text.split("; ")]
    assert len(found) == n and all(found), f"{n} objects in {m.string}"
    return [(f.group(1), int(f.group(2)), *map(float, f.groups()[2:])) for f in found]


def detect_lines(device, seconds):
    mark = device.log_mark(APP)
    time.sleep(seconds)
    return log_matches(device, APP, mark, DETECT_LINE)


@pytest.mark.claim("DETECT-MODEL")
def test_detect_model_loaded(started, device):
    needs_video(device)
    soc = device.param("root.Properties.System.Soc", "").lower()
    want = next((d for chip, d in DETECT_DEVICES.items() if chip in soc), "cpu-tflite")
    used = wait_log(device, APP, started, r"\]: Using larod device (\S+)", timeout=60)[-1].group(1)
    assert used == want, f"{soc}: used {used}, expected {want}"
    wait_log(device, APP, started, r"\]: Model loaded in \d+ ms", timeout=180)
    wait_log(device, APP, started, r"\]: Model input 300x300 RGB")
    wait_log(device, APP, started, r"\]: Frames: \d+x\d+ NV12, row pitch \d+; the model sees the middle \d+x\d+",
             timeout=30)


@pytest.mark.claim("DETECT-OBJECTS")
def test_detect_objects_with_boxes(started, params, device):
    needs_video(device)
    params.set(Detect_MinConfidence=50)
    wait_log(device, APP, started, DETECT_LINE, timeout=180)
    lines = detect_lines(device, 10)
    assert 3 <= len(lines) <= 12, f"{len(lines)} lines in 10 s, expected about one a second"
    for m in lines:
        for label, pct, x0, x1, y0, y1 in detect_objects(m):
            assert pct >= 50, f"{label} {pct}% reported with Detect_MinConfidence 50"
            # Fractions of the whole picture; the model sees its middle square.
            assert 0 <= x0 <= x1 <= 1 and 0 <= y0 <= y1 <= 1, m.string
            assert 0.2 <= x0 and x1 <= 0.8, f"box outside the middle square: {m.string}"
    assert not log_matches(device, APP, started, CRASH)


@pytest.mark.claim("DETECT-CONFIDENCE")
def test_detect_min_confidence(started, params, device):
    needs_picture(device)
    wait_log(device, APP, started, DETECT_LINE, timeout=180)
    try:
        params.set(Detect_MinConfidence=1)
        time.sleep(3)
        low = [detect_objects(m) for m in detect_lines(device, 5)]
        params.set(Detect_MinConfidence=99)
        time.sleep(3)
        high = [detect_objects(m) for m in detect_lines(device, 5)]
    finally:
        params.set(Detect_MinConfidence=50)
    assert low and high, "no detection lines"
    assert all(o[1] >= 99 for line in high for o in line), f"below 99% reported: {high}"
    assert max(map(len, low)) > 0, "nothing at all above 1%: the model found no candidates"
    assert max(map(len, low)) >= max(map(len, high)), f"fewer objects at 1% ({low}) than at 99% ({high})"
