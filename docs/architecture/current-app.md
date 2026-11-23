# The application as built

**Maturity: As built.** Describes firmware 1.1.0 as it is, for whoever changes it. The
other documents in this folder are designs for where it is going. What a screen does for
its user is in [../user-guide.md](../user-guide.md); the rules are in
[../constraints.md](../constraints.md) and [../conventions.md](../conventions.md).

## Shape

One screen is open at a time. A screen is an object of a class derived from the library's
`ConsoleScreen` (scrolling text), `MenuScreen` (a list) or `ContentScreen` (draws for
itself). It is created with `makeScreen<T>()`, handed to the library, and deleted by the
library when the next one replaces it. Nothing of a screen survives it: what has to outlive
a screen is in `Globals`.

```text
setup()  ->  logo  ->  WelcomeConsole  ->  DiagnosticConsole  ->  HardwareDetectionConsole  ->  MainMenu
                            |  MENU                 |  could not take the bus                      ^
                            +-----------------------+----------------------------------------------+
```

The three boot screens move on by a timer (`AutoForward.h`) or a button. The bus check
does not move on from a FAIL. `loop()` in the sketch only calls `M1Shield.loop()`, which
reads the buttons, calls the open screen's `loop()`, and passes button presses to its
`actionTaken()`. A screen leaves by returning the next screen from there.

## Screens

Folders under `M1TestHarness/screens/` follow the main menu. Titles are the menu labels
([../conventions.md](../conventions.md), section 2.3).

| Main menu row | Screen class | Leads to |
| --- | --- | --- |
| (boot) | `WelcomeConsole`, `target/TargetConsole`, `DiagnosticConsole`, `HardwareDetectionConsole` | each other, then `MainMenu` |
| Board Rev | `board/BoardRevisionMenu` | - |
| Target | `target/TargetConsole(true)` | - |
| Bus Check | `DiagnosticConsole(true)` | - |
| HW Detection | `HardwareDetectionConsole` | - |
| Diagnosis | `diagnosis/DiagnosisConsole` | the test the ledger asks for: `DiagnosticConsole(true)`, `HardwareDetectionConsole`, `rom/ROMDetectionConsole`, `expansion/EiCheckConsole`, `dram/DRAMTestSuiteConsole`, `video/VRAMTestSuiteConsole` |
| DRAM | `dram/DRAMMenu` | `common/MemoryViewerConsole(DRAM)`, `dram/DRAMTestSuiteConsole`, `common/RamSingleTestMenu(DRAM)` |
| ROM | `rom/ROMMenu` | `rom/ROMDetectionConsole`, `common/MemoryViewerConsole(ROM)`, `rom/ROMDumpConsole` |
| Cassette | `cassette/CassetteMenu` | `cassette/CassetteTestSuiteConsole`, `cassette/CassetteSongPlayerMenu` |
| Video | `video/VideoMenu` | `video/M1Terminal`, `common/MemoryViewerConsole(VIDEO_RAM)`, `video/VRAMTestSuiteConsole`, `common/RamSingleTestMenu(VRAM)`, `video/VideoTestScreensMenu` |
| Keyboard | `keyboard/KeyboardTester` | - |
| Advanced | `advanced/AdvancedMenu` | `advanced/SignalOscilloscope`, `advanced/SignalGenerator` |
| Exp Interface | `expansion/ExpansionMenu` | `expansion/EiCheckConsole`, `expansion/EiRamTestSuiteConsole` |
| About | `about/AboutConsole` | - |
| Shield Test | `shield/ShieldTestConsole` | - |
| Help | `help/HelpConsole` | - |

`common/RAMTestSuiteConsole` is the base of the three RAM suites: it owns the start prompt,
the run, the stop and the summary; the subclasses say which range and which ICs.
`RamSingleTestMenu` opens the same suite screens with the passes of one algorithm.
MENU leads from every screen to the menu it was opened from.

## Who takes the bus

Taking the bus means asserting `TEST*`. Everything that does it through the library goes
through `BusScope` (`BusScope.h`), which checks that the line is free, arms DRAM refresh
with the takeover, and releases exactly once.

| Screen | Holds the bus | DRAM refresh | What it does to the Model I |
| --- | --- | --- | --- |
| `DiagnosticConsole` | For its bus checks, a few seconds; drives `TEST*` itself, the library is stopped (`enterLowLevelMode()`) | **Off** | Drives each line briefly; writes no memory. Memory is lost for lack of refresh |
| `HardwareDetectionConsole` | Once, for all probes | On | Writes probe bytes to two cells of video RAM and into each DRAM block it tests, and puts back what was there; reads the ROM |
| `MemoryViewerConsole` | Per page shown, and once for a dump | On | Reads only |
| `DRAMTestSuiteConsole`, `VRAMTestSuiteConsole` | For the whole run, minutes | On | Overwrites its range many times |
| `ROMDetectionConsole`, `ROMDumpConsole` | Once | On | Reads only |
| `CassetteMenu`, `VideoMenu` | For each port access, briefly | On | Reads and writes port `0xFF` (relay, character mode, character generator) |
| `CassetteSongPlayerMenu` | For a whole tune | **Off**, switched off explicitly so that the refresh interrupt does not disturb the timing of the notes | Writes port `0xFF`. Memory is lost |
| `CassetteTestSuiteConsole` | For the run, seconds | On | Writes port `0xFF`; drives the shield's cassette pins |
| `M1Terminal` | Every 500 ms while live; not while held | On | Reads video RAM and port `0xFF` |
| `VideoTestScreensMenu` | Per test screen | On | Fills the video RAM |
| `KeyboardTester` | From `open()` to `close()`, as a member scope | On | Reads the keyboard's addresses |
| `SignalGenerator`, `SignalOscilloscope` | Only when the operator switches `TEST*` on in the generator. The pins belong to `AdvancedSignalController` from the moment the Advanced menu opens until it is left | **Off** | The generator drives what the operator sets; the oscilloscope only reads |
| All others | Never | - | Nothing |

Refresh "On" means the Timer 2 interrupt in the sketch runs while the bus is held
([../constraints.md](../constraints.md), sections 2 to 5). The two screens that work on the
pins directly and the song player are the documented exceptions to `BusScope`
(constraints, section 5).

A takeover is not known to have worked. The RAM suites, ROM detection and hardware
detection check it against the ROM (`BusCanary.h`, described in
[bus-acquisition.md](bus-acquisition.md#what-is-built)); the bus check listens for a
running machine before it starts (`Presence.h`).

## Where state lives

`Globals` (`globals.h`) is the one object that outlives screens: the library objects
(`logger`, `cassette`, `keyboard`, `rom`, `video`), the settings (board revision, lower-case
modification, DRAM size set and detected, the video settings last written), the row each
menu was left on, and one `TestOutcome` per test area for the menus and the report.
Nothing is written to EEPROM: a power cycle of the harness starts from the defaults.

Build options are macros in `config.h`, all starting with `HARNESS_`.

## Where logic lives

A screen draws, reads buttons and talks to the Model I. What it computes is in a header
without an Arduino dependency, which the host tests compile as it is:

| Header | What is in it | Used by |
| --- | --- | --- |
| `RamTests.h` | The twelve algorithms, the table of 19 passes, sets of passes, errors per bank | The RAM suites |
| `Detection.h` | DRAM size scan, lower-case probe, "one value everywhere" for ROM checksums | Hardware and ROM detection |
| `memory_map.h` | Addresses, DRAM sizes, which ranges a test may write, stored video bits | Everything that names an address |
| `BoardRevision.h` | Revisions, their family, whether video bit 6 is stored | Board Rev, the RAM suites |
| `MemoryViewer.h` | Page layout and paging, the text of a dump line | The viewers, `MemoryDump` |
| `BusCanary.h`, `Presence.h` | Takeover canary; listening for a running machine | RAM suites, detections; bus check |
| `Crosstalk.h`, `LineList.h` | Lines that follow each other; lists of line names | Bus check |
| `CassetteChecks.h` | What each cassette measurement has to be | Cassette tests |
| `KeyboardLayout.h`, `KeyGeometry.h`, `KeyTestState.h` | Keys, their sizes on a display, what was pressed | Keyboard test |
| `ScopeLayout.h`, `BusSnapshot.h` | Pages and rows of the plot; the bus as a log line | Oscilloscope |
| `MirrorView.h` | Scrolling, bars and 32-character columns of the mirror | Screen mirror |
| `SignalRules.h` | Which signal combinations need confirming, which addresses the counter skips | Signal generator |
| `ShieldButtons.h` | Buttons down and seen | Shield test |
| `TextWrap.h`, `Timing.h`, `SongTiming.h`, `LogoLayout.h`, `test_types.h` | Word wrap, timers, note lengths, logo scale, `TestOutcome` | Several |

The tests are in `test/test_*`, one folder per header, and run with `pio test -e native`.
`test/support/` holds a model of the Model I's memory that the RAM and detection tests run
against; `scripts/emu_facts.py` checks that model's rules against an emulator.

Shared code that does depend on the Arduino core: `BusScope.h`, `ControlLines.{h,cpp}`,
`StatusLed.h`, `ConsoleStyle.h`, `Texts.{h,cpp}`, `Buttons.h`, `ScreenFactory.h`,
`MemoryDump.{h,cpp}`, `AutoForward.h`.

## Two build paths

The Arduino IDE compiles the sketch as one translation unit, with every `.cpp` under
`screens/` included from `arduino_ide_includes.h`; PlatformIO compiles each file on its own
through `src/main.cpp`. Both are built on every change, for every display option on the
Arduino path. The consequences for code are in
[../constraints.md](../constraints.md#11-new-screen-cpp-files-must-be-added-to-arduino_ide_includesh).

## What is not here

No test registry and no run-all ([test-framework.md](test-framework.md)), no persistence,
no SD card use, no Expansion Interface tests beyond its RAM
([ei-test-design.md](ei-test-design.md)), no roles
([roles-and-modes.md](roles-and-modes.md)). The backlog is [`../../TODO.md`](../../TODO.md).
