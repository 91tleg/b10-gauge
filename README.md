# SSMTron

A round-display gauge for Subaru ECUs that use the SSM1 protocol. It reads the ECU over a serial link, identifies it by ROM ID and shows live values, switch states and trouble codes. The profiles target 1990-94 Legacy ECUs.

## Controls

| Button | Tap | Hold |
| --- | --- | --- |
| NEXT | Next page; the Info page comes last | 1.5 s: save the page and theme |
| ACTION | Light or dark theme | 2 s on a trouble-code page: clear codes |

## Build and flash

Run from a Nordic Connect SDK v3.2.4 workspace. For the 360 pixel panel, add `-DDISPLAY_DRIVER=st77916` after `--`.

### nRF52840 DK

```sh
west build -b nrf52840dk/nrf52840 /path/to/ssmtron/firmware/app \
  -d /path/to/ssmtron/firmware/build --pristine
west flash -d /path/to/ssmtron/firmware/build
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
west build -b nucleo_f411re /path/to/ssmtron/firmware/app \
  -d /path/to/ssmtron/firmware/build-stm32 --pristine -- \
  -DEXTRA_ZEPHYR_MODULES=$HOME/zephyr-modules/hal_stm32
west flash -d /path/to/ssmtron/firmware/build-stm32 --runner openocd
```

## Test

```sh
cmake -S firmware/test -B firmware/build-test
cmake --build firmware/build-test
ctest --test-dir firmware/build-test --output-on-failure
```

To test without a car, see [firmware/dev](firmware/dev/README.md) (a computer plays the ECU) and [firmware/hil](firmware/hil/SETUP.md) (bench rig).
