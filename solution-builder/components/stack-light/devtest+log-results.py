# claim LOG-STATES: Every state is logged at the start
# claim LIGHT-STATES: The lit lamp's state is on with the lamp's name as its label, and Lamp blinking follows a blinking lamp


@pytest.mark.claim("LOG-STATES")
def test_log_states_light(started, device):
    wait_log(device, APP, started, r"\]: State: Lamp blinking (on|off).*\[at start\]", timeout=30)


@pytest.mark.claim("LIGHT-STATES")
def test_light_states(stack, device):
    mark = device.log_mark(APP)  # before the screen changes: the state can be logged before show() returns
    stack.show(light="red", blink=0)
    wait_log(device, APP, mark, r"\]: State: red lit on", timeout=30)
    mark = device.log_mark(APP)
    stack.show(light="green", blink=1)
    wait_log(device, APP, mark, r"\]: State: Lamp blinking on", timeout=30)
    wait_log(device, APP, mark, r"\]: State: green lit on", timeout=30)
    mark = device.log_mark(APP)
    stack.show(light="green", blink=0)
    wait_log(device, APP, mark, r"\]: State: Lamp blinking off", timeout=30)
