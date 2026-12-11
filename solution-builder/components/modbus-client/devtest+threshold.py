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
