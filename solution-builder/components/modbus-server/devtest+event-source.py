# claim MODBUS-EVENT-STATE: A camera event is a discrete input that follows it, and an input register from 100 counts how often it turned on


@pytest.mark.claim("MODBUS-EVENT-STATE")
def test_event_state_and_count(started, master, virtual, device):
    _, states, _ = modbus_map(device, started)
    di, count_at = states["watch/event1"]

    def state():
        return int(master.read_discrete_inputs(di, count=1).bits[0])

    def count():
        return master.read_input_registers(count_at, count=1).registers[0]

    virtual(1, False)
    wait_until(lambda: state() == 0, 15, what=f"discrete input {di} off")
    before = count()
    virtual(1, True)
    wait_until(lambda: state() == 1, 15, what=f"discrete input {di} on")
    wait_until(lambda: count() == before + 1, 15, what=f"input register {count_at} = {before + 1}")
    virtual(1, False)
    wait_until(lambda: state() == 0, 15, what=f"discrete input {di} off again")
    assert count() == before + 1, "turning off must not count"
    virtual(1, True)
    virtual(1, False)
    wait_until(lambda: count() == before + 2, 15, what=f"input register {count_at} = {before + 2}")


@pytest.mark.claim("MODBUS-ROUTE")
def test_route_states(started, master, virtual, params, device):
    _, states, _ = modbus_map(device, started)
    di, _ = states["watch/event1"]

    def state():
        return int(master.read_discrete_inputs(di, count=1).bits[0])

    virtual(1, True)
    wait_until(lambda: state() == 1, 15, what=f"discrete input {di} on")
    try:
        params.set(Modbus_Send="")
        wait_until(lambda: state() == 0, 15, what=f"discrete input {di} back to 0, it is not sent")
        params.set(Modbus_Send="*")
        wait_until(lambda: state() == 1, 15, what=f"discrete input {di} on again: the state is given to the sink")
    finally:
        params.set(Modbus_Send="*")
        virtual(1, False)
