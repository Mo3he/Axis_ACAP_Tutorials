# claim LOG-STATES: Every state is logged at the start


@pytest.mark.claim("LOG-STATES")
def test_log_states_present(started, device):
    wait_log(device, APP, started, r"\]: State: Object present (on|off).*\[at start\]", timeout=30)
