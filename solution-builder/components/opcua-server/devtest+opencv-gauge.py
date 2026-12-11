# claim OPCUA-WAITING: A variable has the status Bad_WaitingForInitialData until its first value
# claim OPCUA-VALUE: A reading is a Double that follows the gauge, with the time the gauge read it
# claim OPCUA-STATE: A state is a Boolean that follows the gauge's "above limit" state
# claim OPCUA-ROUTE: Opcua_Send chooses which results are offered; one left out goes back to Bad_WaitingForInitialData, and a state let through again shows its current value
# claim OPCUA-WRITE: A setting in Opcua_Writable is an Int32 under Camera/Settings that a client reads and writes, and the app's setting follows

from datetime import timezone

from devlib.lessons import restart_app

GAUGE_NEEDLE = r"\]: Needle at ([\d.]+)% of the scale: value (-?[\d.]+)"
GAUGE_NONE = r"\]: No needle found"
GAUGE_PLACES = [(f"{x},{y}", f"{x - 8},{y + 12}", f"{x + 8},{y + 12}") for y in (30, 50, 70) for x in (20, 50, 80)]


def find_needle(params, device):
    """A placement where a needle is found steadily (every reading of 5 s),
    as any dark line in the camera's view; or skip."""
    for center, low, high in GAUGE_PLACES:
        params.set(Gauge_Center=center, Gauge_Min=low, Gauge_Max=high)
        time.sleep(1.5)
        mark = device.log_mark(APP)
        time.sleep(5)
        if count_logged(device, mark, GAUGE_NEEDLE, ["Needle at"]) >= 4 and not log_matches(device, APP, mark, GAUGE_NONE):
            return center
    pytest.skip(f"no steady needle-like dark line in {device.model}'s view at {len(GAUGE_PLACES)} places")


def set_limit(opcua, params, limit, above):
    """Moves the gauge's limit, and waits until OPC UA shows the gauge's state."""
    params.set(Gauge_AlarmAbove=limit)
    wait_ua(opcua, "gauge/above", (above, "Good"), timeout=20)


def wait_ua(opcua, ref, expected, timeout=15):
    wait_until(lambda: opcua.read(ref) == expected, timeout, what=f"{ref} to be {expected}")


@pytest.fixture
def scene(params):
    yield
    params.set(Gauge_Center="50,50", Gauge_Min="35,70", Gauge_Max="65,70", Gauge_AlarmAbove=80,
               Opcua_Send="*", Opcua_Writable="Gauge_AlarmAbove")


@pytest.mark.claim("OPCUA-WAITING")
def test_opcua_waiting(scene, params, device):
    # A gauge outside the picture finds no needle: no first value to give.
    params.set(Gauge_Center="500,500")
    restart_app(device, APP)
    opcua = Camera(device)
    try:
        assert opcua.read("gauge/value")[1] == "BadWaitingForInitialData", opcua.read("gauge/value")
        assert opcua.read("gauge/above")[1] == "Good", "the state is reported at the start"
    finally:
        opcua.close()


@pytest.mark.claim("OPCUA-VALUE")
def test_opcua_value(scene, opcua, params, device):
    find_needle(params, device)
    mark = device.log_mark(APP)
    time.sleep(3)
    logged = float(log_matches(device, APP, mark, GAUGE_NEEDLE)[-1].group(2))
    wait_until(lambda: opcua.read("gauge/value")[1] == "Good", 15, what="a Good value")
    value, status = opcua.read("gauge/value")
    assert abs(value - logged) < 3, f"OPC UA {value}, log {logged}"
    stamp = opcua.variable("gauge/value").read_data_value().SourceTimestamp
    assert abs((datetime.now(timezone.utc) - stamp).total_seconds()) < 30, stamp


@pytest.mark.claim("OPCUA-STATE")
def test_opcua_state(scene, opcua, params, device):
    find_needle(params, device)
    set_limit(opcua, params, -1, True)
    set_limit(opcua, params, 101, False)


@pytest.mark.claim("OPCUA-ROUTE")
def test_opcua_route(scene, opcua, params, device):
    find_needle(params, device)
    set_limit(opcua, params, 101, False)
    params.set(Opcua_Send="gauge/value", Gauge_AlarmAbove=-1)
    time.sleep(5)
    assert opcua.read("gauge/above") == (False, "BadWaitingForInitialData"), "a state the route leaves out has no current value"
    params.set(Opcua_Send="*")
    wait_ua(opcua, "gauge/above", (True, "Good"))


@pytest.mark.claim("OPCUA-WRITE")
def test_opcua_write(scene, opcua, params, device):
    node = opcua.camera.get_child([f"{opcua.ns}:Settings", f"{opcua.ns}:Gauge_AlarmAbove"])
    assert node.read_data_type_as_variant_type() == ua.VariantType.Int32
    assert ua.AccessLevel.CurrentWrite in node.get_access_level()
    assert node.read_value() == int(params.get("Gauge_AlarmAbove"))
    mark = device.log_mark(APP)
    node.write_value(ua.Variant(55, ua.VariantType.Int32))
    assert node.read_value() == 55
    wait_until(lambda: params.get("Gauge_AlarmAbove") == "55", 15, what="the setting saved")
    wait_log(device, APP, mark, r"\]: OPC UA: Gauge_AlarmAbove set to 55 by a client", timeout=15)
    with pytest.raises(ua.UaStatusCodeError):
        node.write_value(ua.Variant("high", ua.VariantType.String))
    # The list is a setting: a setting taken out of it is no longer offered.
    params.set(Opcua_Writable="")

    def gone():
        try:
            node.read_value()
            return False
        except ua.UaStatusCodeError:
            return True

    wait_until(gone, 15, what="the setting gone from the Settings folder")
