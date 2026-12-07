"""Fixtures for the solution builder recipe {{APP}}: the app's parameters
saved (journalled) and put back at the end, and the app restarted once so its
start-up lines can be read."""
import pytest

from devlib.fixtures import *  # noqa: F401,F403
from devlib.lessons import AppParams, restart_app

pytest_plugins = ["devlib.report"]

APP = "{{APP}}"


@pytest.fixture(scope="session")
def app_name():
    return APP


@pytest.fixture(scope="session")
def params(device):
    p = AppParams(device, APP)
    yield p
    p.restore()


@pytest.fixture(scope="session")
def started(device):
    """The log mark from just before a restart: the start-up lines follow it."""
    mark = device.log_mark(APP)
    restart_app(device, APP)
    return mark
