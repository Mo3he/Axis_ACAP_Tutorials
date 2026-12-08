# claim COUNT-MQTT: The count and the present state reach the broker; present is retained JSON with the object and count


@pytest.mark.claim("COUNT-MQTT")
def test_count_over_mqtt(broker, counting, mqtt, device):
    needs_picture(device)
    obj, _ = count_something(counting, device)
    topic = f"{broker}/count/present"
    state = wait_until(lambda: next((json.loads(p) for p, _ in on(mqtt, topic)
                                     if json.loads(p)["active"] and json.loads(p)["object"] == obj), None),
                       20, what="present state active")
    assert int(state["count"]) >= 1, state
    wait_until(lambda: on(mqtt, f"{broker}/count/count"), 20, what="the count reading")
