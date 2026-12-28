# claim AOA-COUNT: Reads the count of an occupancy or crossline scenario at the start, the same as Object Analytics says itself
# claim AOA-PEOPLE: Counts only people with Aoa_Class at human, the same as Object Analytics says itself
# claim AOA-EVENT: Hears a new count from Object Analytics within seconds, without waiting for the 30 second check
# claim AOA-IN-OUT: In minus out with two crossline scenarios starts, and is kept over a restart
# claim AOA-WRONG: A scenario that isn't there or doesn't count is explained in the log
# claim AOA-GONE: Notices within a minute that Object Analytics stopped, and reads the count again when it's back

AOA = "objectanalytics"


def aoa_ask(device, method, **params):
    r = device.post(f"/local/{AOA}/control.cgi", json={"apiVersion": "1.0", "method": method, "params": params})
    return r.json() if r.status_code == 200 else {}


def aoa_ids(device, kind):
    if device.app_status(AOA) != "Running":
        pytest.skip("AXIS Object Analytics is not running")
    found = aoa_ask(device, "getConfiguration").get("data", {}).get("scenarios", [])
    return [s["id"] for s in found if s["type"].lower() == kind.lower()]


@pytest.fixture
def aoa(params):
    names = ("Aoa_Scenario", "Aoa_ScenarioOut", "Aoa_Class", "Aoa_ZeroHour")
    before = {n: params.get(n) for n in names}
    yield params
    params.set(**before)


def aoa_choose_none(device, aoa, **more):
    """Choose a scenario that isn't there, and wait until the app has seen it:
    a change right after the start can take seconds to reach it."""
    mark = device.log_mark(APP)
    aoa.set(Aoa_Scenario="999", **more)
    wait_log(device, APP, mark, r"\]: Aoa: no count: AXIS Object Analytics: there is no scenario 999", timeout=30)


@pytest.fixture
def crossline_pair(device, aoa):
    """Two crossline counting scenarios, in and out. A camera with no scenario
    that counts gets a pair for the test, and its own configuration back after
    it. One that has some is left alone: its counts are somebody's."""
    ids = aoa_ids(device, "crosslineCounting")
    if len(ids) >= 2:
        yield ids[:2]
        return
    if ids or aoa_ids(device, "occupancyInArea"):
        pytest.skip("needs two crossline counting scenarios, and this camera counts something else")
    config = aoa_ask(device, "getConfiguration")["data"]
    used = [s["id"] for s in config["scenarios"]]
    new = [max(used, default=0) + n for n in (1, 2)]
    pair = [{"id": i, "name": f"devtest {way[:5]}", "type": "crosslinecounting",
             "devices": [{"id": config["devices"][0]["id"]}],
             "triggers": [{"type": "countingLine", "countingDirection": way, "vertices": [[0, -0.9], [0, 0.9]]}],
             "filters": [], "objectClassifications": [{"type": "human"}]} for i, way in zip(new, ("leftToRight", "rightToLeft"))]
    import os

    from devlib.report import journal, journal_dir
    undo = os.path.join(journal_dir(), f"aoa-{device.ip}")
    with open(undo, "w") as f:  # an interrupted run is rolled back too
        f.write(f"/local/{AOA}/control.cgi\n"
                + json.dumps({"apiVersion": "1.0", "method": "setConfiguration", "params": config}) + "\n")
    journal("post", undo)
    changed = dict(config, scenarios=config["scenarios"] + pair)
    answer = aoa_ask(device, "setConfiguration", **changed)
    try:
        assert "error" not in answer, f"Object Analytics did not take the test scenarios: {answer['error']}"
        yield new
    finally:
        aoa_ask(device, "setConfiguration", **config)
        assert aoa_ask(device, "getConfiguration")["data"] == config, "Object Analytics kept the test scenarios"


@pytest.mark.claim("AOA-COUNT")
@pytest.mark.parametrize("kind,method", [("occupancyInArea", "getOccupancy"),
                                         ("crosslineCounting", "getAccumulatedCounts")])
def test_aoa_count(started, aoa, device, kind, method, request):
    ids = aoa_ids(device, kind)
    if not ids and kind == "crosslineCounting":
        ids = request.getfixturevalue("crossline_pair")
    if not ids:
        pytest.skip(f"no {kind} scenario in Object Analytics")
    # From another choice first, so that the count is read anew.
    aoa_choose_none(device, aoa, Aoa_ScenarioOut="0", Aoa_Class="total")
    for _ in range(4):  # somebody may walk by between the two readings
        before = aoa_ask(device, method, scenario=ids[0])["data"]["total"]
        mark = device.log_mark(APP)
        aoa.set(Aoa_Scenario=str(ids[0]))
        wait_log(device, APP, mark, rf"\]: Aoa: using scenario {ids[0]} \(.*\), counting all objects$", timeout=20)
        got = int(wait_log(device, APP, mark, r"\]: Aoa: count (\d+)$", timeout=10)[0].group(1))
        after = aoa_ask(device, method, scenario=ids[0])["data"]["total"]
        if before == after:
            assert got == before
            return
        aoa_choose_none(device, aoa)
    pytest.skip("the count never stood still")


@pytest.mark.claim("AOA-COUNT")
def test_aoa_count_negative_id(started, aoa, device):
    """Cameras used with AXIS Camera Station can have scenarios with a negative ID."""
    from devlib.aoa import NEGATIVE_ID, added
    if device.app_status(AOA) != "Running":
        pytest.skip("AXIS Object Analytics is not running")
    if aoa_ids(device, "occupancyInArea") or aoa_ids(device, "crosslineCounting"):
        pytest.skip("this camera counts something, and its counts are somebody's")
    aoa_choose_none(device, aoa, Aoa_ScenarioOut="0", Aoa_Class="total")
    with added(device, "occupancyInArea", NEGATIVE_ID):
        mark = device.log_mark(APP)
        aoa.set(Aoa_Scenario=str(NEGATIVE_ID))
        wait_log(device, APP, mark, rf"\]: Aoa: using scenario {NEGATIVE_ID} \(.*\), counting all objects$", timeout=40)
        wait_log(device, APP, mark, r"\]: Aoa: count (\d+)$", timeout=10)
        aoa_choose_none(device, aoa)


@pytest.mark.claim("AOA-PEOPLE")
def test_aoa_people(started, aoa, device):
    ids = aoa_ids(device, "occupancyInArea")
    if not ids:
        pytest.skip("no occupancyInArea scenario in Object Analytics")
    for _ in range(4):  # somebody may walk by between the two readings
        aoa_choose_none(device, aoa, Aoa_ScenarioOut="0", Aoa_Class="human")
        before = aoa_ask(device, "getOccupancy", scenario=ids[0])["data"]
        if "human" not in before:
            pytest.skip("the scenario doesn't count people")
        mark = device.log_mark(APP)
        aoa.set(Aoa_Scenario=str(ids[0]))
        wait_log(device, APP, mark, rf"\]: Aoa: using scenario {ids[0]} \(.*\), counting people$", timeout=20)
        got = int(wait_log(device, APP, mark, r"\]: Aoa: count (\d+)$", timeout=10)[0].group(1))
        if aoa_ask(device, "getOccupancy", scenario=ids[0])["data"]["human"] == before["human"]:
            assert got == before["human"]
            return
    pytest.skip("the count never stood still")


@pytest.mark.claim("AOA-EVENT")
def test_aoa_event(started, aoa, device):
    """Needs something that moves: waits up to 90 seconds for a new count."""
    ids = aoa_ids(device, "occupancyInArea")
    if not ids:
        pytest.skip("no occupancyInArea scenario in Object Analytics")
    aoa_choose_none(device, aoa, Aoa_ScenarioOut="0", Aoa_Class="total")
    mark = device.log_mark(APP)
    aoa.set(Aoa_Scenario=str(ids[0]))
    wait_log(device, APP, mark, rf"\]: Aoa: using scenario {ids[0]} ", timeout=20)
    seen = late = 0
    last = aoa_ask(device, "getOccupancy", scenario=ids[0])["data"]["total"]
    end = time.time() + 90
    while time.time() < end and seen < 3:
        time.sleep(1)
        now = aoa_ask(device, "getOccupancy", scenario=ids[0])["data"]["total"]
        if now == last:
            continue
        last = now
        time.sleep(3)
        counts = [int(m.group(1)) for m in log_matches(device, APP, mark, r"\]: Aoa: count (\d+)$")]
        seen += 1
        late += now not in counts[-3:]
    if not seen:
        pytest.skip("nothing moved: the count never changed")
    # The 30 second check alone would be too late for nearly all of them.
    assert late == 0, f"{late} of {seen} new counts did not reach the app within 3 seconds"


@pytest.mark.claim("AOA-IN-OUT")
def test_aoa_in_minus_out(started, aoa, device, crossline_pair):
    ids = crossline_pair
    mark = device.log_mark(APP)
    aoa.set(Aoa_Scenario=str(ids[0]), Aoa_ScenarioOut=str(ids[1]), Aoa_Class="total")
    # "The saved count" when an earlier run counted with the same two scenarios.
    wait_log(device, APP, mark, r"\]: Aoa: (in minus out starts at 0|the saved count is \d+)$", timeout=20)
    wait_log(device, APP, mark, rf"\]: Aoa: using scenario {ids[0]} for in and {ids[1]} for out", timeout=10)
    time.sleep(2)
    last = log_matches(device, APP, mark, r"\]: Aoa: count (\d+)$")[-1].group(1)
    mark = device.log_mark(APP)
    device.app_control("restart", APP)
    saved = wait_log(device, APP, mark, r"\]: Aoa: the saved count is (\d+)$", timeout=40)[0].group(1)
    assert saved == last or len(log_matches(device, APP, mark, r"\]: Aoa: count ")) > 1, f"{last} became {saved}"
    assert not log_matches(device, APP, mark, r"\]: Aoa: in minus out starts at 0$")


@pytest.mark.claim("AOA-WRONG")
def test_aoa_wrong_scenario(started, aoa, device):
    other = aoa_ids(device, "motion")
    mark = device.log_mark(APP)
    aoa.set(Aoa_Scenario="999", Aoa_ScenarioOut="0")
    wait_log(device, APP, mark, r"\]: Aoa: no count: AXIS Object Analytics: there is no scenario 999\. There is: ",
             timeout=20)
    if other:
        aoa.set(Aoa_Scenario=str(other[0]))
        wait_log(device, APP, mark, rf"\]: Aoa: no count: .*: scenario {other[0]} is of type motion", timeout=20)
    assert device.app_status(APP) == "Running"


@pytest.mark.claim("AOA-GONE")
def test_aoa_stops_and_comes_back(started, aoa, device, request):
    ids = aoa_ids(device, "occupancyInArea") + aoa_ids(device, "crosslineCounting")
    if not ids:
        ids = request.getfixturevalue("crossline_pair")
    aoa_choose_none(device, aoa)  # choosing the same scenario again would change nothing
    mark = device.log_mark(APP)
    aoa.set(Aoa_Scenario=str(ids[0]), Aoa_Class="total")
    wait_log(device, APP, mark, rf"\]: Aoa: using scenario {ids[0]} ", timeout=20)
    mark = device.log_mark(APP)
    device.app_control("stop", AOA)
    try:
        wait_log(device, APP, mark, r"\]: Aoa: no count: AXIS Object Analytics: ", timeout=60)
    finally:
        device.app_control("start", AOA)
    wait_log(device, APP, mark, rf"\]: Aoa: using scenario {ids[0]} ", timeout=120)
    assert not log_matches(device, APP, mark, CRASH)
