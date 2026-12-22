# claim OPC-READ: Watches the nodes in Opc_Nodes in the server at Opc_Endpoint: numbers and on/off values
# claim OPC-BAD: A value the server marks Bad isn't shown as a number, and a node that isn't there is logged once; the others go on
# claim OPC-OFFLINE: Reports that the server is unreachable once, tries again every 5 seconds, and watches again when it is back
# claim OPC-SETTINGS: New nodes apply without a restart

from devlib.lessons import pid_of


@pytest.mark.claim("OPC-READ")
def test_opc_watches_nodes(opc_server, params, device):
    _, mark = opc_server
    wait_log(device, APP, mark, r"\]: Opc: Level is 50$", timeout=15)
    wait_log(device, APP, mark, r"\]: Opc: Temp is 24\.8$", timeout=15)
    wait_log(device, APP, mark, r"\]: Opc: Pump is yes$", timeout=15)
    params.set(Opc_Nodes="Count=ns=2;s=Counter")
    wait_log(device, APP, mark, r"\]: Opc: Count is 1234567$", timeout=15)


@pytest.mark.claim("OPC-BAD")
def test_opc_bad_values(opc_server, params, device):
    server, _ = opc_server
    mark = device.log_mark(APP)
    params.set(Opc_Nodes="Pressure=ns=2;s=Tank/Pressure|Gone=ns=2;s=No/Such|Wrong=hello|Level=ns=2;s=Tank/Level")
    wait_log(device, APP, mark, r"\]: Opc: Pressure \(ns=2;s=Tank/Pressure\) has status BadSensorFailure$", timeout=15)
    wait_log(device, APP, mark, r"\]: Opc: Gone \(ns=2;s=No/Such\) can't be watched: BadNodeIdUnknown$", timeout=15)
    wait_log(device, APP, mark, r"\]: Opc: Wrong \(hello\) isn't a node ID", timeout=15)
    wait_log(device, APP, mark, r"\]: Opc: Level is 50$", timeout=15)
    server.set("Tank/Pressure", 3.5)  # the sensor works again
    wait_log(device, APP, mark, r"\]: Opc: Pressure is 3\.5$", timeout=15)
    server.set("Tank/Level", 0.0, "BadSensorFailure")
    wait_log(device, APP, mark, r"\]: Opc: Level \(ns=2;s=Tank/Level\) has status BadSensorFailure$", timeout=15)
    assert not log_matches(device, APP, mark, r"\]: Opc: server unreachable")


@pytest.mark.claim("OPC-OFFLINE")
def test_opc_server_goes_away_and_comes_back(opc_server, device):
    server, _ = opc_server
    mark = device.log_mark(APP)
    server.stop()
    wait_log(device, APP, mark, r"\]: Opc: (lost|can't reach) the server.*; trying again every 5 s", timeout=30)
    wait_log(device, APP, mark, r"\]: Opc: server unreachable \(", timeout=15)
    time.sleep(15)  # more tries: the state is reported once
    assert len(log_matches(device, APP, mark, r"\]: Opc: server unreachable")) == 1
    assert count_logged(device, mark, r"\]: Opc: can't reach the server", ["Opc: can't reach the server"]) <= 1
    server.start()
    wait_log(device, APP, mark, r"\]: Opc: server reachable \(", timeout=30)
    wait_log(device, APP, mark, r"\]: Opc: Level is 50$", timeout=15)


@pytest.mark.claim("OPC-OFFLINE")
def test_opc_silent_server_is_noticed(opc_server, params, device):
    """A server that stops answering without closing the connection, as in a
    power cut, also when values may come only once a minute."""
    server, _ = opc_server
    mark = device.log_mark(APP)
    params.set(Opc_PublishMs="60000")
    wait_log(device, APP, mark, r"\]: Opc: Level is 50$", timeout=75)
    mark = device.log_mark(APP)
    server.freeze(40)
    wait_log(device, APP, mark, r"\]: Opc: lost the server: it stopped sending", timeout=30)
    wait_log(device, APP, mark, r"\]: Opc: server reachable \(", timeout=60)


@pytest.mark.claim("OPC-SETTINGS")
def test_opc_settings_without_restart(opc_server, params, device):
    _, mark = opc_server
    first = wait_log(device, APP, mark, r"\]: Opc: Level is 50$", timeout=15)[0]
    params.set(Opc_Nodes="Count=ns=2;s=Counter", Opc_PublishMs="1000")
    second = wait_log(device, APP, mark, r"\]: Opc: Count is 1234567$", timeout=15)[0]
    assert pid_of(first.string) == pid_of(second.string), "new settings should apply without a restart"
