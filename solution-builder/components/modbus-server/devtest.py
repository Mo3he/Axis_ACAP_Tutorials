# claim MODBUS-MAP: Logs the address map at the start, one line for each register, and serves exactly those addresses
# claim MODBUS-READINGS: A number reading is an input register: the value times Modbus_Scale, rounded and clamped to a signed 16-bit number; a new Modbus_Scale applies at once
# claim MODBUS-EXCEPTIONS: Answers exception 1 for a function it doesn't have, 2 for an address that doesn't exist and 3 for a count that isn't allowed
# claim MODBUS-ROUTE: Modbus_Send limits what is served: a result that isn't sent reads 0, and comes back when it is sent again
# claim MODBUS-PORT: A new Modbus_Port applies without a restart
# claim MODBUS-IDLE: A client that says nothing for a minute is dropped

import socket
import struct

from pymodbus.client import ModbusTcpClient

from devlib.lessons import pid_of


def modbus_map(device, started):
    """The map the app logged at the start: ({key: input register}, {key: (discrete input, count register)},
    [holding register settings])."""
    wait_log(device, APP, started, r"\]: Modbus: server on port \d+", timeout=30)
    numbers, states, holding = {}, {}, {}
    for m in log_matches(device, APP, started, r"\]: Modbus: input register (\d+) = (\S+) \(x\d+\)"):
        numbers[m.group(2)] = int(m.group(1))
    for m in log_matches(device, APP, started,
                         r"\]: Modbus: discrete input (\d+) = (\S+), count in input register (\d+)"):
        states[m.group(2)] = (int(m.group(1)), int(m.group(3)))
    for m in log_matches(device, APP, started, r"\]: Modbus: holding register (\d+) = (\S+) \(writable\)"):
        holding[int(m.group(1))] = m.group(2)  # the map is logged again when a setting changes
    return numbers, states, [holding[i] for i in sorted(holding)]


def raw_answer(device, port, function, data):
    """The answer (function code and data) to a request sent as it is, which a client library may refuse to send."""
    with socket.create_connection((device.ip, port), timeout=5) as s:
        s.sendall(struct.pack(">HHHBB", 1, 0, 2 + len(data), 1, function) + data)
        header = s.recv(7)
        assert len(header) == 7, f"no answer to function {function}"
        length = struct.unpack(">H", header[4:6])[0]
        return s.recv(length - 1)


def signed(register):
    return register - 65536 if register >= 32768 else register


@pytest.mark.claim("MODBUS-MAP")
def test_map(started, master, device):
    numbers, states, writable = modbus_map(device, started)
    assert numbers or states, "the app logged no address map"
    assert sorted(numbers.values()) == list(range(len(numbers))), f"input registers from 0: {numbers}"
    assert sorted(s for s, _ in states.values()) == list(range(len(states))), f"discrete inputs from 0: {states}"
    assert sorted(c for _, c in states.values()) == [100 + i for i in range(len(states))], states
    if numbers:
        got = master.read_input_registers(0, count=len(numbers))
        assert not got.isError(), got
        past = master.read_input_registers(len(numbers), count=1)
        assert past.isError() and past.exception_code == 2, f"input register {len(numbers)}: {past}"
    if states:
        got = master.read_discrete_inputs(0, count=len(states))
        assert not got.isError(), got
        counts = master.read_input_registers(100, count=len(states))
        assert not counts.isError(), counts
        past = master.read_discrete_inputs(len(states), count=1)
        assert past.isError() and past.exception_code == 2, f"discrete input {len(states)}: {past}"
    past = master.read_holding_registers(len(writable), count=1)
    assert past.isError() and past.exception_code == 2, f"holding register {len(writable)}: {past}"


@pytest.mark.claim("MODBUS-READINGS")
def test_reading_is_scaled(started, master, params, device):
    numbers, _, _ = modbus_map(device, started)
    key = "health/memory"
    if key not in numbers:
        pytest.skip("needs the memory reading of the camera health part")
    at = numbers[key]

    def register():
        return signed(master.read_input_registers(at, count=1).registers[0])

    first = wait_until(lambda: register() or None, 30, what=f"{key} in input register {at}")
    percent = first / 10
    assert 1 <= percent <= 100 and first % 10 == 0, f"memory {first} at the scale 10: a whole percent times 10"
    mark = device.log_mark(APP)
    try:
        params.set(Modbus_Scale=1000)
        wait_log(device, APP, mark, rf"\]: Modbus: input register {at} = {key} \(x1000\)", timeout=15)
        # 32767 is as far as 16 bits go: a value above it is clamped, not wrapped.
        want = min(32767, round(percent * 1000))
        wait_until(lambda: register() == want, 15, what=f"input register {at} = {want} at the scale 1000")
        params.set(Modbus_Scale=1)
        wait_until(lambda: register() == round(percent), 15, what=f"input register {at} = {round(percent)} at the scale 1")
    finally:
        params.set(Modbus_Scale=10)
    assert not log_matches(device, APP, mark, r"\]: Running"), "the app restarted"


@pytest.mark.claim("MODBUS-EXCEPTIONS")
def test_exceptions(started, master, modbus_port, device):
    numbers, states, _ = modbus_map(device, started)
    cases = [(master.read_coils(0, count=1), 1, "coils"),
             (master.write_coil(0, True), 1, "write coil")]
    if numbers:
        # 99 is below the counts that start at 100, and beyond the numbers.
        cases.append((master.read_input_registers(len(numbers) - 1, count=2), 2, "past the last number"))
        cases.append((master.read_input_registers(99, count=1), 2, "the gap before the counts"))
    for answer, code, what in cases:
        assert answer.isError() and answer.exception_code == code, f"{what}: {answer}, want exception {code}"
    # Counts a client library won't send: 0 and 126 registers, 2001 bits.
    for function, count, what in ((4, 126, "126 registers"), (4, 0, "0 registers"), (2, 2001, "2001 bits")):
        assert raw_answer(device, modbus_port, function, struct.pack(">HH", 0, count)) == bytes([function | 0x80, 3]), what


@pytest.mark.claim("MODBUS-ROUTE")
def test_route_numbers(started, master, params, device):
    numbers, states, _ = modbus_map(device, started)
    if not numbers:
        pytest.skip("this app serves no number readings")
    n = len(numbers)

    def registers():
        return master.read_input_registers(0, count=n).registers

    wait_until(lambda: any(registers()), 30, what="a reading served")
    try:
        params.set(Modbus_Send="")
        wait_until(lambda: not any(registers()), 15, what="all readings back to 0, none is sent")
        params.set(Modbus_Send="*")
        wait_until(lambda: any(registers()), 40, what="a reading served again")
    finally:
        params.set(Modbus_Send="*")


@pytest.mark.claim("MODBUS-PORT")
def test_port_change(started, modbus_port, params, device):
    mark = device.log_mark(APP)
    try:
        params.set(Modbus_Port=modbus_port + 10)
        moved = wait_log(device, APP, mark, rf"\]: Modbus: server on port {modbus_port + 10}")[0]
        other = ModbusTcpClient(device.ip, port=modbus_port + 10, timeout=5)
        try:
            assert wait_until(other.connect, 20, what="a connection on the new port")
            assert other.read_input_registers(0, count=1) is not None
        finally:
            other.close()
    finally:
        params.set(Modbus_Port=modbus_port)
    back = wait_log(device, APP, mark, rf"\]: Modbus: server on port {modbus_port}$")[0]
    assert pid_of(moved.string) == pid_of(back.string), "the app should change port without restarting"


@pytest.mark.claim("MODBUS-IDLE")
def test_silent_client_is_dropped(started, modbus_port, device):
    mark = device.log_mark(APP)
    s = socket.create_connection((device.ip, modbus_port), timeout=100)
    start = time.time()
    try:
        assert s.recv(10) == b"", "the camera should close the connection"
    finally:
        s.close()
    took = time.time() - start
    assert 55 <= took <= 80, f"closed after {took:.0f} s"
    wait_log(device, APP, mark, r"\]: Modbus: \S+ was silent for 60 s; hanging up", timeout=15)
