# claim CLASSIFY-MQTT: The best answer and its score reach the broker as readings


@pytest.mark.claim("CLASSIFY-MQTT")
def test_classify_over_mqtt(broker, mqtt, device):
    needs_video(device)
    wait_until(lambda: on(mqtt, f"{broker}/classify/top"), 60, what="the top class")
    scores = wait_until(lambda: on(mqtt, f"{broker}/classify/score"), 20, what="the top score")
    assert 0 <= float(scores[-1][0]) <= 100, scores
