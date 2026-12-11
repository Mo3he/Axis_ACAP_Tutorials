# claim ALARMS-LIST: Each state is an OffNormalAlarm under the Camera object, enabled, with the severity from Alarms_Severity
# claim ALARMS-SEVERITY: A new Alarms_Severity changes the alarms' severity while the app runs

import time

from devlib.lessons import log_matches, pid_of

ALARM_FIELDS = ["EventId", "Time", "Message", "Severity", "Retain", "ActiveState/Id", "AckedState/Id"]
ACKNOWLEDGE = ua.NodeId(ua.ObjectIds.AcknowledgeableConditionType_Acknowledge)


def alarm_filter():
    """The fields the tests read, and the alarm's node (ConditionId). A small
    filter: asyncua's own for OffNormalAlarmType asks for more than the server
    knows."""
    f = ua.EventFilter()
    clauses = [(ua.ObjectIds.BaseEventType, p, ua.AttributeIds.Value) for p in ALARM_FIELDS]
    clauses += [(ua.ObjectIds.ConditionType, "ConditionName", ua.AttributeIds.Value),
                (ua.ObjectIds.ConditionType, "", ua.AttributeIds.NodeId)]
    for type_id, path, attribute in clauses:
        f.SelectClauses.append(ua.SimpleAttributeOperand(
            TypeDefinitionId=ua.NodeId(type_id), AttributeId=attribute,
            BrowsePath=[ua.QualifiedName(p, 0) for p in path.split("/") if p]))
    return f


class AlarmEvent:
    """One event of an alarm, as the client got it."""

    def __init__(self, e):
        self.name = getattr(e, "ConditionName", None)
        self.event_id = e.EventId
        self.time = e.Time
        self.message = e.Message.Text if e.Message else None
        self.severity = e.Severity
        self.retain = e.Retain
        self.active = getattr(e, "ActiveState/Id")
        self.acked = getattr(e, "AckedState/Id")
        self.node = getattr(e, "NodeId", None)

    def __repr__(self):
        return (f"{self.name}: {self.message!r} severity {self.severity} active {self.active} "
                f"acked {self.acked} retain {self.retain}")


class Operator:
    """A client subscribed to the server's alarm events: the events it got, in order."""

    def __init__(self, camera):
        self.client = camera.client
        self.seen = []
        self.sub = self.client.create_subscription(100, self)
        self.sub.subscribe_events(self.client.nodes.server, ua.ObjectIds.OffNormalAlarmType,
                                  evfilter=alarm_filter())

    def event_notification(self, e):
        # ConditionRefresh's start and end markers have no alarm in them.
        if getattr(e, "ConditionName", None):
            self.seen.append(AlarmEvent(e))

    def mark(self):
        """Where the next events start: take it before the action that sends them."""
        return len(self.seen)

    def wait(self, name, what, since, timeout=15, **expected):
        """The first event of the alarm after the mark, with the expected fields."""
        def found():
            return next((a for a in self.seen[since:] if a.name == name and
                         all(getattr(a, k) == v for k, v in expected.items())), None)
        try:
            wait_until(lambda: found() is not None, timeout, what=what)
        except AssertionError:
            raise AssertionError(f"{what}: got {self.seen[since:]}") from None
        return found()

    def acknowledge(self, alarm, comment="seen"):
        self.client.get_node(alarm.node).call_method(
            ACKNOWLEDGE, ua.Variant(alarm.event_id, ua.VariantType.ByteString), ua.LocalizedText(comment))

    def refresh(self):
        """ConditionRefresh: the alarms on the list, again, by name."""
        start = len(self.seen)
        self.client.get_node(ua.ObjectIds.ConditionType).call_method(
            ua.NodeId(ua.ObjectIds.ConditionType_ConditionRefresh),
            ua.Variant(self.sub.aio_obj.subscription_id, ua.VariantType.UInt32))
        time.sleep(2)
        return {a.name for a in self.seen[start:]}


def alarm_nodes(opcua):
    """The OffNormalAlarms under Camera, by name."""
    return {n.read_browse_name().Name: n for n in opcua.camera.get_children()
            if n.read_type_definition() == ua.NodeId(ua.ObjectIds.OffNormalAlarmType)}


@pytest.fixture
def operator(opcua):
    yield Operator(opcua)


@pytest.mark.claim("ALARMS-LIST")
def test_alarms_list(opcua, params, started, device):
    # An alarm is made when its state is first reported: a state that is never reported (an unused event slot) has none.
    # Only the running process counts: the app may have restarted (a new port) since `started`.
    made = log_matches(device, APP, started, r"\]: " + re.escape("Alarms: made the alarm ") + r"(.+) \(severity")
    running = pid_of(made[-1].string) if made else None
    reported = {m.group(1) for m in made if pid_of(m.string) == running}
    states = [ref for ref, kind in SIGNALS if kind == "states"]
    assert reported and len(reported) <= len(states), reported
    wait_until(lambda: len(alarm_nodes(opcua)) == len(reported), 20, what=f"{len(reported)} alarm(s) under Camera")
    assert opcua.camera.read_event_notifier() == {ua.EventNotifier.SubscribeToEvents}
    severity = int(params.get("Alarms_Severity"))
    for name, node in alarm_nodes(opcua).items():
        assert node.get_child("0:Severity").read_value() == severity, name
        assert node.get_child("0:EnabledState").get_child("0:Id").read_value() is True, name


@pytest.mark.claim("ALARMS-SEVERITY")
def test_alarms_severity(opcua, params, device):
    wait_until(lambda: alarm_nodes(opcua), 20, what="an alarm")
    try:
        params.set(Alarms_Severity=900)
        wait_until(lambda: all(n.get_child("0:Severity").read_value() == 900 for n in alarm_nodes(opcua).values()),
                   15, what="severity 900")
    finally:
        params.set(Alarms_Severity=500)
        wait_until(lambda: all(n.get_child("0:Severity").read_value() == 500 for n in alarm_nodes(opcua).values()),
                   15, what="severity 500")
