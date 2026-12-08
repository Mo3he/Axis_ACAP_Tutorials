# claim SCENE-LOG: Logs the brightness and the motion once a second, as lesson 1 does
# claim SCENE-DARK: The dark state follows Scene_DarkBelow after two steady seconds
# claim SCENE-MOTION: A sudden change of the picture turns the motion state on, and three quiet seconds off


@pytest.mark.claim("SCENE-LOG")
def test_scene_once_a_second(started, device):
    needs_video(device)
    wait_log(device, APP, started, r"\]: First frame", timeout=30)
    mark = device.log_mark(APP)
    time.sleep(6)
    lines = log_matches(device, APP, mark, r"\]: brightness +([\d.]+) / 255   motion +([\d.]+)")
    n = count_logged(device, mark, r"\]: brightness +([\d.]+) / 255", ["brightness"])
    assert n >= 4, f"{n} measurements in 6 s"
    assert all(0 <= float(m.group(1)) <= 255 for m in lines)


@pytest.mark.claim("SCENE-DARK")
def test_scene_dark_follows_the_setting(started, params, device):
    needs_video(device)
    # Any picture is darker than 255 and not darker than 0, even a black one.
    # Start from "light", since a black picture is dark from the start.
    params.set(Scene_DarkBelow=0)
    time.sleep(4)
    mark = device.log_mark(APP)
    params.set(Scene_DarkBelow=255)
    try:
        wait_log(device, APP, mark, r"\]: The picture is dark", timeout=20)
        mark = device.log_mark(APP)
        params.set(Scene_DarkBelow=0)
        wait_log(device, APP, mark, r"\]: The picture is light again", timeout=20)
    finally:
        params.set(Scene_DarkBelow=40)


@pytest.mark.claim("SCENE-MOTION")
def test_scene_motion_on_and_off(started, params, device):
    needs_picture(device)
    from devlib.lessons import BRIGHTNESS, DeviceParams
    params.set(Scene_MotionAbove=8)
    wait_log(device, APP, started, r"\]: First frame", timeout=30)
    time.sleep(5)  # past the exposure settling after the start
    brightness = DeviceParams(device, BRIGHTNESS)
    mark = device.log_mark(APP)
    try:
        brightness.set(Brightness=0)
        wait_log(device, APP, mark, r"\]: Motion started", timeout=20)
    finally:
        brightness.restore()
    wait_log(device, APP, mark, r"\]: Motion stopped", timeout=60)
