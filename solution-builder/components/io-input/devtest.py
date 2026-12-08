# claim INPUT-START: Reports the watched input's state at the start, as the camera has it
# claim INPUT-CHANGES: Reports each change of the input (Input_Port, numbered from 1), at once
# claim INPUT-PORT: A new Input_Port applies without a restart; an input with no state yet says so


def input_loop():
    """(output, input) from devices.conf "ioloop=OUT>IN": an output wired to an input; or a skip."""
    import os
    m = re.fullmatch(r"(\d+)>(\d+)", os.environ.get("DEV_IOLOOP", ""))
    if not m:
        pytest.skip("no output wired to an input on this camera (devices.conf ioloop=OUT>IN)")
    return int(m[1]), int(m[2])


def drive_port(device, port, on):
    """An output (numbered from 1) active or inactive, with port.cgi."""
    r = device.get(f"/axis-cgi/io/port.cgi?action={port}:{'/' if on else '%5C'}")
    assert r.status_code == 200, f"output {port}: {r.status_code} {r.text}"


@pytest.mark.claim("INPUT-START")
def test_input_state_at_start(started, device):
    from devlib.fixtures import needs
    needs(device, "io_inputs")
    m = wait_log(device, APP, started, r"\]: Input (\d+): (active|inactive|no state yet)", timeout=30)[0]
    assert m.group(2) != "no state yet", "the camera sent no state for the input at the start"
    want = "active" if device.port_active(int(m.group(1))) else "inactive"
    assert m.group(2) == want, f"reported {m.group(2)}, the port is {want}"


@pytest.mark.claim("INPUT-CHANGES")
def test_input_changes(started, params, device):
    out, inp = input_loop()
    drive_port(device, out, False)
    params.set(Input_Port=inp)
    time.sleep(2)
    mark = device.log_mark(APP)
    try:
        drive_port(device, out, True)
        wait_log(device, APP, mark, rf"\]: Input {inp}: active", timeout=10)
        drive_port(device, out, False)
        wait_log(device, APP, mark, rf"\]: Input {inp}: inactive", timeout=10)
    finally:
        drive_port(device, out, False)
        params.set(Input_Port=1)


@pytest.mark.claim("INPUT-PORT")
def test_input_port_setting(started, params, device):
    wait_log(device, APP, started, r"\]: Input: watching input \d+", timeout=30)
    mark = device.log_mark(APP)
    params.set(Input_Port=64)
    try:
        wait_log(device, APP, mark, r"\]: Input: watching input 64", timeout=15)
        wait_log(device, APP, mark, r"\]: Input 64: no state yet", timeout=15)
    finally:
        params.set(Input_Port=1)
    wait_log(device, APP, mark, r"\]: Input: watching input 1\b", timeout=15)
    assert not log_matches(device, APP, mark, r"\]: Running"), "the app restarted"
