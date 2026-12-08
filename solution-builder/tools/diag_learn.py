"""Solution builder diagnosis: does clearing Color_Color make the app learn again?
Installs, clears the color three times, prints the log, removes the app."""
import os
import sys
import time

from devlib.device import Device

eap, app = sys.argv[1], sys.argv[2]
d = Device()
assert d.app_status(app) is None, "already installed"
try:
    with open(eap, "rb") as f:
        print("upload", d.post("/axis-cgi/applications/upload.cgi", files={"packfil": (os.path.basename(eap), f)}).text.strip())
    d.app_control("start", app)
    time.sleep(8)
    for i in range(3):
        r = d.get("/axis-cgi/param.cgi", params={"action": "update", f"root.{app}.Color_Color": ""})
        print(time.strftime("%H:%M:%S"), "clear", r.text.strip())
        time.sleep(6)
        print("  now", d.params(f"root.{app}").get(f"root.{app}.Color_Color"))
    print("\n".join(l for l in d.app_log(app)[-40:] if "Settings" in l or "Learn" in l or "color" in l.lower()))
finally:
    d.app_control("stop", app)
    print("remove", d.get("/axis-cgi/applications/control.cgi", params={"action": "remove", "package": app}).text.strip())
    print("after", d.app_status(app))
