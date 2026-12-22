AOA = "objectanalytics"


@pytest.fixture(scope="session", autouse=True)
def aoa_scenario(device, params):
    """The parts after this one need a number: choose a scenario that counts,
    when the camera has one. `params` puts the setting back at the end."""
    if device.app_status(AOA) != "Running":
        return
    r = device.post(f"/local/{AOA}/control.cgi", json={"apiVersion": "1.0", "method": "getConfiguration"})
    found = r.json().get("data", {}).get("scenarios", []) if r.status_code == 200 else []
    ids = [s["id"] for s in found if s["type"].lower() in ("occupancyinarea", "crosslinecounting")]
    if ids:
        params.set(Aoa_Scenario=str(ids[0]), Aoa_Class="total")
