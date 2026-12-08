# claim BOXES-START: Opens the Bounding Box API on the detector's view and keeps running


@pytest.mark.claim("BOXES-START")
def test_boxes_start(started, device):
    wait_log(device, APP, started, r"\]: Running", timeout=60)
    time.sleep(10)
    assert device.app_status(APP) == "Running"
    assert not log_matches(device, APP, started, r"Bounding Box API|" + CRASH)
