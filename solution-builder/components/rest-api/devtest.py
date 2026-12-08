# claim API-STATUS: GET api/status, behind the camera's login, answers with the newest readings and states as JSON
# claim API-EVENTS: GET api/events is a live stream (Server-Sent Events) that starts with the status
# claim API-ERRORS: Other methods and paths get 405 and 404, as JSON


@pytest.mark.claim("API-STATUS")
def test_api_status(started, device):
    wait_log(device, APP, started, r"\]: REST API listening on 127\.0\.0\.1:2306", timeout=30)

    def reported():
        r = device.get(f"/local/{APP}/api/status")
        assert r.status_code == 200, (r.status_code, r.text[:200])
        status = r.json()
        assert set(status) == {"readings", "states", "detections"}, status
        return status if status["readings"] or status["states"] or status["detections"] else None
    status = wait_until(reported, 60, what="something in api/status")
    for key, item in {**status["readings"], **status["states"]}.items():
        assert "/" in key and item["label"], (key, item)
    import requests
    assert requests.get(device.url(f"/local/{APP}/api/status"), timeout=20).status_code == 401


@pytest.mark.claim("API-EVENTS")
def test_api_events(started, device):
    wait_log(device, APP, started, r"\]: REST API listening on", timeout=30)
    with device.session.get(device.url(f"/local/{APP}/api/events"), stream=True, timeout=20) as r:
        assert r.status_code == 200, r.status_code
        assert r.headers["Content-Type"].startswith("text/event-stream"), r.headers
        first = next(line for line in r.iter_lines(decode_unicode=True) if line.startswith("data: "))
    assert "readings" in json.loads(first[len("data: "):]), first


@pytest.mark.claim("API-ERRORS")
def test_api_errors(started, device):
    wait_log(device, APP, started, r"\]: REST API listening on", timeout=30)
    r = device.post(f"/local/{APP}/api/status", data="x")
    assert r.status_code == 405 and "error" in r.json(), (r.status_code, r.text[:200])
    r = device.get(f"/local/{APP}/api/nothing")
    assert r.status_code == 404 and "error" in r.json(), (r.status_code, r.text[:200])
