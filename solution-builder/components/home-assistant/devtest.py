# claim HA-DISCOVERY: Publishes a retained device discovery message with every reading and state on the MQTT part's topics


@pytest.mark.claim("HA-DISCOVERY")
def test_home_assistant_discovery(broker, mqtt, device):
    mqtt.subscribe("homeassistant/#")
    topic = f"homeassistant/device/axis_{broker}/config"
    payload = wait_until(lambda: next((p for t, p, _ in mqtt.received() if t == topic), None), 30,
                         what=f"discovery on {topic}")
    config = json.loads(payload)
    assert config["availability_topic"] == f"{broker}/status", config
    assert config["components"], config
    for key, c in config["components"].items():
        assert c["state_topic"].startswith(f"{broker}/"), c
        assert c["platform"] in ("sensor", "binary_sensor"), c
