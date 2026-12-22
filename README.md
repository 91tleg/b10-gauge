A round-display gauge for Subaru ECUs that use the SSM1 protocol. It reads the ECU over a serial link, identifies it by ROM ID and shows live values, switch states and trouble codes. The profiles target 1990-94 Legacy ECUs.

## Controls

One rotary encoder with a push switch.

| Knob | Result |
| --- | --- |
| Turn right or left | Next or previous page; the Info page comes after the last |
| Short push | Light or dark theme |
| Hold 2 s on a trouble-code page | Clear the codes |
| Hold 2 s on the Info page | Save the theme |
| Hold 2 s on any other page | Save the page and theme |

| Knob pin | nRF52840 DK | NUCLEO-F411RE | STM32F411 board |
| --- | --- | --- | --- |
| A | D3 (P1.04) | D5 (PB4) | PB4 |
| B | D4 (P1.05) | D4 (PB5) | PB5 |
| Switch | D5 (P1.06) | D6 (PB10) | PB10 |
| Common (all) | GND | GND | GND |

The counts per click and the direction are set in the board's `board.h`.

## Build and flash

Run from a Nordic Connect SDK v3.2.4 workspace. For the 360 pixel panel, add `-DDISPLAY_DRIVER=st77916` after `--`.

### nRF52840 DK

```sh
west build -b nrf52840dk/nrf52840 /path/to/repo/firmware/app \
  -d /path/to/repo/firmware/build --pristine
west flash -d /path/to/repo/firmware/build
```

### NUCLEO-F411RE

Fetch ST's drivers once. The Nordic SDK does not include them.

```sh
mkdir -p ~/zephyr-modules/hal_stm32 && cd ~/zephyr-modules/hal_stm32
git init
git fetch --depth 1 https://github.com/zephyrproject-rtos/hal_stm32 3a4b521441607646ec43bece2c53f333ce7f9b69
git checkout FETCH_HEAD
```

Then, from the workspace (flashing needs OpenOCD):

```sh
west build -b nucleo_f411re /path/to/repo/firmware/app \
  -d /path/to/repo/firmware/build-stm32 --pristine -- \
  -DEXTRA_ZEPHYR_MODULES=$HOME/zephyr-modules/hal_stm32
west flash -d /path/to/repo/firmware/build-stm32 --runner openocd
```

### STM32F411 board

The board in [hardware/gauge_round_stm32](hardware/gauge_round_stm32), with the 360 pixel panel by default. It needs ST's drivers as above, and `BOARD_ROOT` to find its board definition. Flash over SWD (J3) with an ST-LINK; the console is on the TXD and RXD pads.

```sh
west build -b f411@0.3.0 /path/to/repo/firmware/app \
  -d /path/to/repo/firmware/build-f411 --pristine -- \
  -DBOARD_ROOT=/path/to/repo/firmware \
  -DEXTRA_ZEPHYR_MODULES=$HOME/zephyr-modules/hal_stm32
west flash -d /path/to/repo/firmware/build-f411 --runner openocd
```

## Test

```sh
cmake -S firmware/test -B firmware/build-test
cmake --build firmware/build-test
ctest --test-dir firmware/build-test --output-on-failure
```

To test without a car, see [firmware/dev](firmware/dev/README.md) (a computer plays the ECU) and [firmware/hil](firmware/hil) (bench rig).
