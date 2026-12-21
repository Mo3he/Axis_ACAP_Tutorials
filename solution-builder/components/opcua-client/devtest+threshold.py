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
