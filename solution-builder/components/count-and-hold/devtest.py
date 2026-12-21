# claim COUNT-START: Logs what it watches for at the start, with the four settings
# claim COUNT-PRESENT: Present goes on at once when enough objects of the chosen kind are in view, and off after Count_HoldSeconds
# claim COUNT-KIND: Only the chosen kind of object counts

# Common things in a camera's view, and the sample of lesson 5; with every
# minimum confidence at 1%, a detector reports at least one of them in
# nearly any scene.
COUNT_CANDIDATES = ("person", "chair", "couch", "potted plant", "tv", "book", "car", "dining table", "bed",
                    "bottle", "cup", "clock", "laptop", "bench", "vase", "refrigerator", "sink", "truck",
                    "hardhat", "no-hardhat")
COUNT_DEFAULTS = {"Count_Object": "person", "Count_MinConfidence": 50, "Count_MinCount": 1, "Count_HoldSeconds": 3}
DETECTOR_DEFAULTS = {"Detect_MinConfidence": 50, "Custom_MinConfidence": 40, "Scene_MinConfidence": 50}


@pytest.fixture
def counting(params, started, device):
    """Every minimum confidence at 1%, the detector's too; put back afterwards."""
    names = {k.split(".")[-1] for k in params.all()}
    if any(k in names for k in DETECTOR_DEFAULTS if k != "Scene_MinConfidence"):
        wait_log(device, APP, started, r"\]: Model loaded in \d+ ms", timeout=180)
    detector = {k: 1 for k in DETECTOR_DEFAULTS if k in names}
    params.set(Count_MinConfidence=1, Count_MinCount=1, Count_HoldSeconds=1, **detector)
    yield params
    params.set(**COUNT_DEFAULTS, **{k: DETECTOR_DEFAULTS[k] for k in detector})


def count_something(params, device):
    """Sets Count_Object to something in view; returns (object, count)."""
    for obj in COUNT_CANDIDATES:
        mark = device.log_mark(APP)
        params.set(Count_Object=obj)
        try:
            m = wait_log(device, APP, mark, rf"\]: (\d+) {re.escape(obj)} in view \(best \d+%\): present", timeout=6)[0]
            return obj, int(m.group(1))
        except AssertionError:
            continue
    pytest.skip(f"none of {', '.join(COUNT_CANDIDATES)} recognised in {device.model}'s view, even at 1%")


@pytest.mark.claim("COUNT-START")
def test_count_watching(started, params, device):
    # The recipe may start with another object, such as no-hardhat.
    obj = params.get("Count_Object")
    wait_log(device, APP, started, rf"\]: Watching for {re.escape(obj)} \(at least 1, 50% sure, held 3 s\)", timeout=30)


@pytest.mark.claim("COUNT-PRESENT")
def test_count_present_on_and_off(counting, device):
    needs_picture(device)
    obj, count = count_something(counting, device)
    assert count >= 1
    mark = device.log_mark(APP)
    counting.set(Count_MinCount=50)
    wait_log(device, APP, mark, rf"\]: No {re.escape(obj)} for 1 s: not present", timeout=15)


@pytest.mark.claim("COUNT-KIND")
def test_count_only_the_chosen_kind(counting, device):
    needs_video(device)
    counting.set(Count_Object="devtest-no-such-object", Count_HoldSeconds=0)
    time.sleep(3)
    mark = device.log_mark(APP)
    time.sleep(5)
    assert not log_matches(device, APP, mark, r"\]: \d+ .* in view .*: present"), "present for an unknown kind"
