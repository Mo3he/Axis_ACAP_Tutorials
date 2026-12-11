# claim ALARMS-RAISE: The gauge going above its limit raises the alarm "Gauge above limit is on", and going back below ends it ("is off") but keeps it on the list
# claim ALARMS-ACK: An operator's acknowledgement takes an ended alarm off the list, and a second one is refused
# claim ALARMS-ACK-ACTIVE: Acknowledging an alarm that is still active keeps it on the list until it ends
# claim ALARMS-ROUTE: Alarms_Send chooses which states raise alarms


@pytest.fixture
def gauge_alarm(scene, operator, opcua, params, device):
    """The scene with a steady needle and the alarm quiet (state off, acknowledged)."""
    find_needle(params, device)
    set_limit(opcua, params, 101, False)
    operator.refresh()
    latest = next((a for a in reversed(operator.seen) if a.name == "Gauge above limit"), None)
    if latest and not latest.acked:
        operator.acknowledge(latest)
        time.sleep(1)
    yield operator
    params.set(Alarms_Send="*")


@pytest.mark.claim("ALARMS-RAISE")
def test_alarms_raise(gauge_alarm, opcua, params, device):
    op = gauge_alarm
    m = op.mark()
    set_limit(opcua, params, -1, True)
    a = op.wait("Gauge above limit", "alarm on", m, active=True)
    assert (a.message, a.severity, a.acked, a.retain) == ("Gauge above limit is on", 500, False, True), a
    assert abs((datetime.now(timezone.utc) - a.time).total_seconds()) < 60, f"the event's Time should be now: {a.time}"
    m = op.mark()
    set_limit(opcua, params, 101, False)
    a = op.wait("Gauge above limit", "alarm off", m, active=False)
    assert (a.message, a.acked, a.retain) == ("Gauge above limit is off", False, True), a


@pytest.mark.claim("ALARMS-ACK")
def test_alarms_ack(gauge_alarm, opcua, params, device):
    op = gauge_alarm
    m = op.mark()
    set_limit(opcua, params, -1, True)
    op.wait("Gauge above limit", "alarm on", m, active=True)
    m = op.mark()
    set_limit(opcua, params, 101, False)
    a = op.wait("Gauge above limit", "alarm off", m, active=False)
    m = op.mark()
    op.acknowledge(a)
    b = op.wait("Gauge above limit", "acknowledged", m, acked=True)
    assert (b.active, b.retain) == (False, False), b
    with pytest.raises(ua.UaStatusCodeError):
        op.acknowledge(a)


@pytest.mark.claim("ALARMS-ACK-ACTIVE")
def test_alarms_ack_active(gauge_alarm, opcua, params, device):
    op = gauge_alarm
    m = op.mark()
    set_limit(opcua, params, -1, True)
    a = op.wait("Gauge above limit", "alarm on", m, active=True)
    m = op.mark()
    op.acknowledge(a)
    b = op.wait("Gauge above limit", "acknowledged", m, acked=True)
    assert (b.active, b.retain) == (True, True), b
    m = op.mark()
    set_limit(opcua, params, 101, False)
    c = op.wait("Gauge above limit", "alarm off", m, active=False)
    assert (c.acked, c.retain) == (True, False), c


@pytest.mark.claim("ALARMS-ROUTE")
def test_alarms_route(gauge_alarm, opcua, params, device):
    op = gauge_alarm
    params.set(Alarms_Send="gauge/value")
    m = op.mark()
    params.set(Gauge_AlarmAbove=-1)
    wait_ua(opcua, "gauge/above", (True, "Good"), timeout=20)
    time.sleep(3)
    assert not [a for a in op.seen[m:] if a.name == "Gauge above limit"], op.seen[m:]
