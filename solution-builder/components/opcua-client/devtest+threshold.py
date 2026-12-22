# claim OPC-THRESHOLD: A watched value is a reading the other parts use, by its place (opc/node1) or its label (Level)


@pytest.fixture(autouse=True)
def opc_feeds_the_threshold(request):
    """The threshold's own tests need a reading, and the only numbers here are the server's."""
    if request.node.name.startswith("test_threshold_"):
        request.getfixturevalue("opc_server")
    yield


@pytest.mark.claim("OPC-THRESHOLD")
@pytest.mark.parametrize("signal", ["opc/node1", "Level"])
def test_node_reaches_the_threshold(opc_server, params, device, signal):
    server, mark = opc_server
    params.set(Threshold_Signal=signal, Threshold_Level=80, Threshold_Hysteresis=2, Threshold_HoldSeconds=1)
    try:
        server.set("Tank/Level", 85.0)
        wait_log(device, APP, mark, r"\]: Threshold: opc/node1 is above \(85", timeout=20)
        server.set("Tank/Level", 50.0)
        wait_log(device, APP, mark, r"\]: Threshold: opc/node1 is below \(50", timeout=20)
    finally:
        params.set(Threshold_Level=70, Threshold_HoldSeconds=5)


@pytest.mark.claim("OPC-THRESHOLD")
def test_opc_no_old_value_after_a_change(opc_server, params, device):
    """The last number doesn't count any more once the settings changed: the
    threshold's hold time must not run out on it."""
    server, mark = opc_server
    params.set(Threshold_Signal="opc/node1", Threshold_Level=80, Threshold_Hysteresis=2, Threshold_HoldSeconds=12)
    try:
        server.set("Tank/Level", 85.0)
        time.sleep(5)  # it has been read, and the hold time runs
        params.set(Opc_Endpoint="")
        time.sleep(15)
        assert not log_matches(device, APP, mark, r"\]: Threshold: opc/node1 is above"), "a number nobody reads any more counted"
    finally:
        params.set(Threshold_Level=70, Threshold_HoldSeconds=5)


@pytest.mark.claim("OPC-THRESHOLD")
def test_opc_names_change_places(opc_server, params, device):
    """A threshold on a name follows the name, not the place in the list."""
    server, _ = opc_server
    params.set(Threshold_Signal="Level", Threshold_Level=80, Threshold_Hysteresis=2, Threshold_HoldSeconds=1)
    mark = device.log_mark(APP)
    params.set(Opc_Nodes="Temp=ns=2;s=Tank/Temp|Level=ns=2;s=Tank/Level")
    try:
        wait_log(device, APP, mark, r"\]: Threshold: watching Level \(opc/node2\)$", timeout=20)
        server.set("Tank/Level", 85.0)
        wait_log(device, APP, mark, r"\]: Threshold: opc/node2 is above \(85", timeout=20)
        server.set("Tank/Level", 50.0)
        wait_log(device, APP, mark, r"\]: Threshold: opc/node2 is below \(50", timeout=20)
    finally:
        params.set(Threshold_Level=70, Threshold_HoldSeconds=5)
