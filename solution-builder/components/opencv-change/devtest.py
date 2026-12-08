# claim CHANGE-REFERENCE: Change_NewReference=yes saves the view as the reference and goes back to no
# claim CHANGE-COMPARE: Logs once a second how much of the area differs; a changed picture turns the state on


@pytest.mark.claim("CHANGE-REFERENCE")
def test_change_new_reference(started, params, device):
    needs_video(device)
    mark = device.log_mark(APP)
    params.set(Change_NewReference="yes")
    wait_log(device, APP, mark, r"\]: Saved this view as the reference", timeout=15)
    wait_until(lambda: params.get("Change_NewReference") == "no", 10, what="Change_NewReference back to no")


@pytest.mark.claim("CHANGE-COMPARE")
def test_change_state_follows_the_picture(started, params, device):
    needs_picture(device)
    from devlib.lessons import BRIGHTNESS, DeviceParams
    mark = device.log_mark(APP)
    params.set(Change_NewReference="yes", Change_MinChange=20)
    wait_log(device, APP, mark, r"\]: Saved this view as the reference", timeout=15)
    wait_log(device, APP, mark, r"\]: \d+% of the area differs from the reference", timeout=10)
    brightness = DeviceParams(device, BRIGHTNESS)
    try:
        mark = device.log_mark(APP)
        brightness.set(Brightness=0)
        wait_log(device, APP, mark, r"\]: The area changed", timeout=30)
    finally:
        brightness.restore()
    params.set(Change_NewReference="yes")
