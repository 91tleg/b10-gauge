# Bench HIL rig

The device under test built with `prj_hil.conf`, which adds a
console hang command for the watchdog test. Never put that file in `prj.conf`.

The fixture is a second NUCLEO running `fixture/`. Build with:

    west build -b nucleo_f411re firmware/hil/fixture -d firmware/build-fixture \
      --pristine -- -DEXTRA_ZEPHYR_MODULES=$HOME/zephyr-modules/hal_stm32

Run `pytest firmware/hil` with `HIL_DUT_PORT` set to the device under test's
console port and `HIL_FIXTURE_PORT` to the fixture's. A test whose variable is
unset is skipped.

The fixture plays the ECU on its USART1. Cross the lines: the fixture's TX
(PA9) goes to the device under test's ECU RX (P1.01 on the DK, PA10 on the
Nucleo), and its RX (PA10) to the device's ECU TX (P1.02 or PA9), with a
resistor in each wire.
