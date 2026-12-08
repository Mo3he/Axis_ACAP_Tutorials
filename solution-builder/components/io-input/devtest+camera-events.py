# claim INPUT-EVENT: The Input active camera event follows the input, with the port as data


@pytest.mark.claim("INPUT-EVENT")
def test_input_event_follows(started, params, device):
    from devlib.lessons import EventPull, declared_events
    events_ = declared_events(device, APP)
    assert events_["InputActive"]["data"] == {"active": "xsd:boolean", "port": "xsd:string"}, events_
    out, inp = input_loop()
    drive_port(device, out, False)
    params.set(Input_Port=inp)
    time.sleep(3)
    pull = EventPull(device, APP, only_app=True)
    try:
        drive_port(device, out, True)
        ev = pull.wait("InputActive", timeout=20, active=1)
        assert ev["data"].get("port") == str(inp), ev
        drive_port(device, out, False)
        pull.wait("InputActive", timeout=20, active=0)
    finally:
        drive_port(device, out, False)
        params.set(Input_Port=1)
