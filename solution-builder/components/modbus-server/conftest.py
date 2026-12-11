

from pymodbus.client import ModbusTcpClient

from devlib.device import wait_until
from devlib.lessons import wait_log


@pytest.fixture(scope="session")
def modbus_port(started, params, device):
    """The port the app serves on: 1502, or 1503 where something on the camera
    already uses 1502 (the AXIS D6310 does). The app says so and keeps running,
    and a new Modbus_Port fixes it."""
    line = wait_log(device, APP, started, r"\]: Modbus: (server on port 1502|could not listen on port 1502: .*"
                    r"Set Modbus_Port to another number)", timeout=30)[0]
    if "could not listen" not in line.string:
        return 1502
    mark = device.log_mark(APP)
    params.set(Modbus_Port="1503")
    wait_log(device, APP, mark, r"\]: Modbus: server on port 1503", timeout=30)
    return 1503


@pytest.fixture
def master(modbus_port, device):
    """A PLC: a Modbus client connected to the app."""
    c = ModbusTcpClient(device.ip, port=modbus_port, timeout=5)
    assert wait_until(c.connect, 20, what=f"a Modbus connection to port {modbus_port}")
    yield c
    c.close()
