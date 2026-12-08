# claim COLOR-FRAMES: Opens 640x360 NV12 frames
# claim COLOR-LEARN: With no target color, learns the area's color and saves it as Color_Color
# claim COLOR-STATE: The match state follows a new answer after two steady seconds


def far_from(hexcolor):
    """A color as far as possible from the given one."""
    hexcolor = hexcolor.lstrip("#")
    return "#" + "".join("00" if int(hexcolor[i:i + 2], 16) > 127 else "ff" for i in (0, 2, 4))


def learn(params, device, tolerance=40):
    """Clears the target color; returns the color the app learns instead."""
    # Only a change is reported to the app: if the setting is empty already
    # (the app's own save of a color it just learned may not have landed
    # yet), set another color first.
    if not params.get("Color_Color"):
        params.set(Color_Color="#808080")
        time.sleep(1)
    mark = device.log_mark(APP)
    params.set(Color_Color="", Color_Tolerance=tolerance)
    try:
        return wait_log(device, APP, mark, r"\]: Learned the target color (#[0-9a-f]{6})", timeout=15)[0].group(1)
    except AssertionError as e:
        tail = "\n".join(device.app_log(APP)[-15:])
        raise AssertionError(f"{e}\nColor_Color now {params.get('Color_Color')!r}\n{tail}") from None


@pytest.mark.claim("COLOR-FRAMES")
def test_color_frames(started, device):
    needs_video(device)
    wait_log(device, APP, started, r"\]: Camera 1, frames: \d+x\d+ NV12, row pitch \d+", timeout=30)
    wait_log(device, APP, started, r"\]: First frame", timeout=30)


@pytest.mark.claim("COLOR-LEARN")
def test_color_learns_and_saves(started, params, device):
    needs_video(device)
    learned = learn(params, device)
    wait_until(lambda: params.get("Color_Color") == learned, 10, what="learned color saved as Color_Color")


@pytest.mark.claim("COLOR-STATE")
def test_color_state_follows(started, params, device):
    needs_video(device)
    learned = learn(params, device)
    mark = device.log_mark(APP)
    params.set(Color_Color=far_from(learned))
    wait_log(device, APP, mark, r"\]: The color no longer matches", timeout=20)
    params.set(Color_Color="")
