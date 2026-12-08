# claim GRAPHICS-SIGNAL: Graphics_Signal picks the reading to draw, by name or by label, without a restart


@pytest.mark.claim("GRAPHICS-SIGNAL")
def test_graphics_signal(started, params, device):
    wait_log(device, APP, started, r"\]: Graphics: showing ", timeout=60)
    mark = device.log_mark(APP)
    params.set(Graphics_Signal="Memory")
    try:
        wait_log(device, APP, mark, r"\]: Graphics: showing Memory \(health/memory\)", timeout=20)
        mark = device.log_mark(APP)
        params.set(Graphics_Signal="health/cpu_load")
        wait_log(device, APP, mark, r"\]: Graphics: showing CPU load \(health/cpu_load\)", timeout=20)
    finally:
        params.set(Graphics_Signal="")
