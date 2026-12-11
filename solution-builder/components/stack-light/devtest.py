# claim LIGHT-STEADY: Says which lamp is lit, or off, once it has seen the lamps for four seconds
# claim LIGHT-BLINKING: A lamp that blinks one to two times a second is reported as blinking, and steady again when it stops
# claim LIGHT-NAMES: New names in Light_Names change what the log says, without a restart
# claim LIGHT-COLOR: When the lit lamp's color doesn't fit its name, the log says to check the lamp boxes
# claim LIGHT-EXTRA: More than three boxes in Light_Lamps: the first three are used and the log says so
# claim LIGHT-NIGHT: In black and white (night mode) the log says the picture has no color

LIGHT_NAMES = ["red", "amber", "green"]


@pytest.mark.claim("LIGHT-STEADY")
def test_light_steady(stack, device):
    for name in LIGHT_NAMES:
        mark = device.log_mark(APP)
        stack.show(light=name, blink=0)
        wait_log(device, APP, mark, rf"\]: Stack light: {name}, steady", timeout=30)
    mark = device.log_mark(APP)
    stack.show(light="off")
    wait_log(device, APP, mark, r"\]: Stack light: off", timeout=30)


@pytest.mark.claim("LIGHT-BLINKING")
def test_light_blinking(stack, device):
    for name, rate in (("red", 1), ("green", 2), ("amber", 1)):
        mark = device.log_mark(APP)
        stack.show(light=name, blink=rate)
        wait_log(device, APP, mark, rf"\]: Stack light: {name}, blinking", timeout=30)
    mark = device.log_mark(APP)
    stack.show(light="amber", blink=0)
    wait_log(device, APP, mark, r"\]: Stack light: amber, steady", timeout=30)


@pytest.mark.claim("LIGHT-NAMES")
def test_light_names(stack, params, device):
    stack.show(light="amber", blink=0)
    mark = device.log_mark(APP)
    params.set(Light_Names="stop,wait,run")
    wait_log(device, APP, mark, r"\]: Stack light: wait, steady", timeout=30)


@pytest.mark.claim("LIGHT-COLOR")
def test_light_color(stack, params, device):
    stack.show(light="red", blink=0)
    mark = device.log_mark(APP)
    params.set(Light_Names="green,amber,red")  # upside down: the red lamp is called green
    wait_log(device, APP, mark, r"\]: The green lamp looks the wrong color \(hue \d+ degrees\): check the lamp boxes",
             timeout=30)


@pytest.mark.claim("LIGHT-EXTRA")
def test_light_extra_boxes(stack, params, device):
    boxes = params.get("Light_Lamps")
    mark = device.log_mark(APP)
    params.set(Light_Lamps=boxes + ";1,1,5,5")
    wait_log(device, APP, mark, r"\]: Light_Lamps has 4 boxes: only the first 3 are used", timeout=20)


@pytest.mark.claim("LIGHT-NIGHT")
def test_light_night(stack, device):
    stack.show(light="green", blink=0)
    before = device.param("root.ImageSource.I0.DayNight.IrCutFilter", "yes")
    mark = device.log_mark(APP)
    try:
        r = device.get("/axis-cgi/param.cgi?action=update&ImageSource.I0.DayNight.IrCutFilter=no")
        assert r.text.startswith("OK"), r.text
        wait_log(device, APP, mark, r"\]: The picture has no color: is the camera in night mode\?", timeout=40)
    finally:
        device.get(f"/axis-cgi/param.cgi?action=update&ImageSource.I0.DayNight.IrCutFilter={before}")
