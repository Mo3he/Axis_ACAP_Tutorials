# claim CUSTOM-MODEL: Loads lesson 5's model built for the camera's chip (the CPU runs one elsewhere), and checks its output against the labels
# claim CUSTOM-OBJECTS: Logs what the model finds, with boxes inside the picture, about once a second

CUSTOM_LINE = r"\]: \[([\d.]+) ms\] (\d+) objects?: (.+)"
CUSTOM_OBJECT = re.compile(r"(hardhat|no-hardhat) (\d+)% at x ([\d.]+)-([\d.]+) y ([\d.]+)-([\d.]+)$")
CUSTOM_MODELS = {"artpec-9": ("a9-dlpu-tflite", "artpec9"), "artpec-8": ("axis-a8-dlpu-tflite", "artpec8")}


@pytest.mark.claim("CUSTOM-MODEL")
def test_custom_model_for_the_chip(started, device):
    needs_video(device)
    soc = device.param("root.Properties.System.Soc", "").lower()
    want = next((v for chip, v in CUSTOM_MODELS.items() if chip in soc), None)
    m = wait_log(device, APP, started, r"\]: Using larod device (\S+) with model/custom-(artpec[89])\.tflite", 60)[-1]
    if want:
        assert m.groups() == want, f"{soc}: {m.groups()}, expected {want}"
    else:
        assert m.group(1) == "cpu-tflite", f"{soc}: {m.groups()}"
    wait_log(device, APP, started, r"\]: Model loaded in \d+ ms", timeout=180)
    wait_log(device, APP, started, r"\]: Model input 416x416 RGB")
    out = wait_log(device, APP, started, r"\]: Output: (\d+) candidates x \(5 \+ (\d+) classes\)")[0]
    assert int(out.group(2)) == 2, f"the sample knows hardhat and no-hardhat: {out.string}"
    wait_log(device, APP, started, r"\]: Frames: \d+x\d+ NV12, row pitch \d+; the model sees the middle \d+x\d+",
             timeout=30)


@pytest.mark.claim("CUSTOM-OBJECTS")
def test_custom_objects_with_boxes(started, params, device):
    needs_video(device)
    params.set(Custom_MinConfidence=40)
    wait_log(device, APP, started, CUSTOM_LINE, timeout=180)
    mark = device.log_mark(APP)
    time.sleep(10)
    lines = log_matches(device, APP, mark, CUSTOM_LINE)
    assert 3 <= len(lines) <= 12, f"{len(lines)} lines in 10 s, expected about one a second"
    for m in lines:
        n, text = int(m.group(2)), m.group(3).strip()
        if n == 0:
            assert text == "none above the minimum confidence", m.string
            continue
        found = [CUSTOM_OBJECT.match(part) for part in text.split("; ")]
        assert len(found) == n and all(found), m.string
        for f in found:
            x0, x1, y0, y1 = map(float, f.groups()[2:])
            assert int(f.group(2)) >= 40 and 0 <= x0 <= x1 <= 1 and 0 <= y0 <= y1 <= 1, m.string
    assert not log_matches(device, APP, started, CRASH)
