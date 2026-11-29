## What this changes

<!-- What a user of the firmware, or the next person to read the code, will notice. -->

## Tried on

<!-- Board revision, with or without an Expansion Interface, which display - or "not tried on hardware". -->

## Checklist

- [ ] `pio run -e mega2560_ci` and the Arduino IDE build both pass
- [ ] `pio test -e native` passes; new logic that can run on the host has a test
- [ ] `sh scripts/check.sh` passes
- [ ] A new `.cpp` under `M1TestHarness/screens/` is in `arduino_ide_includes.h`
- [ ] Strings are in flash (`F()`, `PROGMEM`); sources are ASCII
- [ ] Nothing in [docs/constraints.md](../docs/constraints.md) is broken: no `Model1.begin(2)`
      outside `setup()`, the LED only through `StatusLed.h`, no write to `0x37E0`-`0x37FF`,
      CR1 and CR2 never both outputs, edge pin 39 only read, no data driven at
      `0x3800`-`0x3BFF`, code that drives pins asks `busMustNotBeTaken()`
- [ ] Static RAM added is stated in the commit message
- [ ] `CHANGELOG.md` has an entry for what a user can notice
