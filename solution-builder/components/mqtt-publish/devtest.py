# claim MQTT-PUBLISH: Publishes online status and the readings under Mqtt_TopicPrefix
# claim MQTT-OUTAGE: A broker outage doesn't stop the app; it reconnects by itself
# claim MQTT-STOP: A stop sends offline (retained) before the app exits
# claim MQTT-ROUTE: Mqtt_Send limits what is published; a state taken off the list has its retained message cleared


@pytest.mark.claim("MQTT-PUBLISH")
def test_mqtt_online_and_readings(broker, mqtt, device):
    wait_until(lambda: [p for p, _ in on(mqtt, f"{broker}/status") if p == "online"], 15, what="status online")
    wait_until(lambda: [t for t, _, _ in mqtt.received() if t.startswith(broker + "/") and t != f"{broker}/status"],
               30, what="a reading or state")


@pytest.mark.claim("MQTT-OUTAGE")
def test_mqtt_outage_keeps_running(broker, mqtt, device):
    mark = device.log_mark(APP)
    mqtt.stop_broker()
    try:
        wait_log(device, APP, mark, r"\]: MQTT: connection lost", timeout=60)
        time.sleep(3)
        assert device.app_status(APP) == "Running"
    finally:
        mqtt.start_broker()
    wait_log(device, APP, mark, r"\]: MQTT: connected", timeout=90)
    assert not log_matches(device, APP, mark, CRASH)


@pytest.mark.claim("MQTT-STOP")
def test_mqtt_offline_on_stop(broker, mqtt, device):
    wait_until(lambda: on(mqtt, f"{broker}/status"), 15, what="status")
    start = len(mqtt.received())
    device.app_control("stop", APP)
    try:
        wait_until(lambda: ("offline", False) in on(mqtt, f"{broker}/status", start), 15, what="offline on stop")
    finally:
        device.app_control("start", APP)
    wait_until(lambda: device.app_status(APP) == "Running", 60, what="running again")


# claim MQTT-PREFIX: A new Mqtt_TopicPrefix leaves "offline" under the old prefix and "online" under the new one
@pytest.mark.claim("MQTT-PREFIX")
def test_mqtt_new_prefix_moves_the_status(broker, params, mqtt, device):
    wait_until(lambda: ("online", False) in on(mqtt, f"{broker}/status"), 15, what="online")
    start = len(mqtt.received())
    new = broker + "b"
    mqtt.subscribe(f"{new}/#")
    params.set(Mqtt_TopicPrefix=new)
    wait_until(lambda: ("offline", False) in on(mqtt, f"{broker}/status", start), 20, what="old prefix offline")
    wait_until(lambda: ("online", False) in on(mqtt, f"{new}/status", start), 20, what="new prefix online")


@pytest.mark.claim("MQTT-ROUTE")
def test_mqtt_route(broker, params, mqtt, device):
    states = [ref for ref, kind in SIGNALS if kind == "states"]
    if len(SIGNALS) < 2 or not states:
        pytest.skip("needs a state and one more result")
    keep = states[0]
    others = [ref for ref, _ in SIGNALS if ref != keep]
    wait_until(lambda: on(mqtt, f"{broker}/{keep}"), 30, what=f"{keep} on the broker")
    params.set(Mqtt_Send=keep)
    try:
        time.sleep(3)
        start = len(mqtt.received())
        time.sleep(12)
        sent = {t[len(broker) + 1:] for t, p, _ in mqtt.received()[start:] if t.startswith(broker + "/") and p}
        assert not sent & set(others), f"published although Mqtt_Send={keep}: {sorted(sent & set(others))}"
        # Taken off the list too: its retained message is cleared.
        mark = len(mqtt.received())
        params.set(Mqtt_Send="")
        wait_until(lambda: [p for p, r in on(mqtt, f"{broker}/{keep}", mark) if p == ""], 20,
                   what=f"{keep}'s retained message cleared")
    finally:
        params.set(Mqtt_Send="*")

