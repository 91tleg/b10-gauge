---
name: review
description: Short checklist for changing code, testing it and reviewing it before reporting completion. Use for any code change or fix.
---

# Review

## Before changing code

- Follow the data from input to screen, including the HAL.
- Check what the change assumes: units, signs, timing and error handling.
- For button or knob logic, walk through event sequences with times,
  including bounce and a slow loop.

## Tests

- For a bug fix, add a test and check that it fails without the fix.
- Test the real path, with fakes that behave like the real hardware.
- Test just before and after each limit, and both screen sizes.

## Before reporting completion

- Reread the diff as a reviewer would.
- Honor the user's verification scope, including requests not to build the
  device.
- Say what ran, what passed and what was not checked. A host test is not a
  hardware test.
