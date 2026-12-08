

@pytest.fixture
def broker(params, started, mqtt, host_ip, device):
    """The app connected to the test broker under its own topic prefix.
    Yields the prefix; the broker setting is cleared afterwards."""
    import secrets

    from devlib.lessons import wait_log
    prefix = f"devtest{secrets.token_hex(3)}"
    mqtt.messages.clear()
    mqtt.subscribe(f"{prefix}/#")
    mark = device.log_mark(APP)
    params.set(Mqtt_BrokerHost=host_ip, Mqtt_BrokerPort=mqtt.port, Mqtt_Username="", Mqtt_Password="",
               Mqtt_TopicPrefix=prefix)
    wait_log(device, APP, mark, r"\]: MQTT: connected", timeout=30)
    yield prefix
    params.set(Mqtt_BrokerHost="", Mqtt_TopicPrefix="camera1")
