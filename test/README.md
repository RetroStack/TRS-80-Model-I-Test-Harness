# Host tests

Unit tests that run on the development machine, not on the Arduino:

```sh
pio test -e native
```

They cover logic that needs neither the hardware nor the Arduino core: arithmetic, table
lookups, range checks, and the memory-test algorithms run against a model of the Model I's
memory. Each test folder (`test_<topic>/`) builds into its own program.

## What these tests cannot see

- **Anything electrical.** Pin sequencing, bus contention, timing against the DRAM refresh
  interrupt and what a display panel shows are verified on real hardware.
- **16-bit `int`.** On the AVR `int` is 16 bits; on the host it is 32. Arithmetic that
  overflows on the target can pass here. Code under test therefore uses explicitly sized
  types (`uint16_t`, `uint32_t`, ...) wherever a value can exceed 32767, and
  `test_host_env` records the difference so nobody relies on it by accident.
- **The library.** Screens derive from library classes and talk to library singletons. Tests
  only include headers written to be free of both.

## Writing a test

A bug fix starts with a test that fails for the reason the bug exists, then the fix. Code
that is to be tested lives in a header that includes neither `Arduino.h` nor a library
header, so the same file compiles for the AVR and for the host.
