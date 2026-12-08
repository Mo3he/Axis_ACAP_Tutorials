"""Exit 1 if a solution builder test app is still installed on the camera
(DEV_IP, DEV_USER, DEV_PW; SB_APPS: the recipes' app names). Used by devtest-g3.sh after every camera."""
import os

from devlib.device import Device

# Every recipe's app (SB_APPS, from devtest-g3.sh), the I/O lessons, and the
# builder's default name.
NAMES = set(filter(None, os.environ.get("SB_APPS", "").split(","))) | {"my_solution"}
PREFIXES = ("io_", "sol_")
d = Device()
left = [a for a in d.apps() if a in NAMES or a.startswith(PREFIXES)]
print(f"   {d.ip}: test apps left: {', '.join(left) if left else 'none'}")
raise SystemExit(1 if left else 0)
