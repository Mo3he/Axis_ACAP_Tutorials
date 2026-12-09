# claim EVENTS-DECLARED: Every on/off state is declared as a stateful camera event with its details as data
# claim EVENTS-ROUTE: Events_Send says which states are events: the others are undeclared, and come back when listed again


@pytest.mark.claim("EVENTS-DECLARED")
def test_events_declared(started, device):
    from devlib.lessons import declared_events
    wait_log(device, APP, started, r"\]: Event: ", timeout=30)
    names = [m.group(1) for m in (re.search(r"\]: Event: (\w+)", l) for l in device.app_log(APP)) if m]
    events = declared_events(device, APP)
    for name in set(names):
        assert events.get(name, {}).get("property") is True, f"{name} is not a stateful event: {events}"


@pytest.mark.claim("EVENTS-ROUTE")
def test_events_route(started, params, device):
    from devlib.lessons import declared_events
    wait_log(device, APP, started, r"\]: Event: ", timeout=30)
    before = set(declared_events(device, APP))
    assert before, "no events declared"
    params.set(Events_Send="")
    try:
        wait_until(lambda: not declared_events(device, APP), 30, what="every event undeclared")
    finally:
        params.set(Events_Send="*")
    wait_until(lambda: set(declared_events(device, APP)) == before, 30, what="the events declared again")

