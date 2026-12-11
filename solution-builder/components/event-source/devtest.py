# claim WATCH-SLOT: Watches the events in Watch_Event1 to Watch_Event4, and logs each slot at the start
# claim WATCH-STATE: An event with a state is on while the camera says so, and the count goes up each time it turns on
# claim WATCH-SLOT-CHANGE: A changed slot subscribes again without a restart; a bad entry is reported and skipped; an empty one stops watching
# claim WATCH-PULSE: An event without a state is counted each time it happens

from devlib.lessons import pid_of

VIRTUAL_INPUT = "tns1:Device/tnsaxis:IO/VirtualInput"


@pytest.mark.claim("WATCH-SLOT")
def test_slot_logged(started, device):
    wait_log(device, APP, started, r"\]: Watch: event1 = Virtual input 1 \(state and count, port 1\)", timeout=30)


@pytest.mark.claim("WATCH-STATE")
def test_state_follows_the_event(started, virtual, device):
    wait_log(device, APP, started, r"\]: Watch: event1 = ", timeout=30)
    virtual(1, False)
    time.sleep(2)
    mark = device.log_mark(APP)
    virtual(1, True)
    on = wait_log(device, APP, mark, r"\]: Watch: Virtual input 1 \(port 1\) is on: count (\d+)", timeout=15)[0]
    first = int(on.group(1))
    virtual(1, False)
    wait_log(device, APP, mark, rf"\]: Watch: Virtual input 1 \(port 1\) is off: count {first}$", timeout=15)
    virtual(1, True)
    wait_log(device, APP, mark, rf"\]: Watch: Virtual input 1 \(port 1\) is on: count {first + 1}$", timeout=15)
    virtual(1, False)


@pytest.mark.claim("WATCH-SLOT-CHANGE")
def test_slot_change_without_restart(started, params, virtual, device):
    wait_log(device, APP, started, r"\]: Watch: event1 = ", timeout=30)
    mark = device.log_mark(APP)
    entry = f"Input two|{VIRTUAL_INPUT}|port:int=2|active"
    try:
        params.set(Watch_Event2=entry)
        one = wait_log(device, APP, mark, r"\]: Watch: event2 = Input two \(state and count, port 2\)", timeout=15)[0]
        virtual(2, True)
        wait_log(device, APP, mark, r"\]: Watch: Input two \(port 2\) is on: count \d+", timeout=15)
        # Another name for the same event: the slot subscribes again.
        params.set(Watch_Event2=entry.replace("Input two", "Input 2"))
        two = wait_log(device, APP, mark, r"\]: Watch: event2 = Input 2 \(state and count, port 2\)", timeout=15)[0]
        mark = device.log_mark(APP)
        params.set(Watch_Event3="no topic here")
        wait_log(device, APP, mark, r"\]: Watch: skipping 'no topic here': not name\|topic\|source\|state", timeout=15)
        params.set(Watch_Event2="")
        time.sleep(3)
        mark = device.log_mark(APP)
        virtual(2, False)
        virtual(2, True)
        time.sleep(4)
        assert not log_matches(device, APP, mark, r"\]: Watch: Input 2 "), "an empty slot still watches"
    finally:
        params.set(Watch_Event2="", Watch_Event3="")
        virtual(2, False)
    assert pid_of(one.string) == pid_of(two.string), "a slot change should not restart the app"


@pytest.mark.claim("WATCH-PULSE")
def test_event_without_a_state(started, params, virtual, device):
    mark = device.log_mark(APP)
    try:
        # No state name: every message of the event is something that happened.
        params.set(Watch_Event3=f"Input 3 pulse|{VIRTUAL_INPUT}|port:int=3|")
        wait_log(device, APP, mark, r"\]: Watch: event3 = Input 3 pulse \(count only, port 3\)", timeout=15)
        # The camera reports the input's state when the app subscribes: that is the first count.
        first = int(wait_log(device, APP, mark, r"\]: Watch: Input 3 pulse \(port 3\) happened: count (\d+)",
                             timeout=15)[0].group(1))
        virtual(3, True)
        wait_log(device, APP, mark, rf"\]: Watch: Input 3 pulse \(port 3\) happened: count {first + 1}$", timeout=15)
        virtual(3, False)
        wait_log(device, APP, mark, rf"\]: Watch: Input 3 pulse \(port 3\) happened: count {first + 2}$", timeout=15)
    finally:
        params.set(Watch_Event3="")
        virtual(3, False)
