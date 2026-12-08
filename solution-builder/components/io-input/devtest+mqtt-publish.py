# claim INPUT-MQTT: The input's state reaches the broker as retained JSON with the port, and follows changes


@pytest.mark.claim("INPUT-MQTT")
def test_input_over_mqtt(broker, params, mqtt, device):
    out, inp = input_loop()
    drive_port(device, out, False)
    params.set(Input_Port=inp)
    topic = f"{broker}/input/active"
    try:
        state = wait_until(lambda: next((json.loads(p) for p, _ in on(mqtt, topic) if not json.loads(p)["active"]), None),
                           20, what="input inactive on the broker")
        assert state["port"] == str(inp), state
        start = len(mqtt.received())
        drive_port(device, out, True)
        wait_until(lambda: any(json.loads(p)["active"] for p, _ in on(mqtt, topic, start)), 20,
                   what="input active on the broker")
        start = len(mqtt.received())
        drive_port(device, out, False)
        wait_until(lambda: any(not json.loads(p)["active"] for p, _ in on(mqtt, topic, start)), 20,
                   what="input inactive again")
    finally:
        drive_port(device, out, False)
        params.set(Input_Port=1)
