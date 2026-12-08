# claim COLOR-MQTT: The match state reaches the broker as retained JSON, and follows changes
# claim COLOR-MQTT-OUTAGE: A state change during a broker outage arrives after the reconnect


@pytest.mark.claim("COLOR-MQTT")
def test_color_state_over_mqtt(broker, params, mqtt, device):
    needs_video(device)
    learned = learn(params, device)
    topic = f"{broker}/color/match"
    state = wait_until(lambda: next((json.loads(p) for p, _ in on(mqtt, topic) if json.loads(p)["active"]), None),
                       20, what="match state active")
    assert re.fullmatch(r"#[0-9a-f]{6}", state["seen_color"]), state
    start = len(mqtt.received())
    params.set(Color_Color=far_from(learned))
    wait_until(lambda: any(not json.loads(p)["active"] for p, _ in on(mqtt, topic, start)), 20,
               what="match state inactive")


@pytest.mark.claim("COLOR-MQTT-OUTAGE")
def test_color_change_during_outage_arrives(broker, params, mqtt, device):
    needs_video(device)
    learned = learn(params, device)
    topic = f"{broker}/color/match"
    wait_until(lambda: any(json.loads(p)["active"] for p, _ in on(mqtt, topic)), 20, what="match state active")
    mark = device.log_mark(APP)
    mqtt.stop_broker()
    try:
        wait_log(device, APP, mark, r"\]: MQTT: connection lost", timeout=60)
        params.set(Color_Color=far_from(learned))
        wait_log(device, APP, mark, r"\]: The color no longer matches", timeout=20)
        start = len(mqtt.received())
    finally:
        mqtt.start_broker()
    wait_log(device, APP, mark, r"\]: MQTT: connected", timeout=90)
    wait_until(lambda: any(not json.loads(p)["active"] for p, _ in on(mqtt, topic, start)), 30,
               what="inactive state delivered after the reconnect")
