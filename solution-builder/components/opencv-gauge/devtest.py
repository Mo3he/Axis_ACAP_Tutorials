# claim GAUGE-READ: Looks for the needle once a second and logs the reading, or that there's no needle


@pytest.mark.claim("GAUGE-READ")
def test_gauge_reads_once_a_second(started, device):
    needs_video(device)
    mark = device.log_mark(APP)
    time.sleep(6)
    n = count_logged(device, mark, r"\]: (Needle at [\d.]+% of the scale: value -?[\d.]+|No needle found)",
                     ["Needle at", "No needle"])
    assert n >= 4, f"{n} gauge readings in 6 s"
