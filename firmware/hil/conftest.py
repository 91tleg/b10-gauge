"""Pytest fixtures for the bench HIL rig.

HIL_DUT_PORT is the device under test's console serial port and HIL_FIXTURE_PORT the
fixture's. A test whose variable is unset is skipped.
"""

import os
import time

import pytest
import serial

DUT_BAUD = 115200


def pytest_configure(config):
    config.addinivalue_line(
        "markers", "req(id): the requirement in docs/REQUIREMENTS.md the test checks"
    )


class DutConsole:
    """Line-buffered view of the device under test's console UART."""

    def __init__(self, port):
        self._ser = serial.Serial(port, DUT_BAUD, timeout=0.2)
        self._buf = ""

    def close(self):
        self._ser.close()

    def send_byte(self, b):
        self._ser.write(b)

    def drain(self):
        """Discards whatever has accumulated so far, so a later wait_for
        cannot match stale text left over from an earlier step."""
        self._buf = ""
        self._ser.read(65536)

    def wait_for(self, substr, timeout):
        """Blocks until substr appears in the console stream. Raises
        TimeoutError with whatever was actually seen, so a failed
        assertion shows real evidence instead of just "timed out"."""
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            chunk = self._ser.read(4096).decode(errors="replace")
            if chunk:
                self._buf += chunk
                if substr in self._buf:
                    return self._buf
        raise TimeoutError(
            f"{substr!r} not seen within {timeout}s; console showed: {self._buf!r}"
        )

    def wait_for_any(self, substrs, timeout):
        """Like wait_for, but succeeds on the first of several possible
        substrings and reports which one matched."""
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            chunk = self._ser.read(4096).decode(errors="replace")
            if chunk:
                self._buf += chunk
                for s in substrs:
                    if s in self._buf:
                        return s
        raise TimeoutError(
            f"none of {substrs!r} seen within {timeout}s; "
            f"console showed: {self._buf!r}"
        )

    def wait_for_any_output(self, timeout):
        """Blocks until any byte arrives."""
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            chunk = self._ser.read(4096)
            if chunk:
                return chunk.decode(errors="replace")
        raise TimeoutError(f"no console output within {timeout}s")


@pytest.fixture
def dut():
    port = os.environ.get("HIL_DUT_PORT")
    if not port:
        pytest.skip("HIL_DUT_PORT not set: no DUT attached")
    console = DutConsole(port)
    yield console
    console.close()


FIXTURE_NAME = "b10-hil-fixture"
FIXTURE_PROTOCOL = "2"


class Fixture:
    """Talks to the firmware in firmware/hil/fixture over its USB serial
    port, after checking that it is that firmware and speaks this protocol."""

    def __init__(self, port):
        self._ser = serial.Serial(port, 115200, timeout=2.0)
        time.sleep(0.5)
        self._ser.reset_input_buffer()
        fields = self._command("VERSION").split()
        if fields[1:3] != [FIXTURE_NAME, FIXTURE_PROTOCOL]:
            self._ser.close()
            raise RuntimeError(
                f"expected {FIXTURE_NAME} protocol {FIXTURE_PROTOCOL}, "
                f"the fixture said {fields[1:3]!r}"
            )
        self.build = fields[3] if len(fields) > 3 else "unknown"

    def close(self):
        self._ser.close()

    def _command(self, line):
        self._ser.write((line + "\n").encode())
        reply = self._ser.readline().decode(errors="replace").strip()
        if not reply.startswith("OK"):
            raise RuntimeError(f"fixture rejected {line!r}: {reply!r}")
        return reply

    def tap(self):
        """A brief press well under any real debounce/hold threshold."""
        self._command("TAP")

    def hold(self, ms):
        """Presses, waits exactly ms, then releases. Blocks until done."""
        self._ser.timeout = ms / 1000 + 2.0
        try:
            self._command(f"HOLD {ms}")
        finally:
            self._ser.timeout = 2.0
        # The fixture only replies after releasing, but pad for USB latency
        # so the DUT has definitely already seen the release edge too.
        time.sleep(0.05)

    def run(self, scenario, rom="3672"):
        """Starts playing the ECU. rom is the hex ROM ID key."""
        self._command(f"RUN {scenario} {rom}")

    def stop(self):
        self._command("STOP")

    def status(self):
        """The STATUS reply as a dict of its key=value fields."""
        fields = self._command("STATUS").split()[1:]
        return dict(f.split("=", 1) for f in fields)


@pytest.fixture
def fixture():
    port = os.environ.get("HIL_FIXTURE_PORT")
    if not port:
        pytest.skip("HIL_FIXTURE_PORT not set: no fixture attached")
    link = Fixture(port)
    yield link
    link.stop()
    link.close()
