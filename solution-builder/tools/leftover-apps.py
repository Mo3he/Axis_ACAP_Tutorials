"""Exit 1 if a solution builder test app is still installed on the camera
(DEV_IP, DEV_USER, DEV_PW). Used by devtest-g3.sh after every camera."""
from devlib.device import Device

PREFIXES = ("color_", "health_", "my_solution", "sol_")
d = Device()
left = [a for a in d.apps() if a.startswith(PREFIXES)]
print(f"   {d.ip}: test apps left: {', '.join(left) if left else 'none'}")
raise SystemExit(1 if left else 0)
