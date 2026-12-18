# Instructions for AI assistants - TRS-80 Model I Test Harness

Firmware for an Arduino Mega 2560 with the RetroStack M1Shield. It takes over the bus of a
TRS-80 Model I through the expansion connector and tests the machine. It is wired pin to
pin to forty-year-old hardware: a wrong line of code can damage it.

## Read these first

1. **[docs/constraints.md](../docs/constraints.md) is binding.** What the hardware and the
   toolchain do not forgive. When this file and that one disagree, that one is right.
2. **[docs/conventions.md](../docs/conventions.md)**: how screens are written, the words on
   the display, the format of the serial log.
3. **[CONTRIBUTING.md](../CONTRIBUTING.md)**: the two build paths and what a change needs.

Do not restate hardware rules from memory. Look them up there and cite the section.

## Where things are

```
M1TestHarness/              the application; open M1TestHarness.ino in the Arduino IDE
  M1TestHarness.ino         setup(), loop(), the DRAM refresh interrupt
  config.h                  build options (HARNESS_DISPLAY, HARNESS_BOOT_LOGO_MS)
  globals.h, globals.cpp    the library objects, the settings, the last results
  Log.h, Log.cpp            the harness's log calls: logInfo() and the others, LOG_DEBUG
  SystemReport.h, .cpp      the report About writes to the log
  FreeRam.h, FreeRam.cpp    the free RAM: now, and the least since the start
  arduino_ide_includes.h    every .cpp under screens/, for the Arduino IDE build
  PackedTexts.h, .cpp       the packed TX() texts, generated: never edit them
  *.h                       shared headers; many have no Arduino dependency (see below)
  screens/                  one class per screen, one folder per main-menu entry
    common/                 what several entries share: memory viewer, RAM test suite
  dictionaries/             the fault tables, generated: never edit them
src/main.cpp                PlatformIO entry: includes the .ino
test/test_*/                host tests (pio test -e native); test/support/ is their model
test/support/boardsim/      models of the boards; boards/ is generated from the netlists
sim/                        the simulated bench: the image in an AVR simulator on the models
scripts/                    check.sh (project rules), version.sh, size_check.sh
  check_*.py                the rules check.sh runs in Python: log lines, menus, texts, ...
  boardsim/, diagnosis/     the generators of the board models and of the fault tables
  texts/                    gen_texts.py, which packs the TX() texts
  boardmap/, qr/            the board maps from the KiCad boards; the QR codes' test vectors
  trace/                    the bench's bus cycles compared with a logic analyser's
  dump/                     the dumps of a serial log back into bytes, against an image
docs/                       constraints, conventions, design documents
```

The TRS-80 Model I Arduino Library (`Model1`, `M1Shield`, the screen base classes) is a
separate repository, pinned to one commit. Do not edit it from here and do not assume a
newer version of it.

There is no `include/` directory. It held the serial-driven tool this firmware replaced
and was removed in 1.1.0. Do not recreate it, and do not write code against its APIs
(`Model1TH`, `TO_LCD`, `MEMORY_PAGE_SIZE`, `parseSignalState`): they do not exist.

## Two build paths, one source tree

- **Arduino IDE**: one translation unit. `arduino_ide_includes.h` includes every `.cpp`
  under `screens/`.
- **PlatformIO**: every `.cpp` on its own, warnings as errors (`-Wshadow` included).

Consequences (docs/constraints.md, section 11):

- A new `.cpp` under `screens/` must be added to `arduino_ide_includes.h`. A `.cpp` next
  to the `.ino` must not be.
- A file-scope name is visible in every screen compiled after it. Give it a prefix that
  says whose it is (`SCOPE_`, `KEY_`, `RAM_`). An anonymous namespace does not isolate it.
- No constant is a macro; use `constexpr`.
- Include what you use. A missing include can pass the Arduino build and fail PlatformIO.

## The rules that damage hardware when broken

Each is in docs/constraints.md; the section is in parentheses.

- **Take the bus through `BusScope`** (`BusScope.h`) and check what `acquire()` returns.
  When it is false the bus is not yours: show the refusal (`showBusRefused()`,
  `BusRefusal.h`) and touch nothing (1, 5).
- **`Model1.begin(2)` only in `setup()`.** It reprograms the DRAM refresh timer (4).
- **The LED only through `StatusLed.h`.** The other `setLEDColor` overload can reprogram
  the refresh timer (3). The one exception is the keyboard tester's key colours (green,
  white, blue), set with the `LEDColor` overload and documented in `StatusLed.h`.
- **No write to `0x37E0`-`0x37FF` outside EI Writes**, and there only what
  `EiWriteList::allowed()` passes, after the operator has agreed on its page. A write there
  can be a floppy controller command (14); every write a check makes through `Model1Io` is
  held to that list once more (`WriteGuard.h`). A memory test takes its range through
  `MemoryMap::checkTestRange()`.
- **CR1 and CR2 are never both outputs.** They are the two contacts of the motor relay (12).
- **INT\* and WAIT\* idle as inputs** (`releaseSharedLines()`), never driven HIGH (22).
- **Edge connector pin 39 (Mega pin 17) is only read**, and only in `EdgePin39.h`: it is
  +5 V on some boards and ground on others (21).
- **Code that drives the pins asks `busMustNotBeTaken()` first**: on an Expansion
  Interface's outward connector the interface drives the bus itself (23).
- **No data driven at `0x3800`-`0x3BFF` while `RAS*` is low.** The keyboard drives the data
  bus there too (24).
- **`SYS_RES*` is never an output.** It is a gate output of the main board (25).
- **The harness does not preserve the Model I's memory or program** (18). Do not write
  "save, test, restore" code: say on the screen that the test overwrites, as the RAM tests
  do, and show `Text::powerCycleNotice()`.
- **Presence of memory is never tested by writing a value and reading it back** from the
  same address: where nothing answers, the bus echoes the last byte written (20).

## Memory: 8 KB for everything

Static data, heap and stack share 8192 bytes. What is static, and the budget each build is
held to, is in docs/README.md (Build footprint); on the OLED builds almost nothing is left.

- Strings in flash. A text the harness prints or logs is packed: `TX("...")`
  (`PackedText.h`), printed through `Texts.h`; run `scripts/texts/gen_texts.py` after adding
  or rewording one, or it does not compile (rule 23). `F("...")` is for what the library
  reads - a title, a menu row, a footer - and for a `%S` argument. Tables are `PROGMEM`,
  read with `pgm_read_*`. No `String`.
- No allocation in code that runs per byte, per line or per frame. Screens are allocated
  once, with `makeScreen<T>()` (`ScreenFactory.h`), which returns null when there is no
  room; a null screen leaves the current one in place.
- A new class with virtual functions costs static RAM for its vtable: about 62 bytes for a
  console screen (docs/README.md, "Build footprint"). Say in the commit message what a
  change adds to static RAM.
- `Model1.getStateData()` returns the bus as a `uint64_t` without allocating. Do not use
  `Model1.getState()`: it returns a `malloc`ed string that the caller has to `free()`.
- A formatted log call needs about 330 bytes of stack for its duration, 370 with a `TX()`
  format (docs/conventions.md, section 3.3). Log from shallow frames, not from inside a
  test loop.

## Screens

Screens derive from the library's `ConsoleScreen`, `ContentScreen` or `MenuScreen`
(docs/conventions.md, section 1).

- A screen changes to another by returning it from `actionTaken()`. It never calls
  `M1Shield.setScreen()` on itself; the boot chain's timed forward is in `AutoForward.h`.
- Work that takes longer than a moment does not run in `actionTaken()`. The handler sets
  a flag and `loop()` does the work (the RAM tests, the dumps).
- An override calls its base class: `ConsoleScreen::loop()` first, `close()` of the base
  last. A screen that sets the LED switches it off in `close()`.
- Colours are roles from `ConsoleStyle.h`: `setInk(*this, Ink::FAIL)`. No RGB565 literals.
  They are legible on the monochrome displays as well.
- Text is handed over whole and broken for the display: `printWrapped(*this, TX("..."))`.
  A verdict is printed with `printVerdict()`, and `M:Back` is `Hint::back()`.
- Sizes come from `_getContentWidth()` and `_getContentHeight()`. The displays range from
  128 x 64 monochrome to 480 x 320. At 128 pixels or less in either dimension (the ST7735
  and the OLEDs) the library draws no footer; its notifications and dialogs stand in a band
  at the bottom of the content area, and a console says in its own text what they would
  (docs/conventions.md, section 2.4). A screen works without a footer and without
  notifications.
- A result is a `TestOutcome` (`test_types.h`): PASS, FAIL or INCONCLUSIVE. A test that
  could not judge is INCONCLUSIVE, never PASS.

## The serial log

`logInfo(TX("Tag: what happened key=value"), ...)`, `logWarn()`, `logErr()` and
`logByOutcome()` (`Log.h`), with `%S` for a flash string, which stays `F()`. The
`Globals.logger` calls with an `F()` format only where the format is chosen at run time, or
for a debug line (docs/conventions.md, section 3.3). Every test writes a START line and
exactly one `RESULT` line (section 3). `LOG_DEBUG(...)` writes a debug-level line, in every
build. Nothing is logged while the bus is held without DRAM refresh; the Signal Generator,
which records what it drives while it drives it, is the one exception.

## Logic goes where it can be tested

Arithmetic, rules and text formatting live in headers without an Arduino dependency
(`RamTests.h`, `Detection.h`, `MemoryViewer.h`, `CassetteChecks.h`, `BusCanary.h`, ...) and
have host tests under `test/`. `FlashData.h` stands in for flash access on the host.

- Write the test first, and make it fail for the right reason before the fix.
- A test checks what the code is for - the fault is found, the healthy machine passes - not
  that the code runs.
- A limit that comes from a circuit diagram and not from a measurement is marked as such,
  and the feature that depends on it says on its screen that it is experimental and that
  its limits are not yet confirmed on machines (Cass. Tests, the crosstalk check). What can
  be normal is INCONCLUSIVE, not a FAIL: the crosstalk check's pairs. Cass. Tests can FAIL,
  and the user guide says not to change a part on its word alone.

## Before a change is done

```sh
pio run -e mega2560_ci          # PlatformIO, the library at its pinned commit
pio test -e native              # host tests
sh scripts/check.sh             # ASCII, line endings, registration, version, formatting
```

and the Arduino build: `arduino-cli compile --fqbn arduino:avr:mega M1TestHarness`. What CI
runs besides - the sanitizer build, the simulated bench, the nine displays - and what each
needs is in CONTRIBUTING.md ("What CI runs"); the files that are generated, and by what, under
"Generated files" there. Never edit a generated file. Adding a screen, a test area, a probe
or a scenario: the checklists at the end of docs/architecture/current-app.md.

## Style

- ASCII only, in sources, comments and documents. LF line endings.
- Formatting is `.clang-format` (2 spaces, 100 columns); CI checks it with clang-format
  19.1.7.
- Classes `PascalCase`, functions and variables `camelCase`, constants `UPPER_SNAKE_CASE`,
  private members and methods with a leading underscore.
- Every class has a comment in its header: what it is for, what it does to the Model I's
  bus and memory, and how it is left.
- A comment states what is true now and why. It does not tell the history of the code.
- Signal names carry their asterisk when they are active LOW: `RD*`, `TEST*`.
- User-visible changes get an entry in `CHANGELOG.md`.
