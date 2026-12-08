# claim INPUT-LOG: The input's state is logged at the start, with its port


@pytest.mark.claim("INPUT-LOG")
def test_input_logged_at_start(started, device):
    from devlib.fixtures import needs
    needs(device, "io_inputs")
    wait_log(device, APP, started, r"\]: State: Input active (on|off) \(port \d+\) \[at start\]", timeout=30)
