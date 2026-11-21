# Changelog

Newest entry first. Versions follow `major.minor.revision`: revision for additions and
non-breaking changes, minor for breaking changes, major for rewrites.

## 1.1.0 - 21 November 2026 - Codebase sweep: safety, correctness, cleanup and supportability

Outcome of a full audit of the firmware, its documentation and its build. The work lands in
phases and this entry grows with each one.

### Safety

Electrical and memory safety of the harness and of the Model I it is plugged into.

- **Signal Generator.** The pins now follow what the screen shows: leaving Advanced releases
  the whole bus (it could stay driven against the running Z80), "Floating" really floats,
  pattern changes take effect at once, and toggling one line no longer pulses all the others
  low. MUX is labelled as the active-high line it is.
- **Signal Generator guards.** While WR* is held low the address counter steps over
  `0x37E0-0x37FF` (the floppy controller's command register lives there). Asserting WR* or
  OUT*, or driving the data bus against an asserted RD* or IN*, takes two presses: the row
  reads "Again?" after the first. Nothing is blocked.
- **Boot screens** no longer run library code on a screen that has just been deleted (three
  times per unattended boot).
- **Screens are allocated safely.** A failed allocation used to run the screen's constructor
  at address 0, over the registers that drive the bus. Now the screen simply does not open.
- **Bus ownership is guarded.** Every bus takeover checks first that TEST* is free. When it
  is not, the feature says "Bus not available - skipped" instead of reading zeros and
  blaming chips.
- **RAM tests refuse a range that must not be written:** an empty one (which used to write
  all 64 KB), one past the top of memory, and one touching `0x37E0-0x37FF`.
- **Bus diagnostic.** After a failed TEST* check a key press leads to the main menu, not
  into hardware detection on the failed bus. The bus is handed back before the reset-button
  step and the results, so RESET restarts a running Model I. Lines suspected stuck low are
  probed with microsecond pulses instead of being driven high for 210 ms.
- **INT* and WAIT* idle as inputs** instead of being driven high against the Expansion
  Interface's interrupt line.
- **Video mirror** reads screen memory without allocating 1 KB on every refresh.
- **Doom theme** had 680 notes and 588 durations; the missing durations are restored and a
  compile-time check now covers every song.
- **Cassette test suite** (still disabled) can no longer short CR1 against CR2.

### Fixed

Results that were wrong, or said more than was measured.

- **Video RAM test** no longer fails on every stock Model I. Without the lower-case
  modification bit 6 has no memory chip; it is now left out of the comparison, labelled "LC"
  and shown as "n/a (not tested)". With the modification set (Video > Lower-case Mod) it is
  tested like the other bits.
- **DRAM test at 32 and 48 KB** reports errors per 16 KB bank, each with its own IC names:
  the main board for `4000-7FFF`, the Expansion Interface's Z16-Z9 for `8000-BFFF` and Z8-Z1
  for `C000-FFFF`. It used to name main-board chips for every fault.
- **Hardware detection** reports what it measured:
  - "DRAM Detected: none" when nothing answers, where it used to say 16KB. The configured
    size then reads "16KB (assumed)".
  - Memory that repeats (a 4 KB machine answering at every 4 KB step) is counted once.
  - The lower-case probe tells a stock board, a modified board and "inconclusive" apart. An
    absent or faulty video RAM used to be reported as "modification fitted".
  - The board revision you selected is no longer reset to Unknown.
  - The LED ends yellow, not green, when something could not be determined.
- **Monochrome displays** (SSD1306, SH1106) showed every ERROR and FAIL line, every non-zero
  error count and the oscilloscope's system signals in black on black, because their driver
  turns red and magenta into black. Text and traces now fall back to white where the display
  cannot show their colour.
- **Serial log wiring** no longer depends on the order in which the compiler happens to
  construct three global objects; with the wrong order the library's own log lines were
  silently lost.
- **Bus diagnostic.**
  - Every "stuck" verdict needs 200 agreeing samples. RD*, WR*, IN*, OUT*, INT*, WAIT* and
    TEST* used to be judged on a single read of a floating input.
  - INT* reading LOW is INCONCLUSIVE, not a failure: with an Expansion Interface attached it
    is the normal state while the harness holds the bus.
  - The banner reads "OVERALL: INCONCLUSIVE" or "OVERALL: FAIL"; it used to print "PASS
    (1 INCONCLUSIVE)" and "ISSUES FOUND". PASS names what was checked, and the summary lists
    what was not (crosstalk, TEST* release).
  - At boot a FAIL stays on screen until a button is pressed.
  - The two TEST* abort messages name causes the check can detect and say what to do next.
    The activation check is described as what it is, a read-back of the harness's own pin.
  - The reset step asks to "press and release" RESET. It asked to press and hold, and then
    failed the test when the button was still held.

### New

- Main menu entry **Bus Diagnostic** runs the boot check again on request.
- **Build options in one file.** `M1TestHarness/config.h` holds the display, the joystick,
  the logo time, the debug log and the experimental features. Each has a default and can
  also be set from the command line (`-DHARNESS_DISPLAY=...`), so choosing a display no
  longer means editing commented-out code in the sketch. Selecting the ILI9325, for which
  no usable driver exists, stops the build with a message that says so.
- **The status LED means the same on every screen:** blue while a test works or the bus is
  held, yellow when you are asked to do something or a result is inconclusive, green for
  pass, red for fail, off otherwise. Tests no longer cycle through cyan and magenta, ROM
  detection keeps its result colour until you leave the screen (it used to block for two
  seconds and then switch it off), and no colour is left lit in the menus.
- **Operator notices.** "Power-cycle Model I after tests" on the welcome screen, on the RAM
  test banners and summary, and in the Signal Generator, which also says that DRAM is not
  refreshed while its test signal is on. Selecting board revision A shows a caution first:
  that board keeps driving RAS*, CAS* and MUX while the harness holds the bus.

### Build and repository

- Added this changelog. The firmware version is now 1.1.0; it had read 1.0.0 since the first
  screen-based build, below the 1.0.10 of the serial tool it replaced.
- `.gitignore` now describes this project (build output, editor files) instead of a KiCad
  board; removed the stock PlatformIO placeholder READMEs and the unused funding placeholders.
- Every build input is pinned: the TRS-80 Model I library to one commit in both build paths,
  the AVR platform, toolchain and core, PlatformIO, arduino-cli and the third-party libraries
  to exact versions, and the CI actions to commit SHAs. CI runs with a read-only token.
- Uploads are verified again (`avrdude -V` removed).
- New host test environment: `pio test -e native` runs unit tests on the development machine.
- Host tests cover the RAM test algorithms and the detection probes. They run against a
  model of the Model I's memory (7-bit video RAM, ROM, RAM size, repeating and absent memory,
  injected chip faults), and `scripts/emu_facts.py` checks that model's rules against the
  emulator.
- The IC name tables of the RAM tests are stored in flash; they occupied static RAM.
- Shared headers replace values that were typed in wherever they were needed: the memory map
  (`memory_map.h`), the three-state test outcome (`test_types.h`), the LED vocabulary
  (`StatusLed.h`), the text colours by role (`ConsoleStyle.h`) and `countOf()` for the 20
  hand-counted menu and button lists. Menu items have names instead of numbers, constants
  are no longer macros that leak into every later screen of the Arduino IDE build, and
  texts that name a duration are checked against it at compile time.
- CI also builds with every option of `config.h` switched on.
- Warnings in the project's own sources are errors. The remaining exceptions are listed in
  `platformio.ini` with the unfinished code each belongs to.
- `scripts/size_check.sh` fails the build when flash or static RAM pass their budget; the
  toolchain only warns when the 8 KB of SRAM is full.
- `scripts/check.sh` checks the rules no compiler does: ASCII-only sources, LF line endings,
  every screen source registered for the Arduino IDE build, no machine-specific paths, one
  library pin for both build paths, and a local library checkout on that pin.
- Line endings are LF everywhere (`.gitattributes`); three files still had CRLF.

### Removed

- The `include/` directory: 24 files and 6,016 lines of the serial-driven tool this firmware
  replaced. Neither build compiled it and it could no longer compile. No feature of the
  firmware is affected. Its RS-232 register decode is preserved in
  `docs/reference/expansion-interface.md`, the capabilities only it had are listed in
  `TODO.md`, and the source remains in history (`git show 6fbd97b:include/<file>`).
- `TODO.md` is now the application's backlog; the old file tracked the removed tool.
- Unused code in the application, with no change in behaviour: 21 include lines, the 90
  note-frequency macros copied from the library (the library's are used), a second copy of
  the 24 song declarations, a result struct that was never instantiated, an enum with one
  value, overrides that only repeated their base class, constructor calls that restated the
  library's defaults, unreachable branches, and parameters nothing read. Each source file
  now includes the library headers it uses and no others.

### Documentation

- `docs/constraints.md`, which is binding, had statements that were false:
  - DRAM is *not* refreshed in every bus hold. The boot diagnostic, the signal generator and
    the song player hold the bus with refresh off; section 5 now lists them.
  - `readIO`/`writeIO` *are* used, on port `0xFF`, through the library's `Cassette` class.
  - Mega pin 53 is the SPI `SS` pin and must not be used as an input.
  - Mega pin 17 is not free: it is wired to an edge-connector pin that is +5 V or ground
    depending on the board revision.
  - The refresh period set in `setup()` is slower than the library's own target, not
    "conservative".
- New constraints from the Model I hardware reference: Rev A main boards keep driving
  `RAS*`, `CAS*` and `MUX` while the harness holds the bus; a read where nothing responds
  echoes the last byte written; edge pin 39 differs by board revision; `INT*`, `WAIT*` and
  `TEST*` are shared, pulled-up lines; the floppy controller's write strobe is not
  edge-qualified and repeats at `0x37FC`.
- Design documents cite code by function name instead of line number, so later edits cannot
  silently break the citations.
