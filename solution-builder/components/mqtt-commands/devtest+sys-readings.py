# claim COMMANDS-APPLIED: A setting changed over MQTT takes effect at once, like one changed in the web interface


@pytest.mark.claim("COMMANDS-APPLIED")
def test_commands_setting_applied(commands, params, mqtt, device):
    mark = device.log_mark(APP)
    mqtt.publish(f"{commands}/set/Sys_IntervalSeconds", "2")
    try:
        wait_log(device, APP, mark, r"\]: Readings every 2 s", timeout=15)
        assert params.get("Sys_IntervalSeconds") == "2"
    finally:
        params.set(Sys_IntervalSeconds=5)
