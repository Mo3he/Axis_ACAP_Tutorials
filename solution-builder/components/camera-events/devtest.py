# claim EVENTS-DECLARED: Every on/off state is declared as a stateful camera event with its details as data


@pytest.mark.claim("EVENTS-DECLARED")
def test_events_declared(started, device):
    from devlib.lessons import declared_events
    wait_log(device, APP, started, r"\]: Event: ", timeout=30)
    names = [m.group(1) for m in (re.search(r"\]: Event: (\w+)", l) for l in device.app_log(APP)) if m]
    events = declared_events(device, APP)
    for name in set(names):
        assert events.get(name, {}).get("property") is True, f"{name} is not a stateful event: {events}"
