# claim THRESHOLD-WATCH: Watches a number reading, the first one or the one in Threshold_Signal
# claim THRESHOLD-ON-OFF: Reports "above" when the reading is above Threshold_Level, and "below" again, without a restart
# claim THRESHOLD-HOLD: A change counts only after Threshold_HoldSeconds


def watched(device, started):
    """The reading the rule picked by itself at the start, such as health/temperature."""
    return wait_log(device, APP, started, r"\]: Threshold: watching (.+) \((\S+/\S+)\)", timeout=60)[0].group(2)


@pytest.mark.claim("THRESHOLD-WATCH")
def test_threshold_watches(started, device):
    m = wait_log(device, APP, started, r"\]: Threshold: watching (.+) \((\S+/\S+)\)", timeout=60)[0]
    assert m.group(1) and m.group(2), m.string


@pytest.mark.claim("THRESHOLD-ON-OFF")
def test_threshold_on_off(started, params, device):
    key = watched(device, started)
    mark = device.log_mark(APP)
    params.set(Threshold_Signal=key, Threshold_HoldSeconds=1, Threshold_Level=-1000000)
    try:
        wait_log(device, APP, mark, rf"\]: Threshold: {re.escape(key)} is above \(", timeout=30)
        mark = device.log_mark(APP)
        params.set(Threshold_Level=1000000)
        wait_log(device, APP, mark, rf"\]: Threshold: {re.escape(key)} is below \(", timeout=30)
    finally:
        params.set(Threshold_Signal="", Threshold_Level=70, Threshold_HoldSeconds=5)


@pytest.mark.claim("THRESHOLD-HOLD")
def test_threshold_hold(started, params, device):
    key = watched(device, started)
    params.set(Threshold_Signal=key, Threshold_HoldSeconds=1, Threshold_Level=1000000)
    time.sleep(3)
    mark = device.log_mark(APP)
    params.set(Threshold_HoldSeconds=8, Threshold_Level=-1000000)
    t0 = time.monotonic()
    try:
        wait_log(device, APP, mark, rf"\]: Threshold: {re.escape(key)} is above \(", timeout=40)
        took = time.monotonic() - t0
        assert took >= 6, f"above after {took:.1f} s, before the 8 s hold"
    finally:
        params.set(Threshold_Signal="", Threshold_Level=70, Threshold_HoldSeconds=5)
