# claim ENIP-THRESHOLD: A tag is a reading the other parts use, by its place (enip/tag1) or its name (Tank_Level)


@pytest.fixture(autouse=True)
def enip_feeds_the_threshold(request):
    """The threshold's own tests need a reading all the time, and the only numbers here are the PLC's."""
    if request.node.name.startswith("test_threshold_"):
        request.getfixturevalue("enip_server")
    yield


@pytest.mark.claim("ENIP-THRESHOLD")
@pytest.mark.parametrize("signal", ["enip/tag1", "Tank_Level"])
def test_tag_reaches_the_threshold(enip_server, params, device, signal):
    server, mark = enip_server
    params.set(Threshold_Signal=signal, Threshold_Level=80, Threshold_Hysteresis=2, Threshold_HoldSeconds=1)
    try:
        server.set(Tank_Level=85)
        wait_log(device, APP, mark, r"\]: Threshold: enip/tag1 is above \(85", timeout=20)
        server.set(Tank_Level=50)
        wait_log(device, APP, mark, r"\]: Threshold: enip/tag1 is below \(50", timeout=20)
    finally:
        params.set(Threshold_Level=70, Threshold_HoldSeconds=5)
