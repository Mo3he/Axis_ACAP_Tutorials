# claim WATCH-RESULTS: The other parts get the state, with the event's name and count: at the start, and at every change


@pytest.mark.claim("WATCH-RESULTS")
def test_state_reaches_the_log(started, virtual, device):
    wait_log(device, APP, started, r"\]: State: Virtual input 1 (on|off) \(count \d+, name Virtual input 1\) \[at start\]",
             timeout=30)
    virtual(1, False)
    time.sleep(2)
    mark = device.log_mark(APP)
    virtual(1, True)
    wait_log(device, APP, mark, r"\]: State: Virtual input 1 on \(count \d+, name Virtual input 1\)$", timeout=15)
    virtual(1, False)
    wait_log(device, APP, mark, r"\]: State: Virtual input 1 off \(count \d+, name Virtual input 1\)$", timeout=15)
