# claim API-PAGE: The settings page shows the live status from api/events


@pytest.mark.claim("API-PAGE")
def test_api_live_status_on_page(started, device):
    html = device.get(f"/local/{APP}/index.html").text
    assert 'id="apiStatus"' in html and 'new EventSource("api/events")' in html
