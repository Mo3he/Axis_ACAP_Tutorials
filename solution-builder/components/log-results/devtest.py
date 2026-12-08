# claim LOG-READINGS: Readings are logged at most every Log_ReadingsEvery seconds; 0 turns them off


@pytest.mark.claim("LOG-READINGS")
def test_log_readings(started, params, device):
    if not READINGS:
        pytest.skip("no part of this app reports readings, only states")
    params.set(Log_ReadingsEvery=2)
    try:
        mark = device.log_mark(APP)
        wait_log(device, APP, mark, r"\]: Reading: ", timeout=20)
        params.set(Log_ReadingsEvery=0)
        time.sleep(2)
        mark = device.log_mark(APP)
        time.sleep(8)
        assert not log_matches(device, APP, mark, r"\]: Reading: "), "readings logged with Log_ReadingsEvery 0"
    finally:
        params.set(Log_ReadingsEvery=10)
