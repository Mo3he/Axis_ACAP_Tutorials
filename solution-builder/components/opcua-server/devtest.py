# claim OPCUA-NODES: Every reading and state is a variable under Objects/Camera/<source>/, with its name, label and type
# claim OPCUA-SERVE: Serves OPC UA on Opcua_Port, 4840 by default, and a new port takes effect after the app restarts itself

from asyncua import ua
from asyncua.sync import Client

UA_NAMESPACE = "https://axis.mohome.net/Axis_ACAP_Tutorial_Industrial"


class Camera:
    """A connected OPC UA client, and the Camera object."""

    def __init__(self, device, port=4840):
        self.client = Client(f"opc.tcp://{device.ip}:{port}", timeout=5)
        wait_until(self._connect, 30, what=f"an OPC UA connection to port {port}")
        self.ns = self.client.get_namespace_index(UA_NAMESPACE)
        self.camera = self.client.nodes.objects.get_child(f"{self.ns}:Camera")

    def _connect(self):
        try:
            self.client.connect()
            return True
        except (OSError, TimeoutError):
            return False

    def variable(self, ref):
        source, name = ref.split("/")
        return self.camera.get_child([f"{self.ns}:{source}", f"{self.ns}:{name}"])

    def read(self, ref):
        """The value and the status name of a variable."""
        data = self.variable(ref).read_data_value(raise_on_bad_status=False)
        return data.Value.Value if data.Value else None, data.StatusCode.name

    def close(self):
        try:
            self.client.disconnect()
        except Exception:  # the server may be gone already
            pass


@pytest.fixture
def opcua(started, device):
    wait_log(device, APP, started, r"\]: OPC UA server at opc\.tcp://<camera>:4840", timeout=30)
    camera = Camera(device)
    yield camera
    camera.close()


@pytest.mark.claim("OPCUA-NODES")
def test_opcua_nodes(opcua):
    for ref, kind in SIGNALS:
        node = opcua.variable(ref)
        assert node.read_browse_name().Name == ref.split("/")[1], ref
        assert node.read_display_name().Text, f"{ref} has a label"
        assert node.read_description().Text, f"{ref} has a description"
        variant = node.read_data_type_as_variant_type()
        if kind == "states":
            assert variant == ua.VariantType.Boolean, f"{ref}: {variant}"
        else:
            assert variant in (ua.VariantType.Double, ua.VariantType.String), f"{ref}: {variant}"


@pytest.mark.claim("OPCUA-SERVE")
def test_opcua_port(opcua, params, device):
    mark = device.log_mark(APP)
    params.set(Opcua_Port=4841)
    try:
        wait_log(device, APP, mark, r"\]: OPC UA port changed to 4841, restarting", timeout=30)
        moved = Camera(device, 4841)
        try:
            assert moved.camera.read_browse_name().Name == "Camera"
        finally:
            moved.close()
    finally:
        mark = device.log_mark(APP)
        params.set(Opcua_Port=4840)
        wait_log(device, APP, mark, r"\]: OPC UA server at opc\.tcp://<camera>:4840", timeout=60)
