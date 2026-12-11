

@pytest.fixture
def virtual(device):
    """Switches the camera's virtual inputs (VAPIX), and turns off the ones it used."""
    used = set()

    def switch(port, on):
        used.add(port)
        r = device.get(f"/axis-cgi/virtualinput/{'activate' if on else 'deactivate'}.cgi?schemaversion=1&port={port}")
        assert r.status_code == 200 and "Error" not in r.text, f"virtual input {port}: {r.text[:200]}"

    yield switch
    for port in used:
        device.get(f"/axis-cgi/virtualinput/deactivate.cgi?schemaversion=1&port={port}")
