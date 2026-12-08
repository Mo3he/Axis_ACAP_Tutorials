# claim EVENTS-SCENE: The Scene is dark event follows the dark state, with the brightness as data


@pytest.mark.claim("EVENTS-SCENE")
def test_scene_dark_event_follows(started, params, device):
    needs_video(device)
    from devlib.lessons import EventPull, declared_events
    events_ = declared_events(device, APP)
    assert events_["SceneDark"]["data"] == {"active": "xsd:boolean", "brightness": "xsd:string"}, events_
    assert "SceneMotion" in events_, events_
    # Start from a known state, "not dark": a state that doesn't change sends no event.
    params.set(Scene_DarkBelow=0)
    time.sleep(4)
    pull = EventPull(device, APP, only_app=True)
    try:
        params.set(Scene_DarkBelow=255)
        ev = pull.wait("SceneDark", timeout=20, active=1)
        assert ev["data"].get("brightness", "").isdigit(), ev
        params.set(Scene_DarkBelow=0)
        pull.wait("SceneDark", timeout=20, active=0)
    finally:
        params.set(Scene_DarkBelow=40)
