# claim SCENE-PERSON: Counts a person the camera's analytics recognize, with the settings as installed (Scene_Unclassified no, 50%), and none once the picture is empty


@pytest.mark.claim("SCENE-PERSON")
def test_scene_counts_a_person(started, params, device):
    """Needs a test screen in view: it plays a clip of people walking."""
    from devlib.screen import screen
    s = screen()
    params.set(Scene_Unclassified="no", Scene_MinConfidence=50, Count_Object="person", Count_MinConfidence=50,
               Count_MinCount=1, Count_HoldSeconds=3)
    s.show(show="light", light="green", blink=0, settle=10)
    mark = device.log_mark(APP)
    s.show(show="video", video="pedestrians.webm")
    try:
        wait_log(device, APP, mark, r"\]: Scene: [1-9]\d* objects: (?:.*; )?person \d+% at x ", timeout=120)
        wait_log(device, APP, mark, r"\]: [1-9]\d* person in view \(best \d+%\): present", timeout=10)
        assert not log_matches(device, APP, mark, r"\]: Scene: .*\bobject \d+%"), "unclassified objects, and the setting is no"
    finally:
        empty = device.log_mark(APP)
        s.show(show="light", light="green", blink=0)
    wait_log(device, APP, empty, r"\]: No person for 3 s: not present", timeout=60)
