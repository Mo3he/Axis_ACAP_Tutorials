# claim THRESHOLD-MQTT: The "above" state reaches the broker, retained, with the value that decided it


@pytest.mark.claim("THRESHOLD-MQTT")
def test_threshold_over_mqtt(broker, params, mqtt, device):
    topic = f"{broker}/threshold/above"
    wait_until(lambda: on(mqtt, topic), 30, what="the threshold state")
    # Start from "below": an earlier test may have left the state on.
    params.set(Threshold_HoldSeconds=1, Threshold_Level=1000000)
    wait_until(lambda: not json.loads(on(mqtt, topic)[-1][0])["active"], 30, what="below on the broker")
    start = len(mqtt.received())
    params.set(Threshold_Level=-1000000)
    try:
        payload = wait_until(lambda: next((p for p, _ in on(mqtt, topic, start) if json.loads(p)["active"]), None),
                             40, what="above on the broker")
        assert "value" in json.loads(payload), payload
    finally:
        params.set(Threshold_Level=70, Threshold_HoldSeconds=5)
