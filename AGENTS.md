# B10 Gauge

Firmware in C on Zephyr RTOS for a round-display gauge that reads a 1990-94 Subaru Legacy ECU over the SSM1 serial protocol, for the nRF52840 DK, the NUCLEO-F411RE and the STM32F411 board, plus host tests and Python tools.

- Layout: firmware/app is the application, firmware/lib the portable libraries (ECU interface and protocol, UI, display drivers, knob encoder), firmware/hal the drivers for each chip, firmware/boards the Zephyr board definition and the pins and settings for each board, firmware/test the host tests that run without Zephyr.
- Code: follow applicable MISRA C guidance. Wrap integer macro values in spaced parentheses such as ( 500u ). Include headers by their full path. Comment only to explain a decision, invariant or non-obvious behavior. Use plain punctuation with no em dashes, and American English.
- Attribution: do not add yourself as a co-author.
- Style: run clang-format on changed C before committing; CI enforces it.
- Skills: review, verify, commit and grilling are in .agents/skills.
