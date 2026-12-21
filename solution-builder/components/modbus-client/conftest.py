

from devlib.lessons import wait_log


@pytest.fixture
def plc_server(started, params, host_ip, device):
    """A PLC on this host (pymodbus), holding register 0 = 50, read by the app.
    Yields (server, log mark from before the app connected)."""
    from devlib.servers import ModbusServer
    server = ModbusServer()
    server.set(3, 0, [50])
    mark = device.log_mark(APP)
    params.set(Plc_Address=host_ip, Plc_Port=str(server.port), Plc_Register="0", Plc_UnitId="1", Plc_PollSeconds="1",
               Plc_Scale="1", Plc_Signed="no", Plc_More="", Plc_WordOrder="high")
    wait_log(device, APP, mark, rf"\]: Plc: PLC reachable \({host_ip}:{server.port}\)", timeout=30)
    yield server, mark
    params.set(Plc_Address="")
    try:
        server.stop()
    except Exception:  # the test already stopped it
        pass
