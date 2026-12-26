# claim EVENTS-COLOR: The Color matches event follows the color check, with the seen color as data
# claim EVENTS-RULE: A camera rule with the Color matches condition runs its action while the color matches


@pytest.mark.claim("EVENTS-COLOR")
def test_color_event_follows(started, params, device):
    needs_video(device)
    from devlib.lessons import EventPull, declared_events
    events_ = declared_events(device, APP)
    assert events_["ColorMatch"]["data"] == {"active": "xsd:boolean", "seen_color": "xsd:string"}, events_
    assert events_["ColorMatchRule"]["data"] == {"active": "xsd:boolean"}, events_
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


@pytest.mark.claim("EVENTS-RULE")
def test_rule_on_the_color_event(started, params, device):
    needs_video(device)
    from devlib.lessons import frames
    from devlib.rules import overlay_text_while, red
    size = (320, 180)

    def red_pixels():
        return red(frames(device, seconds=1, size=size)[-1], size)
    learned = learn(params, device)
    params.set(Color_Color=far_from(learned))
    time.sleep(3)
    with overlay_text_while(device, APP, "ColorMatchRule", "Color matches"):
        before = red_pixels()
        params.set(Color_Color=learned)
        on = wait_until(lambda: (lambda n: n if n > before + 100 else None)(red_pixels()), 30,
                        what="the rule's text in the video")
        params.set(Color_Color=far_from(learned))
        wait_until(lambda: red_pixels() < before + (on - before) / 5, 40, what="the rule's text gone again")
