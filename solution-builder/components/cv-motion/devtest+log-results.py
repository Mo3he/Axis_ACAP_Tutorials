# claim LOG-STATES: Every state is logged at the start


@pytest.mark.claim("LOG-STATES")
def test_log_states_scene(started, device):
    wait_log(device, APP, started, r"\]: State: Scene is dark (on|off).*\[at start\]", timeout=30)
    wait_log(device, APP, started, r"\]: State: Motion (on|off).*\[at start\]", timeout=30)
