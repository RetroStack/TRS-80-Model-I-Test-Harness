## What this changes

<!-- What a user of the firmware, or the next person to read the code, will notice. -->

## Tried on

<!-- Board revision, with or without an Expansion Interface, which display - or "not tried on hardware". -->

## Checklist

- [ ] `pio run -e mega2560_ci` and the Arduino IDE build both pass
- [ ] `pio test -e native` passes; new logic that can run on the host has a test
- [ ] `sh scripts/check.sh` passes, and no rule was skipped that this change touches
- [ ] The short set of the simulated bench passes on the image just built
      (`FIRMWARE_HEX=.pio/build/mega2560_ci/firmware.hex sh sim/run.sh short`); a change to
      the bus, the log or a screen's flow runs the long set too, and adds or changes a scenario
- [ ] No generated file is edited by hand; a generator that was run is named in the commit
      (CONTRIBUTING, "Generated files")
- [ ] A new `.cpp` under `M1TestHarness/screens/` is in `arduino_ide_includes.h`
- [ ] Strings are in flash (`TX()` for what the harness prints, `F()` for what the library
      reads, `PROGMEM`); sources are ASCII
- [ ] A `TX()` text added, reworded or removed: `scripts/texts/gen_texts.py` was run (rule 23)
- [ ] A file in `SOURCES` of `scripts/diagnosis/gen_dictionary.py` changed, a comment
      included: the fault tables were computed again (rule 11)
- [ ] Nothing in [docs/constraints.md](https://github.com/RetroStack/TRS-80-Model-I-Test-Harness/blob/main/docs/constraints.md)
      is broken: no `Model1.begin(2)` outside `setup()`, the LED only through `StatusLed.h`
      (the keyboard tester's key colours its one exception), no write to `0x37E0`-`0x37FF`
      outside `EiWriteList.h`, CR1 and CR2 never both outputs, edge pin 39 only read, no
      data driven at `0x3800`-`0x3BFF`, code that drives pins asks `busMustNotBeTaken()`
- [ ] Static RAM added is stated in the commit message
- [ ] `CHANGELOG.md` has an entry for what a user can notice
