# claim EVENTS-PRESENT: The Object present event follows the count-and-hold rule, with the object and the count as data


@pytest.mark.claim("EVENTS-PRESENT")
def test_present_event_follows(counting, device):
    needs_picture(device)
    from devlib.lessons import EventPull, declared_events
    events_ = declared_events(device, APP)
    assert events_["CountPresent"]["data"] == {"active": "xsd:boolean", "object": "xsd:string",
                                               "count": "xsd:string"}, events_
    pull = EventPull(device, APP, only_app=True)
    obj, _ = count_something(counting, device)
    ev = pull.wait("CountPresent", timeout=20, active=1, object=obj)
    assert int(ev["data"]["count"]) >= 1, ev
    counting.set(Count_MinCount=50)
    pull.wait("CountPresent", timeout=20, active=0, object=obj)
