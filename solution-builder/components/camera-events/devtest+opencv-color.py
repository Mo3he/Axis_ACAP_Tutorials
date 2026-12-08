# claim EVENTS-COLOR: The Color matches event follows the color check, with the seen color as data


@pytest.mark.claim("EVENTS-COLOR")
def test_color_event_follows(started, params, device):
    needs_video(device)
    from devlib.lessons import EventPull, declared_events
    events_ = declared_events(device, APP)
    assert events_["ColorMatch"]["data"] == {"active": "xsd:boolean", "seen_color": "xsd:string"}, events_
    # Start from a known state, "no match": a state that doesn't change
    # sends no event.
    learned = learn(params, device)
    params.set(Color_Color=far_from(learned))
    time.sleep(3)
    pull = EventPull(device, APP)
    params.set(Color_Color=learned)
    ev = pull.wait("ColorMatch", timeout=20, active=1)
    assert ev["data"].get("seen_color", "").startswith("#"), ev
    params.set(Color_Color=far_from(learned))
    pull.wait("ColorMatch", timeout=20, active=0)
