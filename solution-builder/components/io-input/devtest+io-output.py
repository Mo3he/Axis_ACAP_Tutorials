# claim INPUT-TO-OUTPUT: The input switches the output: follow, and a pulse the camera ends by itself


@pytest.mark.claim("INPUT-TO-OUTPUT")
def test_input_switches_output(started, params, device):
    # The output wired to the input itself: the test activates it, which
    # activates the input. In follow mode the app keeps the output active; in
    # pulse mode the camera ends the app's pulse, so the output goes off
    # although the test left it on. (Invert would oscillate on this wiring.)
    out, inp = input_loop()
    drive_port(device, out, False)
    params.set(Input_Port=inp, Output_Port=out, Output_Follows="input/active", Output_Mode="follow",
               Output_PulseMs=1500)
    time.sleep(3)
    try:
        mark = device.log_mark(APP)
        drive_port(device, out, True)
        wait_log(device, APP, mark, rf"\]: Output {out}: active \(Input active on\)", timeout=15)
        drive_port(device, out, False)
        wait_log(device, APP, mark, rf"\]: Output {out}: inactive \(Input active off\)", timeout=15)
        params.set(Output_Mode="pulse")
        time.sleep(3)
        mark = device.log_mark(APP)
        drive_port(device, out, True)
        wait_log(device, APP, mark, rf"\]: Output {out}: pulse of 1500 ms \(Input active on\)", timeout=15)
        wait_until(lambda: not device.port_active(out), 10, what=f"output {out} off at the end of the pulse")
    finally:
        drive_port(device, out, False)
        params.set(Output_Mode="follow", Output_Follows="", Output_Port=2, Input_Port=1)
