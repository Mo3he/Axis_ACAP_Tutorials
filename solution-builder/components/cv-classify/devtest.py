# claim CLASSIFY-MODEL: Loads lesson 2's model on the chip's AI accelerator (the CPU elsewhere)
# claim CLASSIFY-TOP3: Logs the three most likely labels, best first, about once a second
# claim CLASSIFY-WATCH: The watched thing's state follows Classify_Watch, without a restart

CLASSIFY_LINE = r"\]: \[([\d.]+) ms\] (.+ \d+% \| .+ \d+% \| .+ \d+%)$"
CLASSIFY_DEVICES = {"artpec-9": "a9-dlpu-tflite", "artpec-8": "axis-a8-dlpu-tflite"}


def classify_top(line):
    """[(label, percent)] of one log line, best first."""
    return [(p.rsplit(" ", 1)[0], int(p.rsplit(" ", 1)[1].rstrip("%"))) for p in line.split(" | ")]


@pytest.mark.claim("CLASSIFY-MODEL")
def test_classify_model_loaded(started, device):
    needs_video(device)
    soc = device.param("root.Properties.System.Soc", "").lower()
    want = next((d for chip, d in CLASSIFY_DEVICES.items() if chip in soc), "cpu-tflite")
    used = wait_log(device, APP, started, r"\]: Using larod device (\S+)", timeout=60)[-1].group(1)
    assert used == want, f"{soc}: used {used}, expected {want}"
    wait_log(device, APP, started, r"\]: Model loaded in \d+ ms", timeout=180)
    wait_log(device, APP, started, r"\]: Model input 224x224 RGB, 1 output\b", timeout=30)


@pytest.mark.claim("CLASSIFY-TOP3")
def test_classify_top_three(started, device):
    needs_video(device)
    wait_log(device, APP, started, CLASSIFY_LINE, timeout=180)
    mark = device.log_mark(APP)
    time.sleep(10)
    lines = log_matches(device, APP, mark, CLASSIFY_LINE)
    assert 5 <= len(lines) <= 12, f"{len(lines)} lines in 10 s, expected about one a second"
    for m in lines:
        scores = [s for _, s in classify_top(m.group(2))]
        assert scores == sorted(scores, reverse=True) and all(0 <= s <= 100 for s in scores), m.string


@pytest.mark.claim("CLASSIFY-WATCH")
def test_classify_watch(started, params, device):
    needs_picture(device)
    wait_log(device, APP, started, CLASSIFY_LINE, timeout=180)
    mark = device.log_mark(APP)
    line = wait_log(device, APP, mark, CLASSIFY_LINE, timeout=10)[0]
    # The best answer now, by its first name ("dining table, board": "dining table").
    name = classify_top(line.group(2))[0][0].split(",")[0]
    try:
        mark = device.log_mark(APP)
        params.set(Classify_Watch=name, Classify_MinConfidence=1)
        wait_log(device, APP, mark, rf"\]: Watching for {re.escape(name)}$", timeout=10)
        wait_log(device, APP, mark, rf"\]: Seen: {re.escape(name)}$", timeout=30)
        mark = device.log_mark(APP)
        params.set(Classify_Watch="devtest no such thing")
        wait_log(device, APP, mark, r"\]: No longer seen: devtest no such thing", timeout=20)
    finally:
        params.set(Classify_Watch="", Classify_MinConfidence=50)
