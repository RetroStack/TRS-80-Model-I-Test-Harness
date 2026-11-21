# Backlog

Engineering backlog for the firmware in `M1TestHarness/`: what works, what is unfinished, and
what the serial tool this firmware replaced could do that it cannot yet.

- Test *ideas* are in [docs/test-catalog.md](docs/test-catalog.md); designs for the larger
  subsystems are in [docs/architecture/](docs/architecture/).
- What changed and when is in [CHANGELOG.md](CHANGELOG.md).
- `- [x]` is done, `- [ ]` is open.

## Works today

- [x] Bus diagnostic at boot: data, address and control lines, reset button
- [x] Hardware detection: DRAM size, lower-case modification
- [x] DRAM and video RAM test suites (19 passes over 12 algorithms) with failing bit mapped to
      the IC; the DRAM range follows the selected memory size
- [x] ROM checksums and identification
- [x] ROM, DRAM and video RAM content viewers
- [x] Keyboard matrix tester: keys pressed while it is open, keys held, and keys that are
      already closed when it opens (held, or stuck); the keys never pressed go to the serial log
- [x] Video: 64x16 mirror of the Model I screen, 32/64 column toggle with read-back,
      character generator select, test screens including the full character set
- [x] Cassette: motor relay toggle, song player
- [x] Signal generator (drive any bus signal) and oscilloscope (watch them)
- [x] Buttons, status LED and display through the library; no separate LCD code

## Unfinished features

Started in the code and not complete. These are to be finished, not removed.

- [ ] **Cassette test suite.** Its steps close three loops through the cassette cable - the
      motor relay, the output's three levels, the input flip-flop - and judge what comes
      back (`CassetteChecks.h`); CR2 is never an output. It is offered in a build with
      `HARNESS_EXPERIMENTAL=1`. Open: run it on a known-good Model I, correct the limits
      and the input stimulus if needed, then offer it in every build.
- [ ] **Crosstalk test** (`Crosstalk.h`, run by the bus check). Rewritten: it pulls one
      line LOW at a time against pull-ups on all the others, never a write strobe, and
      reports the pairs of lines that follow each other. It runs with
      `HARNESS_EXPERIMENTAL=1` and reports what it finds as inconclusive. Open: confirm on
      a known-good Model I that it finds nothing there, then switch it on for every build
      and let a pair be a FAIL.
- [x] **TEST\* release check** after the bus check. Once the harness has let go of the
      line it is read 200 times: LOW every time is a FAIL, both levels - a line nothing
      pulls up - INCONCLUSIVE.
- [x] **SYS_RES\* and INT_ACK\* idle checks** in the control-bus test. INT_ACK\* held LOW
      while the bus is taken is reported, as inconclusive until it has been seen on a real
      fault. SYS_RES\* stuck LOW is the reset-button test's finding, which can tell it from
      a button that is held.
- [ ] **Board revision.** The revision is selected by hand. The RAM suites use it: a Japanese
      board (TEC) gets its own IC names and has all eight bits of video RAM tested. Open: the
      bus check names no buffer ICs for a stuck line, for either family. Detecting it is open:
      nothing on the expansion connector is known to tell the revisions apart. (Hardware
      detection used to "detect" it by resetting the setting to Unknown; it now leaves the
      setting alone and shows it as manual.)
- [ ] **Joystick input.** Screens handle joystick actions; `setup()` never enables it.
- [x] **Help.** Main menu > Help: six pages on the buttons, start-up, the tests, the LED,
      reports and what to do when nothing passes.

## Not ported from the serial tool

The serial-driven tool this firmware replaced lived in `include/` and was removed in 1.1.0
(last present at commit `6fbd97b`; read it with `git show 6fbd97b:include/<file>`). It could
do the following, and the screen-based application cannot yet. Each line names the library
API a port would build on. Building any of them is a separate decision.

- [ ] **Stuck-key watch** - a timed, hands-off scan that reports keys which close by
      themselves (`keyboard_th.cpp` `stuckKeyTest`). The keyboard tester shows keys that are
      closed when it opens; an intermittent closure is only seen if someone is watching.
- [ ] **Memory tools** - read and write single bytes, fill a range, copy a range, dump a range
      to serial, run one test algorithm on an arbitrary range (`ram_th.cpp`;
      `Model1::readMemory`, `writeMemory`, `fillMemory`, `copyMemory`, `printMemoryContents`).
      All of them need a way to enter an address, which the application does not have. Two
      are there for the ranges the application knows: one algorithm on the configured range
      (DRAM > DRAM Single, Video > VRAM Single), and RIGHT in a viewer sends its region to
      the serial port.
- [ ] **Port tools** - read a port, write a port, scan all ports, show the RS-232 card's
      registers (`ports_th.cpp`; `Model1::readIO`, `writeIO`). The RS-232 register tables are
      preserved in [docs/reference/expansion-interface.md](docs/reference/expansion-interface.md#rs-232-registers).
      `readIO` has no settle delay (docs/constraints.md, section 16); verify it first.
- [x] **ROM tools** - each ROM's range beside its checksum in ROM Detection, and ROM > ROM
      Dump, which sends the four ROM areas to the serial port as text. Still open: a dump
      to SD (`ROM::dumpROMToSD`), which waits for SD card support.
- [ ] **System summary** - a view of the bus pin directions (`model1_th.cpp`). The other half,
      ROM identity and video mode in the detection summary, is in HW Detection.
- [ ] **Serial console** - commands typed over the serial port (`menu_th.cpp`,
      `utils_th.cpp`). The application reads nothing from serial today.
- [ ] **Upload data from the serial port** into the Model I's memory.

Not to be ported: the embedded game image (`ram_th.h`, about 9.5 KB, no recorded licence) and
its upload routine, which never worked.

## Larger designs

Designed in `docs/`, with little or no code yet.

- [ ] Test framework: a registry of tests, one result type, single-test and run-all
      ([docs/architecture/test-framework.md](docs/architecture/test-framework.md))
- [ ] Bus ownership as a scoped, verified, counted resource
      ([docs/architecture/bus-acquisition.md](docs/architecture/bus-acquisition.md))
- [ ] Harness roles, settings kept in EEPROM, multi-unit coordination
      ([docs/architecture/roles-and-modes.md](docs/architecture/roles-and-modes.md))
- [ ] Expansion Interface tests: RAM banks, floppy controller, clock, printer, RS-232
      ([docs/architecture/ei-test-design.md](docs/architecture/ei-test-design.md))
- [ ] SD card: dumps, result files, logging without a PC
- [ ] Program injection from SD ([docs/spikes/program-injection.md](docs/spikes/program-injection.md))
- [ ] Whether the TEST\* takeover flaw can be worked around in software
      ([docs/spikes/reliable-bus-takeover.md](docs/spikes/reliable-bus-takeover.md))

## To check on real hardware

- [ ] The earlier tool showed the bottom of the first column blank after going from the main
      menu to the ROM menu. Not seen since the move to the library's menu screens; re-test
      on the current firmware before closing.
- [ ] BUSAK\* is not wired to the shield (docs/constraints.md, section 8). Observing it needs
      a clip lead; see the bus-takeover spike.

## For the library

These belong to the TRS-80 Model I Arduino library, not to this repository. Listed so they
are not lost.

- [ ] `Model1.activateWaitSignal()` and `Model1.activateInterruptRequestSignal()` were noted
      as not working. No symptom was recorded: reproduce first.
- [ ] `Model1.getState()` returns a `malloc`ed string the caller must `free()`; easy to leak.
- [ ] `fillMemory` with a pattern was noted as buggy. No symptom was recorded: reproduce first.
- [ ] `video.print()` / `println()` in 32-column mode.
- [ ] `readIO()` has no settle delay.
