# claim LOG-STATES: Every state is logged at the start


@pytest.mark.claim("LOG-STATES")
def test_log_states_color(started, device):
    wait_log(device, APP, started, r"\]: State: Color matches (on|off).*\[at start\]", timeout=30)
