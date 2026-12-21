

class EnipServer:
    """A simulated ControlLogix on this host: libplctag's ab_server, path 1,0.
    ab_server and tag_rw2 are built into the test image."""

    TAGS = {"Tank_Level": "DINT", "Temp": "REAL", "Pump": "BOOL", "Speed": "INT"}
    KINDS = {"DINT": "sint32", "REAL": "real32", "BOOL": "uint8", "INT": "sint16"}

    def __init__(self):
        from devlib.servers import free_port
        self.port, self.proc = free_port(), None
        self.start()

    def start(self):
        import subprocess
        self.proc = subprocess.Popen(["ab_server", "--plc=ControlLogix", "--path=1,0", f"--port={self.port}"]
                                     + [f"--tag={n}:{t}[1]" for n, t in self.TAGS.items()],
                                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        from devlib.device import wait_until
        wait_until(lambda: self.set(check=False, Tank_Level=50), 15, what="ab_server")
        self.set(Temp=24.8, Pump=1, Speed=-12)

    def set(self, check=True, **values):
        import subprocess
        ok = True
        for name, value in values.items():
            tag = f"protocol=ab-eip&gateway=127.0.0.1:{self.port}&path=1,0&plc=controllogix&name={name}"
            r = subprocess.run(["tag_rw2", f"--type={self.KINDS[self.TAGS[name]]}", f"--tag={tag}", f"--write={value}"],
                               check=check, capture_output=True, timeout=10)
            ok = ok and r.returncode == 0
        return ok

    def stop(self):
        if self.proc:
            self.proc.kill()
            self.proc.wait(10)
            self.proc = None


@pytest.fixture
def enip_server(started, params, host_ip, device):
    """A simulated ControlLogix on this host, with Tank_Level 50, Temp 24.8, Pump on and
    Speed -12, read by the app. Yields (server, log mark from before the app connected)."""
    from devlib.lessons import wait_log
    server = EnipServer()
    mark = device.log_mark(APP)
    params.set(Enip_Address=host_ip, Enip_Port=str(server.port), Enip_Path="1,0", Enip_PollSeconds="1",
               Enip_Tags="Tank_Level:DINT;Temp:REAL;Pump:BOOL")
    wait_log(device, APP, mark, rf"\]: Enip: PLC reachable \({host_ip}:{server.port}\)", timeout=30)
    yield server, mark
    params.set(Enip_Address="")
    server.stop()
