# claim OUTPUT-START: Gets a VAPIX account at the start, and says which state the output follows
# claim OUTPUT-NOT-OUTPUT: A port that isn't an output is reported, and never switched
# claim OUTPUT-FOLLOWS: Output_Follows picks a state by source/name; an unknown one is reported and leaves the output off

OUTPUT_ERRORS = r"Could not get a VAPIX account|Output: VAPIX|Output: could not"


def output_port(device):
    """The output to test with: the one wired to an input (devices.conf
    "ioloop=OUT>IN"), else the camera's first output; or a skip."""
    import os
    from devlib.fixtures import needs
    needs(device, "io_outputs")
    m = re.fullmatch(r"(\d+)>(\d+)", os.environ.get("DEV_IOLOOP", ""))
    if m:
        return int(m[1])
    ports = device.output_ports()
    if not ports:
        pytest.skip(f"{device.model} has no port configured as an output")
    return ports[0]


def switch_port(device, port, on):
    """An output (numbered from 1) active or inactive, with port.cgi."""
    r = device.get(f"/axis-cgi/io/port.cgi?action={port}:{'/' if on else '%5C'}")
    assert r.status_code == 200, f"output {port}: {r.status_code} {r.text}"


@pytest.mark.claim("OUTPUT-START")
def test_output_start(started, device):
    wait_log(device, APP, started, r"\]: Output: got a VAPIX account from the camera", timeout=30)
    wait_log(device, APP, started, r"\]: Output: port \d+ follows .+ \(\S+/\S+\), mode follow", timeout=30)
    if 2 in device.output_ports():
        bad = log_matches(device, APP, started, OUTPUT_ERRORS + "|not an output")
        assert not bad, [m.string for m in bad]


@pytest.mark.claim("OUTPUT-NOT-OUTPUT")
def test_output_refuses_an_input(started, params, device):
    from devlib.fixtures import needs
    needs(device, "io_inputs")
    inputs = device.input_ports()
    if not inputs:
        pytest.skip(f"{device.model} has no port configured as an input")
    mark = device.log_mark(APP)
    params.set(Output_Port=inputs[0])
    try:
        wait_log(device, APP, mark, rf"\]: Output: port {inputs[0]} is not an output", timeout=15)
        assert not log_matches(device, APP, mark, rf"\]: Output {inputs[0]}: "), "it switched an input"
    finally:
        params.set(Output_Port=2)


@pytest.mark.claim("OUTPUT-FOLLOWS")
def test_output_follows_setting(started, params, device):
    first = wait_log(device, APP, started, r"\]: Output: port \d+ follows .+ \((\S+/\S+)\)", timeout=30)[0].group(1)
    mark = device.log_mark(APP)
    params.set(Output_Follows="devtest/nothing")
    try:
        wait_log(device, APP, mark, r"\]: Output: there is no state 'devtest/nothing'", timeout=15)
        if 2 in device.output_ports():
            time.sleep(2)
            assert not device.port_active(2), "output 2 is on without a state to follow"
        params.set(Output_Follows=first)
        wait_log(device, APP, mark, rf"\]: Output: port \d+ follows .+ \({re.escape(first)}\)", timeout=15)
    finally:
        params.set(Output_Follows="")
