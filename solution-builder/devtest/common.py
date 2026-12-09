import json
import re
import time
from datetime import datetime

import pytest

from devlib.device import wait_until
from devlib.lessons import difference, frames, log_matches, needs_picture, needs_video, wait_log

APP = "{{APP}}"
# Log lines (regexes) that say a part is ready, e.g. its model is loaded.
READY = {{READY}}
# Whether any part reports readings, not only on/off states.
READINGS = {{READINGS}}
# What the app reports, as [source/name, "readings" or "states"].
SIGNALS = {{SIGNALS}}
CRASH = r"segfault|SIGSEGV|SIGABRT|core dump|terminate called|Could not start"


def on(mqtt, topic, since=0):
    """Payloads (text, retained) received on a topic since message number `since`."""
    return [(p.decode(), r) for t, p, r in mqtt.received()[since:] if t == topic]


def count_logged(device, mark, pattern, prefixes):
    """How many lines matched `pattern` after the mark, counting the identical
    repeats the camera's syslog folds into "Last message '...' repeated N
    times" (only those whose text starts with one of `prefixes`)."""
    n = len(log_matches(device, APP, mark, pattern))
    for m in log_matches(device, APP, mark, r"Last message '(.*)' repeated (\d+) times"):
        if m.group(1).startswith(tuple(prefixes)):
            n += int(m.group(2))
    return n

