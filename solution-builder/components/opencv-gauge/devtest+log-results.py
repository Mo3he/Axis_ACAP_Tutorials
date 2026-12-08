# claim LOG-STATES: Every state is logged at the start


@pytest.mark.claim("LOG-STATES")
def test_log_states_gauge(started, device):
    wait_log(device, APP, started, r"\]: State: Gauge above limit (on|off).*\[at start\]", timeout=30)
