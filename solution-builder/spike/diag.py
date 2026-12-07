"""Solution builder spike: install a package on one camera, run it for a while,
print the app's log, and remove it again (always). Uses the harness's Device.

    python diag.py <eap> <appName> [seconds]
"""
import os
import sys
import time

from devlib.device import Device

eap, app = sys.argv[1], sys.argv[2]
seconds = int(sys.argv[3]) if len(sys.argv) > 3 else 25
d = Device()
before = d.app_status(app)
print("before:", before)
try:
    with open(eap, "rb") as f:
        r = d.post("/axis-cgi/applications/upload.cgi", files={"packfil": (os.path.basename(eap), f)})
    print("upload:", r.status_code, r.text.strip()[:200])
    d.app_control("start", app)
    time.sleep(seconds)
    print("status:", d.app_status(app))
    print("\n".join(d.app_log(app)[-80:]))
finally:
    if before is None:
        d.app_control("stop", app)
        r = d.get("/axis-cgi/applications/control.cgi", params={"action": "remove", "package": app})
        print("removed:", r.status_code, r.text.strip()[:100])
        print("after:", d.app_status(app))
