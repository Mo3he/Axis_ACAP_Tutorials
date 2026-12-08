# claim SOL-START: Starts and runs without errors
# claim SOL-STOP: Stops cleanly and quickly when the camera stops it


@pytest.mark.claim("SOL-START")
def test_starts(started, device):
    wait_log(device, APP, started, r"\]: Running", timeout=30)
    assert not log_matches(device, APP, started, CRASH)


@pytest.mark.claim("SOL-STOP")
def test_stops_cleanly(started, device):
    wait_log(device, APP, started, r"\]: Running", timeout=30)
    # The first load of a model on a camera can take a minute, and stopping
    # waits for it: test the stop once every part is ready.
    for pattern in READY:
        wait_log(device, APP, started, pattern, timeout=120)
    mark = device.log_mark(APP)
    t0 = time.monotonic()
    device.app_control("stop", APP)
    try:
        wait_log(device, APP, mark, r"\]: Stopped", timeout=15)
        # The app's own time, from the log's timestamps: from "Stopping" (the
        # signal arrived) to "Stopped" (every sink finished, deadline 3 s).
        stamps = {}
        for line in device.log_since(APP, mark):
            m = re.match(r"(\S+) .*\]: (Stopping|Stopped)\s*$", line)
            if m:
                stamps.setdefault(m.group(2), datetime.fromisoformat(m.group(1)))
        assert "Stopping" in stamps, "no \"Stopping\" line"
        took = (stamps["Stopped"] - stamps["Stopping"]).total_seconds()
        assert took < 5, f"stopping took {took:.1f} s"
        assert time.monotonic() - t0 < 15
        assert not log_matches(device, APP, mark, CRASH)
    finally:
        device.app_control("start", APP)
    wait_until(lambda: device.app_status(APP) == "Running", 60, what="running again")
