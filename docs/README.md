# TRS-80 Model I Test Harness - Design Documentation

Design notes for where this harness is going. These are working documents, not a
specification: the harness is under active development and breaking changes are
expected (see the top-level `README.md`).

## Why these documents exist

The harness today starts with a chain of four screens - Welcome, Target, Bus Check and
HW Detection - and then reaches every test from a menu by hand. Results outlive their
screens: `Globals` keeps one `TestOutcome` per test area for the menus and the report, and
the probes each test noted, from which the parts ledger works out which parts are cleared,
which are suspect and which test to run next; Diagnosis opens that test and comes back to
it. What the structure still cannot express:

1. Run a chosen set of tests, or all of them, unattended, in one pass with one report.
2. Know where the harness is plugged in beyond what Target can see from the connector, and
   cooperate with other units.

Both need a test that exists apart from the screen that draws it, which the orchestrator
can call ([architecture/test-framework.md](architecture/test-framework.md)). An earlier
attempt left a `struct TestSuiteResult` (one result per RAM test pass) that was declared
and never instantiated; it was removed in 1.1.0, and `git log -S TestSuiteResult` finds it.
The result model that exists since is what such a test reports into, not something to
build a second time.

## Maturity legend

Each document carries a maturity tag. The tag is load-bearing: **nothing tagged Ready
to build may depend on an unresolved Spike.** Read it before trusting a document.

| Tag | Meaning |
| --- | --- |
| **As built** | Describes the firmware as it is. Kept in step with the code. |
| **Binding** | Established facts about the hardware and toolchain. Violating these breaks things silently. |
| **Ready to build** | Designed against verified code. Can be implemented as written. |
| **Design ready** | Shape is settled, but some parts need hardware that does not exist yet. |
| **Living backlog** | An evolving list. Entries are added and re-prioritised freely. |
| **Schematic-derived, unconfirmed** | Read off a schematic for hardware that has never been powered on. Structurally sound, but not one claim has been observed on a working board. |
| **Generated** | Written by a generator from the board models; never edited by hand, and as true as the models are. |
| **Spike** | Research. Has an explicit go/no-go gate that must be passed before committing effort. |

## The documents

| Document | Maturity | What it covers |
| --- | --- | --- |
| [user-guide.md](user-guide.md) | As built | For whoever uses the harness: every screen, what it does to the Model I, how to read its results. |
| [troubleshooting.md](troubleshooting.md) | As built | Symptom, likely cause, what to do next. |
| [architecture/current-app.md](architecture/current-app.md) | As built | For whoever changes the firmware: the screens and how they lead to each other, who takes the bus and how, where state and logic live. |
| [constraints.md](constraints.md) | Binding | Hardware and toolchain invariants every change must respect. **Read this first.** |
| [conventions.md](conventions.md) | Binding | How the firmware is written: screens, the words on the display, the format of the serial log. Binding for new code. |
| [../workbench/README.md](../workbench/README.md) | As built | The harness in Patchbay: the bench, where the library checkout has to be, and what Patchbay shows that a Model I would not - Bus Check ends FAIL there. |
| [simulated-bench.md](simulated-bench.md) | As built | The firmware image in an AVR simulator against board models generated from the netlists: how to run it, how to write a scenario, what it has measured, and what it cannot show. |
| [architecture/test-framework.md](architecture/test-framework.md) | Ready to build | The test registry, result model, and orchestrator that unify boot diagnostics, single-test selection, and run-all. |
| [architecture/bus-acquisition.md](architecture/bus-acquisition.md) | Ready to build | Bus ownership as a scoped, verified, accounted resource - and why the acquisition count dominates run reliability. |
| [architecture/roles-and-modes.md](architecture/roles-and-modes.md) | Design ready | Physical positions the harness can occupy, capability gating, role selection and persistence, and the multi-unit coordination spec. |
| [reference/parts-coverage.md](reference/parts-coverage.md) | Generated, from the board model | Every part of a board: which of its faults the harness's probes see, which they do not, and which parts no probe can tell apart. The firmware's Diagnosis works from the same tables. |
| [reference/expansion-interface.md](reference/expansion-interface.md) | Schematic-derived, unconfirmed | Expansion Interface hardware reference: address decode, IC designators, bit-to-IC maps, connectors. |
| [architecture/ei-test-design.md](architecture/ei-test-design.md) | Schematic-derived, unconfirmed | Test designs for EI RAM, the floppy controller, the real-time clock, the printer port, and RS-232. |
| [spikes/reliable-bus-takeover.md](spikes/reliable-bus-takeover.md) | Spike | Whether the TEST\* flaw can be worked around without the hardware fix. Answers the screen-printer question. |
| [test-catalog.md](test-catalog.md) | Living backlog | Test opportunities across address decode, Expansion Interface, Z80 exercising, and signal/timing. |
| [spikes/program-injection.md](spikes/program-injection.md) | Spike | Loading programs from SD into the machine, by cassette replay and by direct bus write. |

## Reading order

- **Adding a test?** `constraints.md`, then the checklists at the end of
  `architecture/current-app.md` - a screen, a test area, a probe, a scenario - for what is
  built today. Run-all is designed in `architecture/test-framework.md`, which says what of
  it Diagnosis has built (1.8.0); ideas are in
  `test-catalog.md`.
- **Working on hardware or a new plug position?** `architecture/roles-and-modes.md`.
- **Touching anything timing-sensitive, the LED, or `Model1.begin()`?**
  `constraints.md` - several of its entries describe traps already present in the tree.
- **Want to see what a change does on a machine, without one?** `simulated-bench.md`, and
  read its last section first.
- **Looking for what is unfinished or was never ported from the old serial tool?**
  [`../TODO.md`](../TODO.md), the engineering backlog, which also names the larger designs
  the catalog's ideas depend on. `test-catalog.md` holds test ideas.

## Current state, in one page

Verified against the tree at the time of writing.

**Platform.** Arduino Mega 2560 plus the M1Shield, into the Model I 40-pin expansion
edge connector. **SRAM is the binding constraint.** Flash nearly was too in 1.6.0, whose
wider tables and board map took 28 KB more; 1.6.1 made the image 30 KB smaller without
taking anything out, which let 1.7.0 put every feature into every build. 1.8.0 took 21 KB
more: its largest image, the ST7735's, is 2,179 B below the budget CI holds (23,511 B in
1.7.0), and the budget is 5,952 B below what the part holds. **The first 64 KB of flash is a limit of its own.**
Every string and table the firmware reads with `F()`, `TX()`, `pgm_read_*`, `memcpy_P` or
`strcpy_P` has to lie there, since those reads take a 16-bit address; `scripts/size_check.sh` fails an image whose flash data ends less than 256 bytes below
it, and reports how much is left. Tables too large for that room go after the code
(`FAR_FLASH`, `FlashData.h`), between `_exit` and avr-libc's halt; `size_check.sh` also
fails an image whose `_exit` does not run into the sketch's own halt first (1.8.0), so that
`abort()` never runs them as code. A new screen class costs static RAM as well - its table of
virtual functions is kept there, 62 bytes of it for a console screen (54 with library 1.4.0),
52 for a menu, 44 for a content screen (below) - and so does a `switch` that only maps values.

### Build footprint

Measured for 1.8.0 (17 December 2026) with `scripts/size_check.sh`, built with library
2.2.1; the PlatformIO image and the nine displays as the Arduino IDE builds them:

| Build | Flash | Static RAM |
| --- | --- | --- |
| PlatformIO, `mega2560_ci`, ST7796 | 244,607 B (96.3%) | 3,366 B (41.1%) |
| Arduino IDE / arduino-cli, ST7796 | 245,647 B (96.7%) | 3,479 B (42.5%) |
| ST7789 320x240 | 245,511 B (96.7%) | 3,477 B (42.4%) |
| ST7789 240x240 | 245,495 B (96.7%) | 3,477 B (42.4%) |
| ST7789 320x170 | 245,517 B (96.7%) | 3,477 B (42.4%) |
| ST7735 | 245,821 B (96.8%) | 3,477 B (42.4%) |
| ILI9341 | 245,047 B (96.5%) | 3,487 B (42.6%) |
| HX8357 | 245,099 B (96.5%) | 3,479 B (42.5%) |
| SSD1306 | 236,773 B (93.2%) | 3,531 B (43.1%) |
| SH1106 | 235,901 B (92.9%) | 3,658 B (44.7%) |

The arduino-cli image has 113 B more static RAM than PlatformIO's (111 B in 1.6.1): the
Arduino builder compiles the Wire library, which Adafruit BusIO includes, and its TWI
interrupt keeps Wire's buffers although nothing uses them on a colour panel. The largest of
the nine display builds are the ST7735 one for flash, 2,179 B below the budget, and the
SH1106 one for static RAM; the two OLED images have no board map and are some 9 KB smaller
in flash. The budgets CI holds every build to are 248,000 B of flash (200,000 B
before 1.3.0, 210,000 B in 1.3.0, 220,000 B in 1.4.0 and 1.5.0; 1.6.0's probes, wider fault
tables, board map and QR codes took 28 KB more on the colour panels; the part holds
253,952 B) and 4,096 B of static RAM, and for the two OLED ones 3,830 B (3,550 B in 1.3.0):
what heap and stack need at most is measured on the simulated bench (Screen Mirror, 3,267 B
on both ST7796 images in 1.8.0, 3,244 B in 1.7.0, 3,240 B in 1.4.0, 3,500 B in 1.3.0) and
held 5 B below the figure the budget is computed from, `HEAP_STACK_MOST` (28 B in 1.7.0, 32 B
in 1.4.0, 52 B in 1.3.0), and an OLED's 1 KB frame buffer comes on top
(`scripts/size_check.sh`). The SH1106 image has 172 B of that budget to spare, the SSD1306
image 299 B (200 B and 325 B in 1.7.0). 1.7.0 was 223,363 B and 3,336 B (PlatformIO),
1.6.1 214,289 B and 3,478 B, 1.6.0 245,032 B and 3,490 B, 1.5.0 216,716 B and 3,533 B, 1.4.0 211,022 B and 3,528 B, 1.3.0 198,792 B and 3,190 B (`mega2560`, library
1.4.0), 1.2.1 191,312 B and 3,367 B, 1.2.0 185,950 B and 3,306 B, 1.1.0 134,034 B and
2,858 B.

What heap and stack hold together at most on the bench, and the firmware's own low-water
mark, `minFree` in the report (the room neither has used; `ram-mirror-report` asks at least
400 B), on the deepest paths in 1.8.0 - Screen Mirror, Diagnosis and the report
(`sim/scenarios/short/ram-mirror-report.scn`), and Diagnosis with the Rev G table and the
report (`ram-ledger-report.scn`); on the OLED images the frame buffer is in the first figure,
whose limit there is 4,298 B:

| Image | Screen Mirror and the report | Diagnosis with a table and the report |
| --- | --- | --- |
| PlatformIO, ST7796 | 3,267 B, `minFree` 1,117 B | 2,177 B, `minFree` 2,464 B |
| arduino-cli, ST7796 | 3,267 B, `minFree` 1,004 B | 2,177 B, `minFree` 2,351 B |
| arduino-cli, SSD1306 | 3,412 B, `minFree` 807 B | 3,323 B, `minFree` 1,254 B |
| arduino-cli, SH1106 | 3,403 B, `minFree` 689 B | 3,327 B, `minFree` 1,124 B |

The tables of virtual functions take 2,158 B of the ST7796 images' static RAM, in 45 tables,
and 2,224 B in 47 of the SH1106 image's: 62 B for each console screen (`ConsoleScreen` and
the thirteen screens on it), 52 B for a menu, 44 B for a content screen such as the
keyboard tester (`scripts/size_report.sh`, `avr-nm`).

Since 1.7.0 there are no feature options: every build has the cassette tests, the crosstalk
check, the debug lines and the joystick, which take 9 KB of flash and the cassette suite's
62 B of static RAM. The three RAM suites made one class gave back 202 B of static RAM and
0.8 KB of flash.

The percentages are of what the toolchain reports as the maximum: 253,952 bytes of flash
(the part's 256 KB less the bootloader) and 8,192 bytes of SRAM. Static RAM is `.data` plus
`.bss`; the rest of the 8 KB is what heap and stack share, and About shows how much of it
is free at that moment. To measure again: `pio run -e mega2560_ci` prints both figures, and
`scripts/size_check.sh` is what CI holds them against. This is the one place the figures
are kept.

**Bus access.** `TEST*` is the only bus-takeover primitive. There is no
BUSRQ/BUSAK/HALT/RFSH/CLK access anywhere in the library. See `constraints.md` for why
this matters far more than it first appears.

**What exists.** Described screen by screen in
[architecture/current-app.md](architecture/current-app.md) and, for its user, in
[user-guide.md](user-guide.md). In short: bus verification (`BusCheckConsole`), hardware
detection, 12 memory-test algorithms in 19 passes with failing-bit-to-IC mapping
(`RAMTestSuiteConsole`, one screen for DRAM, VRAM and EI RAM, on the algorithms of
`RamTests.h`), ROM checksums, identification and dump, a full 64x16 video mirror, video
test screens, a keyboard matrix tester, memory viewers with serial dumps, a manual signal
generator and an oscilloscope, a serial log with a report, a shield test, and a Help page
whose QR code leads to the user guide.

Since 1.2.0 also: a step that says what is on the cable (`Target.h`); a parts ledger that
puts the results of all tests together and says which parts they clear and which they
suspect (`Diagnosis.h`, on fault dictionaries computed from models of the boards -
[reference/parts-coverage.md](reference/parts-coverage.md)); hints at the board revision;
and the first tests of an Expansion Interface, with a Model I or alone: its clock, its
interrupt line and its RAM (`EiChecks.h`). Since 1.2.1: the ledger offers a swap of a
suspect with a part that is tested good and judges the tests that follow (`SwapCheck.h`);
Target knows an interface that shows no clock by its memory (`TargetMemory.h`); and the
bench writes its bus cycles as a trace that `scripts/trace/compare.py` compares with a
logic analyser's capture. Since 1.6.0: on the colour panels, each board drawn with its
parts coloured by state and its link to RetroStack's site as a QR code (`BoardMap.h`,
`MapLink.h`); the interface's floppy controller, drive selects, motor timer and printer
latch, written to with consent (`EiWrites.h`); the keyboard's rows and columns, which name
their chips (`KeyboardEvidence.h`); the RS-232 card's ports read (`Rs232Check.h`); and soak
in the RAM suites (`Soak.h`). All of it has run on the simulated bench
([simulated-bench.md](simulated-bench.md)) and on no machine.

**What does not exist.** Any run-all but Diagnosis's (SELECT, 1.8.0: the ledger's tests in
its order, `RunAll.h`); any port I/O beyond port `0xFF` (the library's
`Cassette` class reads and writes it through `Model1::readIO`/`writeIO` for the video and
cassette menus and the song player, and hardware detection's quick probe writes it with
`writeIO` and reads it with a settled cycle of its own) and the reads of ports `E8`-`EF`
with which EI Check looks for an RS-232 card - no other port has been written or read; any
write at `37E0`-`37FF` but the ones `EiWriteList.h` lists, which EI Writes makes once you
have agreed to them; any SD card use, any CAS or CMD parsing.

**Experimental code.** Written and tested on the host and the bench, but judged against
limits that come from circuit diagrams. Each is a feature to confirm on a known-good
machine, not dead code; since 1.7.0 both are in every build, and say on their screens that
they are experimental.

| Feature | Where | State | What is missing |
| --- | --- | --- | --- |
| Cassette tests | `CassetteChecks.h`, `screens/cassette/CassetteTestSuiteConsole` | Eleven steps over the relay, the output levels and the input flip-flop; nine are judged | A run on a known-good machine: the voltage limits and the input stimulus are unconfirmed ([`../TODO.md`](../TODO.md)) |
| Crosstalk check | `Crosstalk.h`, run by `BusCheckConsole` | Pulls one line LOW at a time and reports lines that follow, as inconclusive | A run on a known-good machine and on one with a known bridge, before a pair may count as a fault |

### Sources outside this repository

| What | Where | Version the documents were checked against |
| --- | --- | --- |
| TRS-80 Model I Arduino Library (`Model1`, `M1Shield`, the screen classes). Cited as "the library", with paths under its `src/` | <https://github.com/RetroStack/TRS-80-Model-I-Arduino-Library> | Commit `7551221`, 2.2.1. Both build paths are pinned to it; line numbers in these documents refer to it, except in [spikes/program-injection.md](spikes/program-injection.md), which cites commit `a2b61ed` (1.4.0) |
| Schematics and netlists of the main boards and the Expansion Interface | See [constraints.md](constraints.md#where-the-hardware-facts-come-from) | As listed there |
| TRS80_M1_Info, RetroStack's hardware reference: the netlists the board models are generated from, and its parser `verify/netlist.py` | <https://github.com/RetroStack/TRS-80-Model-I-Info>, a clone named by `TRS80_M1_INFO` ([../CONTRIBUTING.md](../CONTRIBUTING.md#checkouts-outside-this-repository)) | Commit `bb8a80c` (4 October 2026): the board models are generated from it, and the weekly workflow compares them with its netlists (rule 10); each model carries the sha256 of its netlist |
| RetroStack's KiCad projects of the Model I: the boards the board map is drawn from | <https://github.com/RetroStack/TRS-80-Model-I-G-E1>, `-Keyboard-ALPS` and `-Expansion-Interface-Rev-D`, cloned as `M1_G`, `Keyboard_ALPS` and `Expansion_Interface_D` into the folder `TRS80_KICAD` names | The commits `M1TestHarness/BoardMaps.h` names, `9b7a6ad`, `7875a89` and `733c834`: the weekly workflow compares the map with them (rule 22) |
| RetroStack's TRS-80 Model I emulator, which `scripts/emu_facts.py` and the spikes ask | <https://github.com/RetroStack/TRS-80-Model-I-Emulator>, the `trs80` binary named by `TRS80_EMULATOR` | Version 0.3.0 |

**Removed in 1.1.0.** The `include/` tree, the serial-driven tool this firmware replaced,
was dead and not compiled. Its RS-232 register decode is preserved in
[reference/expansion-interface.md](reference/expansion-interface.md#rs-232-registers), and
the things only it could do are listed in [`../TODO.md`](../TODO.md). The source is in
history: `git show 6fbd97b:include/<file>`.
