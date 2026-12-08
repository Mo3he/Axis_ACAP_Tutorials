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
def test_health_interval(started, params, device):
    # MQTT sends a reading only when it changes, so the broker can't show
    # how often the app reads: the app's log does.
    mark = device.log_mark(APP)
    params.set(Sys_IntervalSeconds=2)
    try:
        wait_log(device, APP, mark, r"\]: Readings every 2 s", timeout=15)
    finally:
        params.set(Sys_IntervalSeconds=5)
