"""Watchdog recovery. Needs the DUT flashed with the HIL image
(firmware/hil/prj_hil.conf), which adds the console hang command."""

import pytest

# Longer than WDT_TIMEOUT_MS in firmware/app/main.c plus the reboot.
RECOVERY_TIMEOUT_S = 10.0


@pytest.mark.req("SYS-001")
def test_recovers_from_a_hung_loop(dut):
    # Nothing prints while idle, so output after the hang means a reboot.
    dut.drain()
    dut.send_byte(b"H")  # see hil_test.c: HANG_CMD
    dut.wait_for_any_output(timeout=RECOVERY_TIMEOUT_S)
