# claim PLC-RELAY: A PLC value above the threshold's level switches the output on, and below it off again


@pytest.mark.claim("PLC-RELAY")
def test_plc_value_switches_the_output(plc_server, params, device):
    server, mark = plc_server
    port = output_port(device)
    params.set(Output_Port=port, Output_Follows="threshold/above", Output_Mode="follow", Threshold_Signal="plc/value",
               Threshold_Level=80, Threshold_Hysteresis=2, Threshold_HoldSeconds=1)
    try:
        server.set(3, 0, [50])
        wait_until(lambda: not device.port_active(port), 20, what=f"output {port} off while the value is low")
        server.set(3, 0, [85])
        wait_until(lambda: device.port_active(port), 25, what=f"output {port} on while the value is above the level")
        server.set(3, 0, [50])
        wait_until(lambda: not device.port_active(port), 25, what=f"output {port} off again")
    finally:
        params.set(Output_Port=2, Threshold_Level=70, Threshold_HoldSeconds=5)
        switch_port(device, port, False)
