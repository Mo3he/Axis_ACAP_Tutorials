# claim MEASURE-LOG: Logs the brightness, center color and edges once a second


@pytest.mark.claim("MEASURE-LOG")
def test_measure_once_a_second(started, device):
    needs_video(device)
    mark = device.log_mark(APP)
    time.sleep(6)
    lines = log_matches(device, APP, mark, r"\]: brightness +(\d+) +center (#[0-9a-f]{6}) +edges +([\d.]+)%")
    assert len(lines) >= 4, f"{len(lines)} measurements in 6 s"
    assert all(0 <= int(m.group(1)) <= 255 for m in lines)
