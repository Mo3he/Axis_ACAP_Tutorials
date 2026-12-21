# claim AOA-COUNT: Reads the count of an occupancy or crossline scenario at the start, the same as Object Analytics says itself
# claim AOA-IN-OUT: In minus out with two crossline scenarios starts at 0, never goes below 0, and is kept over a restart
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
    names = ("Aoa_Scenario", "Aoa_ScenarioOut", "Aoa_Class")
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
    pair = [{"id": i, "name": f"devtest {way}", "type": "crosslinecounting",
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


@pytest.mark.claim("AOA-IN-OUT")
def test_aoa_in_minus_out(started, aoa, device, crossline_pair):
    ids = crossline_pair
    mark = device.log_mark(APP)
    aoa.set(Aoa_Scenario=str(ids[0]), Aoa_ScenarioOut=str(ids[1]), Aoa_Class="total")
    wait_log(device, APP, mark, r"\]: Aoa: in minus out starts at 0$", timeout=20)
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
