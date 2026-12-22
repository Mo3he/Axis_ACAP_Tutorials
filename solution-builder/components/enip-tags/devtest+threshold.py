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


@pytest.mark.claim("ENIP-THRESHOLD")
def test_enip_no_old_value_after_a_change(enip_server, params, device):
    """The last number doesn't count any more once the settings changed: the
    threshold's hold time must not run out on it."""
    server, mark = enip_server
    params.set(Threshold_Signal="enip/tag1", Threshold_Level=80, Threshold_Hysteresis=2, Threshold_HoldSeconds=12)
    try:
        server.set(Tank_Level=85)
        time.sleep(5)  # it has been read, and the hold time runs
        params.set(Enip_Address="")
        time.sleep(15)
        assert not log_matches(device, APP, mark, r"\]: Threshold: enip/tag1 is above"), "a number nobody reads any more counted"
    finally:
        params.set(Threshold_Level=70, Threshold_HoldSeconds=5)


@pytest.mark.claim("ENIP-THRESHOLD")
def test_enip_names_change_places(enip_server, params, device):
    """A threshold on a name follows the name, not the place in the list."""
    server, _ = enip_server
    params.set(Threshold_Signal="Tank_Level", Threshold_Level=80, Threshold_Hysteresis=2, Threshold_HoldSeconds=1)
    mark = device.log_mark(APP)
    params.set(Enip_Tags="Temp:REAL;Tank_Level:DINT")
    try:
        wait_log(device, APP, mark, r"\]: Threshold: watching Tank_Level \(enip/tag2\)$", timeout=20)
        server.set(Tank_Level=85)
        wait_log(device, APP, mark, r"\]: Threshold: enip/tag2 is above \(85", timeout=20)
        server.set(Tank_Level=50)
        wait_log(device, APP, mark, r"\]: Threshold: enip/tag2 is below \(50", timeout=20)
    finally:
        params.set(Threshold_Level=70, Threshold_HoldSeconds=5)
