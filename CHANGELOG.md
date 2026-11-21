# Changelog

Newest entry first. Versions follow `major.minor.revision`: revision for additions and
non-breaking changes, minor for breaking changes, major for rewrites.

## 1.1.0 - 21 November 2026 - Codebase sweep: safety, correctness, cleanup and supportability

Outcome of a full audit of the firmware, its documentation and its build. The work lands in
phases and this entry grows with each one.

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
