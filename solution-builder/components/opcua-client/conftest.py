

class UaTestServer:
    """An OPC UA server on this host (asyncua), run in a thread: Tank/Level (Double) 50,
    Tank/Temp (Float) 24.8, Tank/Pump (Boolean) on, Counter (UInt32) 1234567, and
    Tank/Pressure, whose status is BadSensorFailure."""

    def __init__(self, port=0):
        from devlib.servers import free_port
        self.port = port or free_port()
        self.start()

    def start(self):
        import asyncio
        import threading
        self._ready, self._error = threading.Event(), None
        self._loop = asyncio.new_event_loop()
        self._thread = threading.Thread(target=self._run, daemon=True)
        self._thread.start()
        assert self._ready.wait(30) and not self._error, f"the OPC UA server did not start: {self._error}"
        self.running = True

    def _run(self):
        import asyncio
        asyncio.set_event_loop(self._loop)
        self._task = self._loop.create_task(self._serve())
        try:
            self._loop.run_until_complete(self._task)
        except asyncio.CancelledError:
            pass
        finally:
            self._loop.close()

    async def _serve(self):
        import asyncio
        import logging
        from asyncua import Server, ua
        logging.getLogger("asyncua").setLevel(logging.ERROR)
        try:
            server = Server()
            await server.init()
            server.set_endpoint(f"opc.tcp://0.0.0.0:{self.port}")
            server.set_security_policy([ua.SecurityPolicyType.NoSecurity])
            ns = await server.register_namespace("urn:devtest:plant")
            self._nodes = {}
            for name, value, kind in (("Tank/Level", 50.0, "Double"), ("Tank/Temp", 24.8, "Float"),
                                      ("Tank/Pump", True, "Boolean"), ("Counter", 1234567, "UInt32"),
                                      ("Tank/Pressure", 0.0, "Double")):
                self._nodes[name] = (await server.nodes.objects.add_variable(
                    ua.NodeId(name, ns), ua.QualifiedName(name, ns), ua.Variant(value, ua.VariantType[kind])),
                    ua.VariantType[kind])
            await server.start()
        except Exception as e:  # noqa: BLE001 (reported to the test)
            self._error = repr(e)
            self._ready.set()
            return
        try:
            await self._write("Tank/Pressure", 0.0, "BadSensorFailure")
            self._ready.set()
            await asyncio.Event().wait()
        finally:
            await server.stop()

    async def _write(self, name, value, status):
        from asyncua import ua
        node, kind = self._nodes[name]
        await node.write_value(ua.DataValue(ua.Variant(value, kind),
                                            StatusCode=ua.StatusCode(getattr(ua.StatusCodes, status))))

    def set(self, name, value, status="Good"):
        import asyncio
        asyncio.run_coroutine_threadsafe(self._write(name, value, status), self._loop).result(10)

    def freeze(self, seconds):
        """Answers nothing for a while, with the connections still open."""
        import time
        self._loop.call_soon_threadsafe(time.sleep, seconds)

    def stop(self):
        if self.running:
            self.running = False
            self._loop.call_soon_threadsafe(self._task.cancel)
            self._thread.join(15)


OPC_NODES = "Level=ns=2;s=Tank/Level|Temp=ns=2;s=Tank/Temp|Pump=ns=2;s=Tank/Pump"


@pytest.fixture
def opc_server(started, params, host_ip, device):
    """An OPC UA server on this host, watched by the app. Yields (server, log mark from
    before the app connected)."""
    from devlib.lessons import wait_log
    server = UaTestServer()
    mark = device.log_mark(APP)
    params.set(Opc_Endpoint=f"opc.tcp://{host_ip}:{server.port}", Opc_PublishMs="500", Opc_Nodes=OPC_NODES)
    wait_log(device, APP, mark, rf"\]: Opc: server reachable \(opc\.tcp://{host_ip}:{server.port}\)", timeout=30)
    yield server, mark
    params.set(Opc_Endpoint="")
    server.stop()
