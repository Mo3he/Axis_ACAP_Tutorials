# claim MODBUS-STATE: A state is a discrete input, and an input register from 100 counts how often it turned on
# claim MODBUS-WRITABLE: A PLC can change the settings in Modbus_Writable: a write becomes the setting, and a read shows it


@pytest.mark.claim("MODBUS-STATE")
def test_state_and_count(started, master, params, device):
    _, states, _ = modbus_map(device, started)
    key = "threshold/above"
    if key not in states:
        pytest.skip("needs the threshold's state")
    di, count_at = states[key]

    def state():
        return int(master.read_discrete_inputs(di, count=1).bits[0])

    def count():
        return master.read_input_registers(count_at, count=1).registers[0]

    try:
        params.set(Threshold_HoldSeconds=1, Threshold_Level=1000000)
        wait_until(lambda: state() == 0, 40, what=f"discrete input {di} off")
        before = count()
        params.set(Threshold_Level=-1000000)
        wait_until(lambda: state() == 1, 40, what=f"discrete input {di} on")
        assert count() == before + 1, f"input register {count_at}: {before} before, {count()} after one turn on"
        params.set(Threshold_Level=1000000)
        wait_until(lambda: state() == 0, 40, what=f"discrete input {di} off again")
        assert count() == before + 1, "turning off must not count"
    finally:
        params.set(Threshold_Level=70, Threshold_HoldSeconds=5)


@pytest.mark.claim("MODBUS-WRITABLE")
def test_writable_setting(started, master, params, device):
    _, _, writable = modbus_map(device, started)
    if writable != ["Threshold_Level"]:
        pytest.skip("needs Modbus_Writable = Threshold_Level")
    mark = device.log_mark(APP)
    try:
        assert not master.write_register(0, 65).isError()
        wait_until(lambda: params.get("Threshold_Level") == "65", 10, what="Threshold_Level = 65")
        wait_log(device, APP, mark, r"\]: Modbus: \S+ set Threshold_Level to 65 \(holding register 0\)")
        assert master.read_holding_registers(0, count=1).registers == [65]
        assert not master.write_registers(0, [66]).isError()
        wait_until(lambda: params.get("Threshold_Level") == "66", 10, what="Threshold_Level = 66 (function 16)")
        # Signed: 65531 is -5.
        assert not master.write_register(0, 65531).isError()
        wait_until(lambda: params.get("Threshold_Level") == "-5", 10, what="Threshold_Level = -5")
        assert master.read_holding_registers(0, count=1).registers == [65531]
        for refused in (master.write_register(1, 5), master.read_holding_registers(1, count=1)):
            assert refused.isError() and refused.exception_code == 2, refused
        # A setting that is changed on the web page shows in the register.
        params.set(Threshold_Level=71)
        wait_until(lambda: master.read_holding_registers(0, count=1).registers == [71], 10, what="register 0 = 71")
        # Writable settings come from the setting, in order; a name that is no setting can't be written.
        params.set(Modbus_Writable="Threshold_Level,Nope_Setting")
        wait_log(device, APP, mark, r"\]: Modbus: holding register 1 = Nope_Setting \(writable\)", timeout=15)
        refused = master.write_register(1, 5)
        assert refused.isError() and refused.exception_code == 4, refused
        wait_log(device, APP, mark, r"\]: Modbus: Nope_Setting is not a setting of this app", timeout=10)
        params.set(Modbus_Writable="")
        wait_until(lambda: master.read_holding_registers(0, count=1).isError(), 15, what="no holding registers")
        refused = master.write_register(0, 5)
        assert refused.isError() and refused.exception_code == 2, refused
    finally:
        params.set(Threshold_Level=70, Modbus_Writable="Threshold_Level")
