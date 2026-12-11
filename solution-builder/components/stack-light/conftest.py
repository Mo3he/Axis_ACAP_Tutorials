

from devlib.lessons import needs_video  # noqa: E402
from devlib.screen import lit_box, screen, still  # noqa: E402

LIGHT_NAMES = ["red", "amber", "green"]


@pytest.fixture(scope="module")
def lamps(device):
    """The test screen's three lamps, found in the camera's picture, with the
    gauge beside them, as on a machine's panel: its white face keeps the
    camera's exposure down, so a lit lamp isn't clipped to white. Each lit
    lamp is compared with the pictures where another one is lit: with one
    lamp on in each, the camera's exposure is about the same."""
    needs_video(device)
    s = screen()
    pictures = []
    for name in LIGHT_NAMES:
        s.show(show="both", light=name, blink=0, settle=3)
        pictures.append(still(device))
    boxes = []
    for i, name in enumerate(LIGHT_NAMES):
        others = [p for j, p in enumerate(pictures) if j != i]
        box = lit_box(bytes(map(max, *others)), pictures[i], rise=40)
        assert box, f"the {name} lamp doesn't show in the camera's picture: is the screen in view?"
        boxes.append(box)
    return s, ";".join(",".join(f"{v:.1f}" for v in b) for b in boxes)


@pytest.fixture
def stack(lamps, started, params):
    """The screen, with the app's lamp boxes set to where the lamps are."""
    s, boxes = lamps
    # The screen's unlit lamps are bright in the camera's picture (a lit lamp is
    # about 1.3 times brighter), so ask for less contrast than the default 1.5.
    params.set(Light_Lamps=boxes, Light_Names=",".join(LIGHT_NAMES), Light_MinContrast=1.15)
    yield s
    s.show(light="green", blink=0, settle=0)
