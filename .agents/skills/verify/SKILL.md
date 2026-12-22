---
name: verify
description: Host tests, firmware builds for all boards, MISRA scan and screen previews. Use when a firmware change needs checking.
---

# Verification

Run what the change calls for, from the repository root. Do not run these
after every small edit.

## Host tests

```sh
cmake -S firmware/test -B firmware/build-test
cmake --build firmware/build-test
ctest --test-dir firmware/build-test --output-on-failure
```

## Firmware builds

Both use the Nordic toolchain environment, from the SDK workspace.

```sh
REPO=$(git rev-parse --show-toplevel)
cd /opt/nordic/ncs/v3.2.4

# nRF52840 DK
nrfutil sdk-manager toolchain launch --ncs-version v3.2.4 -- \
  west build -b nrf52840dk/nrf52840 "$REPO/firmware/app" \
  -d "$REPO/firmware/build" --pristine

# NUCLEO-F411RE: needs ST's drivers, see README.md
nrfutil sdk-manager toolchain launch --ncs-version v3.2.4 -- \
  west build -b nucleo_f411re "$REPO/firmware/app" \
  -d "$REPO/firmware/build-stm32" --pristine -- \
  -DEXTRA_ZEPHYR_MODULES="$HOME/zephyr-modules/hal_stm32"

# STM32F411 board
nrfutil sdk-manager toolchain launch --ncs-version v3.2.4 -- \
  west build -b f411@0.3.0 "$REPO/firmware/app" \
  -d "$REPO/firmware/build-f411" --pristine -- \
  -DBOARD_ROOT="$REPO/firmware" \
  -DEXTRA_ZEPHYR_MODULES="$HOME/zephyr-modules/hal_stm32"
```

Add `-DDISPLAY_DRIVER=st77916` after `--` for the 360 pixel panel.

## Format, MISRA and previews

For significant firmware changes:

- Run clang-format over the changed C sources and headers.
- Run both cppcheck commands of the `misra` job in
  `.github/workflows/ci.yml`, with the cppcheck release pinned there.
- Render the screens with `python3 tools/preview_ui.py`, and again with
  `--size 360`. Inspect the ones that changed.
- Check RAM and stack implications when adding buffers or local arrays. Host
  tests alone do not establish device memory headroom.
