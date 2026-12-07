# claim SOL-START: Starts and runs without errors
# claim SOL-STOP: Stops cleanly and quickly when the camera stops it


@pytest.mark.claim("SOL-START")
def test_starts(started, device):
    wait_log(device, APP, started, r"\]: Running", timeout=30)
    assert not log_matches(device, APP, started, CRASH)


@pytest.mark.claim("SOL-STOP")
def test_stops_cleanly(started, device):
    wait_log(device, APP, started, r"\]: Running", timeout=30)
    mark = device.log_mark(APP)
    t0 = time.monotonic()
    device.app_control("stop", APP)
    try:
        wait_log(device, APP, mark, r"\]: Stopped", timeout=15)
        took = time.monotonic() - t0
        assert took < 10, f"stopping took {took:.1f} s"
        assert not log_matches(device, APP, mark, CRASH)
    finally:
        device.app_control("start", APP)
    wait_until(lambda: device.app_status(APP) == "Running", 60, what="running again")
