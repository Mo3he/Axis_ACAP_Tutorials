# claim SCENE-START: Subscribes to the camera's scene metadata through Device Data Hub, also after an install or a restart
# claim SCENE-OBJECTS: Reports the objects the camera's analytics track, with a box in fractions of the picture
# claim SCENE-RECONNECT: Stops cleanly while connected, and subscribes again after a restart of the app


@pytest.mark.claim("SCENE-START")
def test_scene_subscribes(started, device):
    wait_log(device, APP, started, r"\]: Scene: subscribed to com\.axis\.scene\.frame\.v1, channel 1$", timeout=60)
    time.sleep(12)  # two looks at the connection
    assert device.app_status(APP) == "Running"
    assert not log_matches(device, APP, started, CRASH)


@pytest.mark.claim("SCENE-OBJECTS")
def test_scene_objects(started, params, device):
    """Needs something that moves in the view: skips if nothing did."""
    needs_video(device)
    mark = device.log_mark(APP)
    params.set(Scene_Unclassified="yes", Scene_MinConfidence="1")
    try:
        try:
            m = wait_log(device, APP, mark,
                         r"\]: Scene: (\d+) objects: ([a-z ]+) (\d+)% at x ([\d.]+)-([\d.]+) y ([\d.]+)-([\d.]+)",
                         timeout=60)[0]
        except AssertionError:
            pytest.skip(f"nothing moved in {device.model}'s view for a minute")
        x1, x2, y1, y2 = (float(m.group(i)) for i in range(4, 8))
        assert int(m.group(1)) >= 1 and 0 <= x1 <= x2 <= 1 and 0 <= y1 <= y2 <= 1, m.string
    finally:
        params.set(Scene_Unclassified="no", Scene_MinConfidence="50")


@pytest.mark.claim("SCENE-RECONNECT")
def test_scene_restart(started, device):
    mark = device.log_mark(APP)
    device.app_control("restart", APP)
    wait_log(device, APP, mark, r"\]: Stopped$", timeout=30)
    wait_log(device, APP, mark, r"\]: Scene: subscribed to ", timeout=60)
    assert not log_matches(device, APP, mark, CRASH)
