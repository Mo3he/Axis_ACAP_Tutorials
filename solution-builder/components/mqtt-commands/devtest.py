# claim COMMANDS-LISTEN: Listens for commands on <Mqtt_TopicPrefix>/set/#
# claim COMMANDS-SETTING: <prefix>/set/<Setting> changes and saves that setting
# claim COMMANDS-REFUSED: The MQTT settings can't be changed over MQTT, nor settings left out of Commands_Allowed
# claim COMMANDS-ALARM: <prefix>/set/alarm ON and OFF switch the Alarm state, which reaches the broker


@pytest.fixture
def commands(broker, started, device):
    """The broker fixture's prefix, once the app listens for commands under it."""
    wait_log(device, APP, started, rf"\]: MQTT: listening on {re.escape(broker)}/set/#", timeout=30)
    return broker


@pytest.mark.claim("COMMANDS-LISTEN")
def test_commands_listen(commands, device):
    assert device.app_status(APP) == "Running"


@pytest.mark.claim("COMMANDS-SETTING")
def test_commands_change_a_setting(commands, params, mqtt, device):
    # Commands_Allowed itself: harmless, and in every app with this part.
    mqtt.publish(f"{commands}/set/Commands_Allowed", "Commands_Allowed")
    try:
        wait_until(lambda: params.get("Commands_Allowed") == "Commands_Allowed", 15, what="the setting saved")
    finally:
        mqtt.publish(f"{commands}/set/Commands_Allowed", "*")
    wait_until(lambda: params.get("Commands_Allowed") == "*", 15, what="the setting back to *")


@pytest.mark.claim("COMMANDS-REFUSED")
def test_commands_refused(commands, params, mqtt, device):
    port = params.get("Mqtt_BrokerPort")
    mark = device.log_mark(APP)
    mqtt.publish(f"{commands}/set/Mqtt_BrokerPort", "1")
    wait_log(device, APP, mark, r"\]: Commands may not change Mqtt_BrokerPort", timeout=15)
    params.set(Commands_Allowed="Overlay_Title")
    try:
        time.sleep(2)
        mark = device.log_mark(APP)
        mqtt.publish(f"{commands}/set/Commands_Allowed", "*")
        wait_log(device, APP, mark, r"\]: Commands may not change Commands_Allowed", timeout=15)
        mqtt.publish(f"{commands}/set/No_Such_Setting", "1")
        wait_log(device, APP, mark, r"\]: Unknown command 'No_Such_Setting'", timeout=15)
    finally:
        params.set(Commands_Allowed="*")
    assert params.get("Mqtt_BrokerPort") == port


@pytest.mark.claim("COMMANDS-ALARM")
def test_commands_alarm(commands, mqtt, device):
    topic = f"{commands}/commands/alarm"
    wait_until(lambda: on(mqtt, topic), 30, what="the alarm's first state")
    start = len(mqtt.received())
    mqtt.publish(f"{commands}/set/alarm", "ON")
    wait_until(lambda: [p for p, _ in on(mqtt, topic, start) if json.loads(p)["active"]], 15, what="alarm on")
    start = len(mqtt.received())
    mqtt.publish(f"{commands}/set/alarm", "off")
    wait_until(lambda: [p for p, _ in on(mqtt, topic, start) if not json.loads(p)["active"]], 15, what="alarm off")
