# claim PLC-READ: Reads the holding register Plc_Register of the PLC at Plc_Address every Plc_PollSeconds
# claim PLC-SCALE: The value is the register divided by Plc_Scale, and signed when Plc_Signed is yes
# claim PLC-OFFLINE: Reports that the PLC is unreachable when it can't be reached or refuses, and that it is reachable again
# claim PLC-RECONNECT: A PLC that goes away is tried again every 5 seconds, and the problem is logged once
# claim PLC-MORE: Reads up to three more values, 16 or 32 bits, whole or floating point, with a name and a scale each
# claim PLC-MORE-REFUSED: A further register the PLC doesn't have is logged once, and the other values go on
# claim PLC-SETTINGS: A new setting applies without a restart

from devlib.lessons import pid_of


@pytest.mark.claim("PLC-READ")
def test_reads_the_register(plc_server, params, device):
    server, mark = plc_server
    wait_log(device, APP, mark, r"\]: Plc: PLC reachable \(\S+:\d+\)", timeout=15)
    wait_log(device, APP, mark, r"\]: Plc: read 50 \(register 0\)$", timeout=15)
    server.set(3, 7, [77])
    params.set(Plc_Register="7")
    wait_log(device, APP, mark, r"\]: Plc: read 77 \(register 7\)$", timeout=15)


@pytest.mark.claim("PLC-SCALE")
def test_scale_and_sign(plc_server, params, device):
    server, mark = plc_server
    wait_log(device, APP, mark, r"\]: Plc: read 50 \(register 0\)$", timeout=15)
    params.set(Plc_Scale=10)
    wait_log(device, APP, mark, r"\]: Plc: read 5 \(register 0\)$", timeout=15)
    server.set(3, 0, [65535])
    params.set(Plc_Scale=1, Plc_Signed="yes")
    wait_log(device, APP, mark, r"\]: Plc: read -1 \(register 0\)$", timeout=15)
    params.set(Plc_Signed="no")
    wait_log(device, APP, mark, r"\]: Plc: read 65535 \(register 0\)$", timeout=15)


@pytest.mark.claim("PLC-OFFLINE")
def test_unreachable_and_refused(plc_server, params, device):
    server, mark = plc_server
    wait_log(device, APP, mark, r"\]: Plc: PLC reachable", timeout=15)
    mark = device.log_mark(APP)
    params.set(Plc_Register="500")
    wait_log(device, APP, mark, r"\]: Plc: the PLC refused to read register 500: exception 2, illegal data address",
             timeout=15)
    wait_log(device, APP, mark, r"\]: Plc: PLC unreachable \(", timeout=15)
    mark = device.log_mark(APP)
    params.set(Plc_Register="0")
    wait_log(device, APP, mark, r"\]: Plc: read 50 \(register 0\)$", timeout=15)
    wait_log(device, APP, mark, r"\]: Plc: PLC reachable \(", timeout=15)


@pytest.mark.claim("PLC-RECONNECT")
def test_reconnects(plc_server, device):
    from devlib.servers import ModbusServer
    server, _ = plc_server
    port = server.port
    mark = device.log_mark(APP)
    server.stop()
    wait_log(device, APP, mark, r"\]: Plc: (lost the PLC|can't reach the PLC)", timeout=20)
    wait_log(device, APP, mark, r"\]: Plc: PLC unreachable \(", timeout=20)
    time.sleep(12)  # two retries: the problem must be logged once, not every 5 s
    assert count_logged(device, mark, r"\]: Plc: can't reach the PLC", ["Plc: can't reach the PLC"]) <= 1
    again = ModbusServer(port=port)
    try:
        again.set(3, 0, [42])
        wait_log(device, APP, mark, rf"\]: Plc: connected to the PLC at \S+:{port}", timeout=20)
        wait_log(device, APP, mark, r"\]: Plc: read (0|42) \(register 0\)$", timeout=15)
        wait_log(device, APP, mark, r"\]: Plc: PLC reachable \(", timeout=15)
    finally:
        again.stop()


@pytest.mark.claim("PLC-SETTINGS")
def test_settings_without_restart(plc_server, params, device):
    server, mark = plc_server
    first = wait_log(device, APP, mark, r"\]: Plc: read 50 \(register 0\)$", timeout=15)[0]
    server.set(3, 3, [33])
    params.set(Plc_Register="3", Plc_PollSeconds="2")
    second = wait_log(device, APP, mark, r"\]: Plc: read 33 \(register 3\)$", timeout=15)[0]
    assert pid_of(first.string) == pid_of(second.string), "new settings should apply without a restart"


@pytest.mark.claim("PLC-MORE")
def test_more_values(plc_server, params, device):
    server, mark = plc_server
    server.set(3, 1, [65526])  # -10 as s16
    server.set(3, 10, [0x0012, 0xD687])  # 1234567, high word first
    server.set(3, 12, [0x41C6, 0x6666])  # 24.8 as f32
    params.set(Plc_More="Temp:1:s16:10;Total:10:u32;Flow:12:F32")
    try:
        wait_log(device, APP, mark, r"\]: Plc: read Temp -1 \(register 1\)$", timeout=15)
        wait_log(device, APP, mark, r"\]: Plc: read Total 1234567 \(register 10\)$", timeout=15)
        wait_log(device, APP, mark, r"\]: Plc: read Flow 24\.8 \(register 12\)$", timeout=15)
        server.set(3, 10, [0xFFFE, 0xFFFF])  # -2, low word first
        params.set(Plc_More="Total:10:s32;Plain:1", Plc_WordOrder="low")
        wait_log(device, APP, mark, r"\]: Plc: read Total -2 \(register 10\)$", timeout=15)
        wait_log(device, APP, mark, r"\]: Plc: read Plain 65526 \(register 1\)$", timeout=15)
    finally:
        params.set(Plc_More="", Plc_WordOrder="high")


@pytest.mark.claim("PLC-MORE-REFUSED")
def test_more_values_refused_or_wrong(plc_server, params, device):
    server, _ = plc_server
    server.set(3, 1, [7])
    mark = device.log_mark(APP)
    params.set(Plc_More="Gone:500;Bad:1:u8;Good:1")
    try:
        wait_log(device, APP, mark, r"\]: Plc: 'Bad:1:u8' left out of Plc_More", timeout=15)
        wait_log(device, APP, mark, r"\]: Plc: Gone: the PLC refused to read register 500: exception 2", timeout=15)
        wait_log(device, APP, mark, r"\]: Plc: read Good 7 \(register 1\)$", timeout=15)
        time.sleep(5)
        assert count_logged(device, mark, r"\]: Plc: Gone:", ["Plc: Gone:"]) == 1
        assert not log_matches(device, APP, mark, r"\]: Plc: PLC unreachable")
    finally:
        params.set(Plc_More="")
