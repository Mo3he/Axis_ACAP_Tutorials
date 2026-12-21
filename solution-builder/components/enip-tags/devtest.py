# claim ENIP-READ: Reads the tags in Enip_Tags from the PLC at Enip_Address: DINT, INT, REAL and BOOL
# claim ENIP-TAG: A tag the PLC doesn't have, or an entry without a type, is logged once; the other tags are still read
# claim ENIP-OFFLINE: Reports that the PLC is unreachable once, tries again every 5 seconds, and reads again when it is back
# claim ENIP-SETTINGS: New tags apply without a restart

from devlib.lessons import pid_of


@pytest.mark.claim("ENIP-READ")
def test_enip_reads_tags(enip_server, params, device):
    _, mark = enip_server
    wait_log(device, APP, mark, r"\]: Enip: read Tank_Level 50$", timeout=15)
    wait_log(device, APP, mark, r"\]: Enip: read Temp 24\.8$", timeout=15)
    wait_log(device, APP, mark, r"\]: Enip: read Pump yes$", timeout=15)
    params.set(Enip_Tags="Speed:INT;Tank_Level:dint")
    wait_log(device, APP, mark, r"\]: Enip: read Speed -12$", timeout=15)


@pytest.mark.claim("ENIP-TAG")
def test_enip_wrong_tags(enip_server, params, device):
    mark = device.log_mark(APP)
    params.set(Enip_Tags="No_Such_Tag:DINT;Temp:REAL;Pump;Bad&name=x:DINT")
    wait_log(device, APP, mark, r"\]: Enip: Pump needs a type", timeout=15)
    wait_log(device, APP, mark, r"\]: Enip: 'Bad&name=x' isn't a tag name", timeout=15)
    wait_log(device, APP, mark, r"\]: Enip: can't read tag No_Such_Tag: PLCTAG_ERR_", timeout=15)
    wait_log(device, APP, mark, r"\]: Enip: read Temp 24\.8$", timeout=15)
    time.sleep(12)  # two more tries: logged once, and the PLC isn't called unreachable
    assert count_logged(device, mark, r"\]: Enip: can't read tag", ["Enip: can't read tag"]) == 1
    assert not log_matches(device, APP, mark, r"\]: Enip: PLC unreachable")


@pytest.mark.claim("ENIP-OFFLINE")
def test_enip_plc_goes_away_and_comes_back(enip_server, device):
    server, _ = enip_server
    mark = device.log_mark(APP)
    server.stop()
    wait_log(device, APP, mark, r"\]: Enip: no answer from the PLC at \S+: PLCTAG_ERR_\w+; trying again every 5 s",
             timeout=25)
    wait_log(device, APP, mark, r"\]: Enip: PLC unreachable \(", timeout=15)
    time.sleep(15)  # more tries: the state is reported once
    assert len(log_matches(device, APP, mark, r"\]: Enip: PLC unreachable")) == 1
    assert count_logged(device, mark, r"\]: Enip: no answer", ["Enip: no answer"]) <= 2  # reset, then refused
    server.start()
    wait_log(device, APP, mark, r"\]: Enip: PLC reachable \(", timeout=30)
    wait_log(device, APP, mark, r"\]: Enip: read Tank_Level 50$", timeout=15)


@pytest.mark.claim("ENIP-SETTINGS")
def test_enip_settings_without_restart(enip_server, params, device):
    _, mark = enip_server
    first = wait_log(device, APP, mark, r"\]: Enip: read Tank_Level 50$", timeout=15)[0]
    params.set(Enip_Tags="Speed:INT", Enip_PollSeconds="2")
    second = wait_log(device, APP, mark, r"\]: Enip: read Speed -12$", timeout=15)[0]
    assert pid_of(first.string) == pid_of(second.string), "new settings should apply without a restart"
