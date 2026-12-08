# claim PAGE-SERVED: The settings page is served behind the camera's login, with a section per component
# claim PAGE-SAVES: Saving on the page (param.cgi update) reaches the app without a restart


@pytest.mark.claim("PAGE-SERVED")
def test_page_served(started, device):
    r = device.get(f"/local/{APP}/index.html")
    assert r.status_code == 200, r.status_code
    assert "/axis-cgi/param.cgi" in r.text and "/axis-cgi/admin/systemlog.cgi" in r.text
    assert 'id="settings-' in r.text, "no component sections"


def number_field(device, params):
    """A number setting on the page, and a new value for it within its range:
    (name, old, new)."""
    html = device.get(f"/local/{APP}/index.html").text
    fields = re.findall(r'type="number" min="(-?\d+)" max="(-?\d+)" data-param="(\w+)"', html)
    low, high, name = next(f for f in fields if f[2] != "Video_Camera")
    old = params.get(name)
    value = int(old) + 1 if int(old) + 1 <= int(high) else int(old) - 1
    return name, old, str(value)


@pytest.mark.claim("PAGE-SAVES")
def test_page_save_reaches_app(started, params, device):
    wait_log(device, APP, started, r"\]: Running", timeout=30)
    mark = device.log_mark(APP)
    # What the page's Save button sends: param.cgi?action=update&root.<app>.<name>=...
    # A harmless setting, changed and put back.
    name, old, new = number_field(device, params)
    params.set(**{name: new})
    try:
        wait_log(device, APP, mark, r"\]: Settings changed", timeout=15)
    finally:
        params.set(**{name: old})


# claim PAGE-BROWSER: In a browser, the page shows every section, fills in the settings, and saves a change
PAGE_SCRIPT = r'''
import json, os
from playwright.sync_api import sync_playwright

cfg = json.loads(os.environ["CFG"])
out = {"errors": [], "failed": []}
with sync_playwright() as p:
    browser = p.chromium.launch()
    ctx = browser.new_context(http_credentials={"username": cfg["user"], "password": cfg["password"]},
                              viewport={"width": 900, "height": 1400})
    page = ctx.new_page()
    page.on("pageerror", lambda e: out["errors"].append(str(e)))
    page.on("requestfailed", lambda r: out["failed"].append(r.url))
    page.goto(f"http://{cfg['ip']}/local/{cfg['app']}/index.html")
    page.wait_for_timeout(5000)
    out["sections"] = page.eval_on_selector_all("section[id^=settings-]", "els => els.map(e => e.id)")
    out["fields"] = page.eval_on_selector_all(
        "[data-param]", "els => Object.fromEntries(els.filter(e => e.type !== 'password').map(e => [e.dataset.param, e.value]))")
    out["picture"] = page.evaluate("() => { const i = document.getElementById('colorPicture'); return i ? i.naturalWidth : null }")
    name, value = cfg["change"]
    page.fill(f"[data-param='{name}']", value)
    page.locator(f"section:has([data-param='{name}']) button.save").click()
    page.wait_for_timeout(2000)
    out["saved_note"] = page.locator(f"section:has([data-param='{name}']) .saved").inner_text()
    browser.close()
print(json.dumps(out))
'''


@pytest.mark.claim("PAGE-BROWSER")
def test_page_in_a_browser(started, params, device):
    from devlib.browser import Browser
    current = {k.split(".")[-1]: v for k, v in params.all().items()}
    name, old, new = number_field(device, params)
    browser = Browser()
    try:
        result = browser.run(PAGE_SCRIPT, {"ip": device.ip, "user": device.user, "password": device.password,
                                           "app": APP, "change": [name, new]}, timeout=300)
        saved = params.get(name)
    finally:
        browser.close()
        params.set(**{name: old})
    assert not result["errors"], result["errors"]
    assert result["sections"], "no component sections"
    # The fields show the camera's values (passwords aside; the area picker
    # writes the area with one decimal).
    wrong = {k: v for k, v in result["fields"].items()
             if k in current and k not in (name, "Color_Area") and v != current[k]}
    assert not wrong, f"fields not filled from the camera: {wrong}"
    if result["picture"] is not None:
        assert result["picture"] > 0, "the color check's picture didn't load"
    assert result["saved_note"] == "Saved", result
    assert saved == new, f"{name} is {saved!r} after saving {new!r} on the page"
