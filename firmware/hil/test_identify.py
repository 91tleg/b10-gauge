"""The gauge against the simulated ECU. The fixture's ECU lines must be wired
to the device under test's."""

import time

import pytest

IDENTIFY_TIMEOUT_S = 10.0
ID_ADDRESS = "FFFE"


@pytest.mark.req("ECU-003")
def test_the_gauge_identifies_the_ecu_and_reads_a_page(fixture):
    fixture.run("IDLE", "3672")
    deadline = time.monotonic() + IDENTIFY_TIMEOUT_S
    status = fixture.status()
    # The gauge reads address FFFE while it asks for the ROM ID. Once it has
    # the ID it reads one of the profile's parameters instead.
    while time.monotonic() < deadline:
        status = fixture.status()
        if status["ecu"] == "addr" and status["addr"] != ID_ADDRESS:
            return
        time.sleep(0.2)
    raise AssertionError(f"the gauge never read a parameter: {status!r}")
