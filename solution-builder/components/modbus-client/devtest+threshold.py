# claim PLC-THRESHOLD: The PLC's value is a reading the other parts use: the threshold watches it and reports above and below


@pytest.fixture(autouse=True)
def plc_feeds_the_threshold(request):
    """The threshold's own tests need a reading all the time, and the only number here is the PLC's value."""
    if request.node.name.startswith("test_threshold_"):
        request.getfixturevalue("plc_server")
    yield


@pytest.mark.claim("PLC-THRESHOLD")
def test_value_reaches_the_threshold(plc_server, params, device):
    server, mark = plc_server
    params.set(Threshold_Signal="plc/value", Threshold_Level=80, Threshold_Hysteresis=2, Threshold_HoldSeconds=1)
    try:
        server.set(3, 0, [85])
        wait_log(device, APP, mark, r"\]: Threshold: plc/value is above \(85", timeout=20)
        server.set(3, 0, [50])
        wait_log(device, APP, mark, r"\]: Threshold: plc/value is below \(50", timeout=20)
    finally:
        params.set(Threshold_Level=70, Threshold_HoldSeconds=5)


@pytest.mark.claim("PLC-THRESHOLD")
def test_plc_no_old_value_after_a_change(plc_server, params, device):
    """The last number doesn't count any more once the settings changed: the
    threshold's hold time must not run out on it."""
    server, mark = plc_server
    params.set(Threshold_Signal="plc/value", Threshold_Level=80, Threshold_Hysteresis=2, Threshold_HoldSeconds=12)
    try:
        server.set(3, 0, [85])
        time.sleep(5)  # it has been read, and the hold time runs
        params.set(Plc_Address="")
        time.sleep(15)
        assert not log_matches(device, APP, mark, r"\]: Threshold: plc/value is above"), "a number nobody reads any more counted"
    finally:
        params.set(Threshold_Level=70, Threshold_HoldSeconds=5)


@pytest.mark.claim("PLC-THRESHOLD")
def test_plc_no_old_value_when_the_plc_is_gone(plc_server, params, device):
    server, mark = plc_server
    params.set(Threshold_Signal="plc/value", Threshold_Level=80, Threshold_Hysteresis=2, Threshold_HoldSeconds=20)
    try:
        server.set(3, 0, [85])
        time.sleep(4)  # it has been read, and the hold time runs
        server.stop()
        wait_log(device, APP, mark, r"\]: Plc: PLC unreachable \(", timeout=15)
        time.sleep(20)
        assert not log_matches(device, APP, mark, r"\]: Threshold: plc/value is above"), "the last number still counted"
    finally:
        params.set(Threshold_Level=70, Threshold_HoldSeconds=5)
