# claim HEALTH-MQTT: CPU load and memory (and temperature, where there is a sensor) reach the broker
# claim HEALTH-INTERVAL: Sys_IntervalSeconds changes how often the readings come, without a restart


@pytest.mark.claim("HEALTH-MQTT")
def test_health_readings_over_mqtt(broker, mqtt, device):
    for name in ("cpu_load", "memory"):
        wait_until(lambda: on(mqtt, f"{broker}/health/{name}"), 30, what=f"{name} reading")
    load = float(on(mqtt, f"{broker}/health/cpu_load")[-1][0])
    memory = float(on(mqtt, f"{broker}/health/memory")[-1][0])
    assert 0 <= load < 100 and 0 < memory <= 100, (load, memory)


@pytest.mark.claim("HEALTH-INTERVAL")
def test_health_interval(broker, params, mqtt, device):
    params.set(Sys_IntervalSeconds=1)
    time.sleep(3)
    start = len(mqtt.received())
    time.sleep(10)
    # Memory changes a little almost every reading; MQTT sends only changes,
    # so count the readings of every kind.
    fast = len([t for t, _, _ in mqtt.received()[start:] if t.startswith(f"{broker}/health/")])
    params.set(Sys_IntervalSeconds=5)
    assert fast >= 4, f"only {fast} readings in 10 s at a 1 s interval"
