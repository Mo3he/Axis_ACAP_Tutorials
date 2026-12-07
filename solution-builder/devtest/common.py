import json
import re
import time

import pytest

from devlib.device import wait_until
from devlib.lessons import difference, frames, log_matches, needs_picture, needs_video, wait_log

APP = "{{APP}}"
CRASH = r"segfault|SIGSEGV|SIGABRT|core dump|terminate called|Could not start"


def on(mqtt, topic, since=0):
    """Payloads (text, retained) received on a topic since message number `since`."""
    return [(p.decode(), r) for t, p, r in mqtt.received()[since:] if t == topic]
