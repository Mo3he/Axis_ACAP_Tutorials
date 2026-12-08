# claim OUTPUT-COLOR: The output follows the color check: active while the color matches, inverted, and as a pulse
# claim OUTPUT-STOP: The output is switched off when the app stops


def color_output(params, device, mode="follow"):
    """The output on the test port, following the color match; the color
    learned, so the match is on. Returns (port, learned color)."""
    port = output_port(device)
    params.set(Output_Port=port, Output_Follows="color/match", Output_Mode=mode, Output_PulseMs=1500)
    return port, learn(params, device)


def restore_output(params, device, port):
    params.set(Output_Mode="follow", Output_Follows="", Output_Port=2)
    switch_port(device, port, False)


@pytest.mark.claim("OUTPUT-COLOR")
def test_output_follows_color(started, params, device):
    needs_video(device)
    port, learned = color_output(params, device)
    try:
        wait_until(lambda: device.port_active(port), 20, what=f"output {port} active while the color matches")
        params.set(Color_Color=far_from(learned))
        wait_until(lambda: not device.port_active(port), 20, what=f"output {port} inactive, no match")
        params.set(Output_Mode="invert")
        wait_until(lambda: device.port_active(port), 15, what=f"output {port} active (invert, no match)")
    finally:
        restore_output(params, device, port)


@pytest.mark.claim("OUTPUT-COLOR")
def test_output_pulse_on_color(started, params, device):
    needs_video(device)
    port, learned = color_output(params, device, mode="pulse")
    try:
        time.sleep(3)  # the learned color matches from the next check on
        params.set(Color_Color=far_from(learned))
        wait_log(device, APP, device.log_mark(APP), r"\]: The color no longer matches", timeout=20)
        mark = device.log_mark(APP)
        params.set(Color_Color=learned)
        wait_log(device, APP, mark, rf"\]: Output {port}: pulse of 1500 ms \(Color matches on\)", timeout=20)
        # The camera ends the pulse by itself; the color still matches.
        wait_until(lambda: not device.port_active(port), 10, what=f"output {port} off after the pulse")
        time.sleep(3)
        assert not device.port_active(port), "a second pulse without a new match"
    finally:
        restore_output(params, device, port)


@pytest.mark.claim("OUTPUT-STOP")
def test_output_off_when_stopped(started, params, device):
    needs_video(device)
    port, learned = color_output(params, device)
    try:
        wait_until(lambda: device.port_active(port), 20, what=f"output {port} active while the color matches")
        mark = device.log_mark(APP)
        device.app_control("stop", APP)
        # Off either because the color check's last state is "off" or, if
        # not, by the output's own finish(): what counts is the port.
        wait_log(device, APP, mark, r"\]: Stopped", timeout=20)
        assert not device.port_active(port), f"output {port} still active after the stop"
    finally:
        device.app_control("start", APP)
        wait_until(lambda: device.app_status(APP) == "Running", 60, what="running again")
        restore_output(params, device, port)
