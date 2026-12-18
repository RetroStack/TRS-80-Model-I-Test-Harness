# The application as built

**Maturity: As built.** Describes the firmware as it is, for whoever changes it. The
other documents in this folder are designs for where it is going. What a screen does for
its user is in [../user-guide.md](../user-guide.md); the rules are in
[../constraints.md](../constraints.md) and [../conventions.md](../conventions.md).

## Shape

One screen is open at a time. A screen is an object of a class derived from the library's
`ConsoleScreen` (scrolling text), `MenuScreen` (a list) or `ContentScreen` (draws for
itself). It is created with `makeScreen<T>()`, handed to the library, and deleted by the
library when the next one replaces it. Nothing of a screen survives it: what has to outlive
a screen is in `Globals`, with a few exceptions kept next to the code that uses them (see
"Where state lives").

```text
setup() -> logo -> WelcomeConsole -> TargetConsole -> BusCheckConsole -> HardwareDetectionConsole -> MainMenu
                        |                |                 |                                           ^
                        | MENU           | "EI outward"    | no bus; an interface alone; a held line   |
                        +----------------+-----------------+-------------------------------------------+
```

The four boot screens move on by a timer (`AutoForward.h`) or a button. Target leads to the
main menu when its choice is "EI outward", where the bus must not be taken; the bus check
leads there when it could not take the bus, when only an Expansion Interface is on the cable,
and when it found a line held that HW Detection would drive (`HeldLines.h`). The bus check
does not move on from a FAIL by itself. `loop()` in the sketch calls `M1Shield.loop()`, which
reads the buttons, calls the open screen's `loop()`, and passes button presses to its
`actionTaken()`. A screen leaves by returning the next screen from there. Then it reads a
character from the serial port, if one has come, and answers it (`answerSerial()`,
`SerialCommands.h`), and writes the settings to EEPROM where one has changed and no bus is
held (`storeChanges()`): between two runs of the screen's work, never inside one.

## Screens

Folders under `M1TestHarness/screens/` follow the main menu. Titles are the menu labels
([../conventions.md](../conventions.md), section 2.3).

| Main menu row | Screen class | Leads to |
| --- | --- | --- |
| (boot) | `WelcomeConsole`, `target/TargetConsole`, `BusCheckConsole`, `HardwareDetectionConsole` | each other, then `MainMenu` |
| Board Rev | `board/BoardRevisionMenu` | - |
| Target | `target/TargetConsole(true)` | - |
| Bus Check | `BusCheckConsole(true)` | - |
| HW Detection | `HardwareDetectionConsole` | - |
| Diagnosis | `diagnosis/DiagnosisConsole` | the test the ledger asks for: `BusCheckConsole(true)`, `HardwareDetectionConsole`, `rom/ROMDetectionConsole`, `expansion/EiCheckConsole`, `keyboard/KeyboardTester`, `expansion/EiCheckConsole(Mode::ASK)` (EI Writes), `common/RAMTestSuiteConsole(DRAM)`, `(VRAM)` and `(EI_RAM)`; and itself again: the page where a swap is entered (`DiagnosisConsole(from, with, stayed)`, title "Swap"), and on the colour panels the board map and a board's link (`Mode::MAP`, `Mode::LINK`, title "Map"; drawn by `diagnosis/BoardMapView`) |
| DRAM | `dram/DRAMMenu` | `common/MemoryViewerConsole(DRAM)`, `common/RAMTestSuiteConsole(DRAM)`, `common/RamSingleTestMenu(DRAM)` |
| ROM | `rom/ROMMenu` | `rom/ROMDetectionConsole`, `common/MemoryViewerConsole(ROM)`, `rom/ROMDumpConsole` |
| Cassette | `cassette/CassetteMenu` | `cassette/CassetteTestSuiteConsole`, `cassette/CassetteSongPlayerMenu` |
| Video | `video/VideoMenu` | `video/ScreenMirror`, `common/MemoryViewerConsole(VIDEO_RAM)`, `common/RAMTestSuiteConsole(VRAM)`, `common/RamSingleTestMenu(VRAM)`, `video/VideoTestScreensMenu` |
| Keyboard | `keyboard/KeyboardTester` | - (its Done page is drawn in place of the view) |
| Advanced | `advanced/AdvancedMenu` | `advanced/SignalOscilloscope`, `advanced/SignalGeneratorMenu` |
| Exp Interface | `expansion/ExpansionMenu` | `expansion/EiCheckConsole`, `expansion/EiCheckConsole(Mode::ASK)` and from there `Mode::WRITES` (EI Writes), `common/RAMTestSuiteConsole(EI_RAM)`, `common/RamSingleTestMenu(EI_RAM)` (EI Single), `common/MemoryViewerConsole(EI_RAM)` (EI Viewer), `expansion/EiCheckConsole(Mode::SCAN)` (Port Scan) |
| About | `about/AboutConsole` | - |
| Shield Test | `shield/ShieldTestConsole` | - |
| Help | `about/AboutConsole`, its `HELP` mode | - |

`common/RAMTestSuiteConsole` is the one screen of the three RAM suites, told apart by its
`TestArea` (`DRAM`, `VRAM`, `EI_RAM`): it owns the start prompt, the run, the stop and the
summary. Each memory's introduction, range and ICs are its members too, defined in its
folder's source - `dram/DRAMSuite.cpp`, `video/VRAMSuite.cpp`, `expansion/EiRamSuite.cpp`.
`RamSingleTestMenu` opens the same suite screens with the passes of one algorithm. The
soak (SELECT at the start) runs the whole suite lap after lap in the same screen.
MENU leads from every screen to the menu it was opened from; from a test that Diagnosis
opened (RIGHT), back to Diagnosis (`backToDiagnosis()`, a mark in `Globals` that the main
menu clears). In a run of all tests (SELECT on Diagnosis, `RunAll.h`, 1.8.0) Diagnosis opens
each test itself, and a test's page leads back once its verdict has landed: the sketch's
`loop()` arms the library's auto-forward on it (`runAllForward()`), which ends in that MENU.

## Who takes the bus

Taking the bus means asserting `TEST*`. Everything that does it through the library goes
through `BusScope` (`BusScope.h`), which checks that the line is free, reads `WAIT*` first
(LOW throughout: refused with TESTMod Yes, taken with a warning otherwise), arms DRAM
refresh with the takeover, and releases exactly once.

| Screen | Holds the bus | DRAM refresh | What it does to the Model I |
| --- | --- | --- | --- |
| `BusCheckConsole` | For its bus checks, a few seconds; drives `TEST*` itself, the library is stopped (`enterLowLevelMode()`). Not for the reset step, which only reads `SYS_RES*`, nor for RIGHT's wait for RESET again (from a menu, after a step nobody answered) | **Off** | Drives each line briefly; writes no memory. Memory is lost for lack of refresh |
| `HardwareDetectionConsole` | Once, for all probes; SELECT's soak once more, for its laps until MENU, hours if left (1.8.0) | On | Writes eleven cells of video RAM and fifteen of each 16K of DRAM it probes, eight rounds each (`Probes::cellFaults`), and puts back what was there; writes port `0xFF` - the display width toggled and set back, the cassette output and the motor off; reads the ROM, the keyboard and its mirrors, and sixteen addresses of `3000-37DF` and the region edges (never `37E0-37FF`) |
| `target/TargetConsole` | Once, for three reads; not at all when it hears the outward connector of an Expansion Interface | On | Reads the ROM's place, the keyboard port, `37E0` (which answers the interface's clock). Where those found nothing and no data line is held, writes two cells at `8000`, at `C000` and at `4000` and puts them back (`TargetMemory.h`) |
| `expansion/EiCheckConsole` | Once, about two seconds | On | Reads `37E0`-`37FF` (and `37E1-37E3` twice each, for the aliases - three times where the clock ticks between the two), and ports `E8-EF` with IN cycles (the RS-232 card); writes fifteen cells of each bank of the interface's RAM that answers and puts them back; one cell of each bank in the library's order and with `WR*` before `RAS*` (`Model1Io::writeWrFirst()`, only at `8000-FFFF`), `37E8` a hundred times more, and with a Model I a marker at `4000` and `8000`, each put back (`EiWritePath.h`, 1.8.0). No write to `37E0`-`37FF` |
| `expansion/EiCheckConsole`, EI Writes (`Mode::WRITES`) | Once, after the operator agreed (`Mode::ASK`): about four seconds - the clock check, about a second, the writes, then the motor timer, 2.97 s by its parts and at most 5 s - so at most about six. On the simulated bench 4.2 s, 3.0 s of it the motor timer (1.8.0, `long/ei-writes-alone.scn`) | On | Writes the floppy controller's registers, the drive select (each drive in turn, which starts the motor timer), `37E4`, and with the loopback plug the printer latch - only what `EiWriteList.h` lists (constraints, section 14); leaves them cleared |
| `expansion/EiCheckConsole`, Port Scan (`Mode::SCAN`) | Once, about 55 ms, taken again up to twice where the ROM canary does not agree (`acquireTrusted()`) | On | IN cycles at every port `00`-`FF`, two each (the data lines pulled low, then high); writes nothing |
| `RAMTestSuiteConsole(EI_RAM)` | Briefly for its introduction (two cells per bank, put back), then for the whole run | On | Overwrites `8000`-`FFFF`, or the bank of it that answers |
| `MemoryViewerConsole` | Per page shown, and once for a dump | On | Reads only |
| `RAMTestSuiteConsole(DRAM)`, `(VRAM)` | For the whole run, minutes; a soak for every lap until MENU, hours if left | On | Overwrites its range many times |
| `ROMDetectionConsole`, `ROMDumpConsole` | Once | On | Reads only; ROM Detection writes one byte at `0000`, `1000` and `2000` on SELECT after its result, and puts it back where memory kept it |
| `CassetteMenu`, `VideoMenu` | For each port access, briefly | On | Reads and writes port `0xFF` (relay, character mode, character generator) |
| `CassetteSongPlayerMenu` | For a whole tune | **Off**, switched off explicitly so that the refresh interrupt does not disturb the timing of the notes | Writes port `0xFF`. Memory is lost |
| `CassetteTestSuiteConsole` | For the run, seconds | On | Writes port `0xFF`; drives the shield's cassette pins |
| `ScreenMirror` | Every 500 ms while live; not while held. Refused: again when `TEST*` reads HIGH, never on an interface's outward connector, up to 8 s apart while `TEST*` does not go LOW | On | Reads video RAM and port `0xFF` |
| `VideoTestScreensMenu` | Per test screen | On | Fills the video RAM |
| `KeyboardTester` | From `open()` to `close()`, as a member scope, taken again up to twice where the ROM canary does not agree (`acquireTrusted()`); LEFT's 60 s watch in that hold | On | Reads the keyboard's addresses |
| `SignalGeneratorMenu`, `SignalOscilloscope` | Only when the operator switches `TEST*` on in the generator - in its menu or in the oscilloscope's bar. The pins belong to `AdvancedSignalController` from the moment the Advanced menu opens until it is left | **Off** | The generator drives what the operator sets, or Walk all; the oscilloscope's plot only reads |
| All others | Never | - | Nothing |

Refresh "On" means the Timer 2 interrupt in the sketch runs while the bus is held
([../constraints.md](../constraints.md), sections 2 to 5). The two screens that work on the
pins directly are the exceptions to `BusScope`; the song player takes the bus through one
and then switches the refresh off (constraints, section 5).

A takeover is not known to have worked. The RAM suites (DRAM, VRAM, EI RAM), ROM
detection, hardware detection and its soak, EI Check, EI Writes, Port Scan and the keyboard
test check it against the ROM (`BusCanary.h`, described in
[bus-acquisition.md](bus-acquisition.md#what-is-built)); where it does not agree, EI Writes
writes nothing and ends INCONCLUSIVE. The bus check listens for a running machine before it
starts (`Presence.h`). Every takeover, refusal and canary
verdict is counted for the report (`BusCanary::Tally`, bus-acquisition.md "Accounting").

## Where state lives

`Globals` (`globals.h`) is the one object that outlives screens: the library objects
(`logger`, `cassette`, `keyboard`, `rom`, `video`), the settings (board revision, what is on
the cable, lower-case modification, DRAM size set and detected, TESTMod, the video settings
last written), the row each menu was left on, one last result per test area for the menus and
the report, and the evidence for the parts ledger: which probes have passed and which have
failed, a bit each (`Diagnosis::Evidence`). Every test that judges something records it
there; changing the target forgets it, and so does clearing the ledger on the Diagnosis screen
(LEFT, then RIGHT on the page that asks). With it
are kept which tests have recorded and which have recorded a failure, a bit each, and a
swap that is being judged (`SwapCheck::Swap`): its two parts and what had run and failed
before it. Entering a swap forgets the evidence and keeps that; a change of target or of
board revision, and LEFT, forget the swap as well. The boards HW Detection found to fit,
the ROM set last recognised, the lines the last Bus Check found following each other
(`BridgedLines.h`: the count and the first two pairs) and the operator's answer on Video >
Test Screens (Looks right, Looks wrong, or none) are kept beside it, and forgotten with it on
LEFT and with another target - the answer on a swap as well; the report writes them. All of
what the tests found, from the evidence to the answer, is one member, a
`StoredResults::Results` (`StoredResults.h`, 1.8.0).
Three settings are kept in EEPROM as well (1.8.0): the board revision, the DRAM size chosen
in the DRAM menu and TESTMod (`SettingsStore.h`, the bytes; `SettingsStore.cpp`, the
EEPROM). `loadStoredSettings()` reads them in `setup()`, before the first screen, and applies
them through their setters, which log each one that changes - and says what it found, which
`WelcomeConsole` shows (applied, or invalid: then it waits for a button); a setter marks them changed
(`markUnsaved()`, in the byte that holds TESTMod), and `storeChanges()`, from the
sketch's `loop()` while the harness holds no bus (`harnessHoldsBus()`), writes the bytes that
differ. So is what the tests found, that one member, marked as each finding lands and
written behind the settings. After a reset the block found is not written over until
Diagnosis has offered it (`resultsOffered()`): `storedResults()` asks whether it adds
anything on the boards that are set (`StoredResults::offers()`), and RIGHT on the offer adds
it to the session's (`restoreResults()`), LEFT lets the session's be stored over it. Target,
the lower-case modification and the lines the last Bus Check found held start afresh with
every reset. A run of all tests is two bytes beside them (`RunAll::Run`: where it is, a bit
for each test whose verdict landed in it, set by `setLastOutcome()` for a test Diagnosis
opened), stored after the results at `0040` and offered by Diagnosis after a reset that cut
it short.

Some things outlive screens outside `Globals`, each in the file that uses it. In
`BusScope.cpp`, private to it: what the start of the ROM read at the last takeover
(`busCanaryKnown`; forgotten with the evidence and on a swap), the session's takeovers
counted (`busTallied`; kept from start-up, whatever is forgotten), and the caller `WAIT*`
was last found LOW for (`waitLowSaidFor`; its warning is given once a caller). In
`screens/advanced/AdvancedSignalController.cpp`: the controller of the Signal Generator,
`AdvancedSignals` - what it drives, and the pins it holds from the moment the Advanced menu
opens until it is left - and whether its refresh notice and its power-cycle notice have
been shown (`siggenRefreshNoticeShown`, `siggenPowerCycleNoticeShown`, once per power-up),
which the generator's menu and the oscilloscope's bar share.

One setting stops the bus being taken at all: with the target "EI outward", `BusScope`
refuses, and so do the two paths that work on the pins directly.

Build options are macros in `config.h`, all starting with `HARNESS_`: since 1.7.0 the display
and the logo's time, every feature in every build. The two build ids, `HARNESS_BUILD_ID` and
`HARNESS_LIBRARY_ID`, are taken in `BuildId.h`, which only `globals.cpp` includes, each on
its own from the command line or from `scripts/build_id.py`'s header (tested by
`scripts/test_build_id.py`). One screen class serves the DRAM, video RAM and EI RAM suites:
on the AVR each class's table of virtual functions takes static RAM.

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
| `BusCanary.h`, `Presence.h` | Takeover canary, its retries and the session's tally; listening for a running machine | RAM suites, detections, EI Check, EI Writes, Port Scan, keyboard test; bus check |
| `Crosstalk.h`, `LineList.h` | Lines that follow each other; lists of line names | Bus check |
| `CassetteChecks.h` | What each cassette measurement has to be | Cassette tests |
| `KeyboardLayout.h`, `KeyGeometry.h`, `KeyTestState.h`, `KeyWatch.h` | Keys, their sizes on a display, what was pressed; LEFT's hands-off watch, the keys that closed by themselves in it, which the tally never counts | Keyboard test |
| `ScopeLayout.h`, `BusSnapshot.h`, `ScopeBar.h` | Pages and rows of the plot; the bus as log lines, its levels and which lines the harness drives; the soft-key bar's cells, the highlight's moves and the pop-up's box | Oscilloscope |
| `MirrorView.h`, `MirrorFont.h` | Scrolling, bars and 32-character columns of the mirror; the Model I's character shapes, five bytes each, and its block graphics, computed | Screen mirror |
| `SignalRules.h`, `BusWalk.h` | The generator's settings as a list; which choices need confirming; which addresses the counter skips and how a new address reaches the bus; the walks' values, and Walk all's steps | Signal generator, the oscilloscope's bar |
| `ShieldButtons.h` | Buttons down and seen | Shield test |
| `JoystickPresence.h` | Whether the shield's joystick is fitted, from one reading of its two axes with the pins' pull-ups on (1.7.0) | `findJoystick()` in `Buttons.h`, at power-on |
| `HeldLineGate.h` | The second press asked for before a screen drives a line the last Bus Check found held: which row it waits on, its window, the stick that asked | The menus that open a long run, Diagnosis's RIGHT, a viewer's dump, HW Detection's soak (`HeldLineGate.cpp` shows it) |
| `SerialCommands.h` | What a character typed on the serial port does: `r` the report, only from a menu with no bus held, `?` the list, anything else nothing | The sketch's `loop()` |
| `StoredResults.h` | What the tests found as the EEPROM keeps it: one `Results` in Globals, the boards it was found on, the block it makes and reads; what RIGHT on Diagnosis's offer adds to the session's, and whether it adds anything at all | `Globals`; `SettingsStore.cpp`, for the store and Diagnosis's offer |
| `SettingsStore.h` | The EEPROM's blocks, each with its magic, version and crc8, made and read as bytes: the settings (board revision, DRAM size chosen, TESTMod), the results' header with the tables' hash, the run's room at `0040`; why a block is absent or invalid; writing only the bytes that differ | `SettingsStore.cpp` (setup() and loop()) |
| `RunAll.h` | A run of all tests from Diagnosis: where it is, the tests it has had a verdict from, what it does at each visit of Diagnosis - the next test, or a stop and why - and its block at `0040` | `Globals`, Diagnosis, `SettingsStore.cpp`, the report |
| `Probes.h`, `ProbeEvidence.h` | A probe is one yes or no about the machine. The quick probes, as templates over a bus; what each test's own result is in probes | HW Detection; Bus Check, the RAM suites, ROM detection |
| `BusLineCheck.h`, `ControlLine.h`, `HeldLines.h` | The bus check's verdict on each line, as templates over the pins (the fault tables run the same code on the board models); the control lines in one order; the lines the last run found held, and which screens may still drive them | Bus Check; HW Detection, the RAM suites, Keyboard |
| `Diagnosis.h`, `FaultDictionary.h`, `LedgerText.h` | Elimination over a fault dictionary: what a pass clears, what a failure suspects, which test to run next. Reading the generated tables. The ledger's words | `Ledger.cpp`, Diagnosis |
| `LedgerRead.h`, `LedgerTables.h`, `LedgerLog.h` | The ledger read from the evidence, page by page; which table is for what is on the cable; the ledger as log lines | `Ledger.cpp`; `scripts/diagnosis/replay.cpp` replays a log on a PC with the same code |
| `SwapCheck.h` | Swap and confirm: which part a suspect changes places with, which tests are owed again after the swap, and what they then say - went with the chip, stayed, gone, unclear - and which suspects a swap the fault went with has cleared | `Ledger.cpp`, Diagnosis |
| `SeenWorking.h` | The ROM's prompt in video RAM; its keyboard scan heard on the bus | HW Detection, Bus Check |
| `Target.h`, `TargetMemory.h`, `RevisionHints.h`, `TargetPage.h` | What is on the cable, from what is heard and read - and, where that is nothing, from where memory answers; whether memory above 16K is judged by a main board's table alone; what the bus check leaves out for it; which board revisions fit what was seen; Target's page once it has asked, in a short form on the panels 128 pixels high or lower | Target, Bus Check, HW Detection, Diagnosis, Board Rev |
| `EiChecks.h` | The Expansion Interface's clock, its interrupt line and its RAM: what a bus with nothing on it cannot pass | EI Check, EI RAM |
| `EiWrites.h`, `EiWriteList.h` | EI Writes: the sequence, as a template over the bus, and the one list of what it may write | EI Writes; the bench's rule `latch-write` |
| `WriteGuard.h` | Which memory writes may be made at all: none in the keyboard's window, in the interface's block only what `EiWriteList.h` lists; one with `WR*` before `RAS*` only in the interface's RAM | `Model1Io::write()`, so every check's writes but the RAM suites'; `Model1Io::writeWrFirst()` |
| `EiWritePath.h` | The interface's write path in both orders of `WR*` and `RAS*` - which one a bank keeps, and "reads answer, writes do not" - a status read a hundred times, and the overlap marker at `4000` and `8000` | EI Check |
| `Rs232Check.h`, `EiAliases.h` | What the RS-232 card's ports read, and whether that is no card, a card, or a card that answers oddly, and what its `E8` and `EA` say bit by bit; every port's read for the port scan; whether `37E1-37E3` answer as `37E0` | EI Check, Port Scan |
| `KeyboardEvidence.h` | The keyboard's rows and columns from the keys seen, the Done page's lines and ticks, and what that gives the ledger | Keyboard test |
| `Soak.h` | A soak's laps, failing laps, and the minutes of the first and last failing one | The RAM suites, HW Detection's soak |
| `ProbeSoak.h` | HW Detection's soak: what its laps gather, probe by probe - passed once, failed once - and the two records the ledger takes at the end | HW Detection |
| `MapLink.h`, `LedgerMap.h`, `PartRef.h` | A board's link to RetroStack's map (format v1), and one board of the judged ledger as the map and the link need it; a part's reference as its letters and number, as all who read one read it | `Ledger.cpp`, the board map, `replay.cpp` |
| `BoardMap.h`, `BoardMaps.h` | The boards' layouts (generated from the KiCad projects), fitting one to a panel, and how each state looks | The board map |
| `QrCode.h`, `QrPicture.h` | A QR encoder for byte segments, versions 1 to 6; where a code goes on a panel, and Help's own symbol, made once | The board map's link; Help |
| `RamIcNames.h`, `DramSizes.h` | The chip behind each data bit of each bank, per board family; the sizes the DRAM menu steps through | The RAM suites, EI Check; the DRAM menu |
| `MenuPages.h`, `Notices.h`, `Paging.h`, `ConsoleFit.h`, `RefusedRow.h` | Pages of a menu on the small panels, which screens send their notices to which panels, the one spelling of a console's new page and auto-clear, what fits a line, the row that showed "No bus" | The menus, the consoles |
| `PackedText.h`, `FlashList.h`, `LogWords.h` | Texts stored as byte pairs and phrases, `TX()`: read a character at a time, broken into lines, formatted as a log line or into a buffer; names one after the other in flash, without padding; which log lines pass their arguments as words | Every console, the log |
| `TextWrap.h`, `Sentence.h`, `TextBuilder.h`, `Bits.h`, `CountOf.h`, `Timing.h`, `SongTiming.h`, `SongNotes.h`, `LogoLayout.h`, `IntRise.h`, `FlashData.h`, `DisplayBasics.h`, `test_types.h` | Word wrap, a sentence read from its parts, text in a buffer, bit counts, array sizes, timers, the songs' notes, the logo's scale and place, `INT*` read once it has risen, flash tables on the host, the hues and the size-1 font's cell, `TestOutcome` | Several |

The tests are in `test/test_*`, one folder per header, and run with `pio test -e native`.
`test/support/` holds a model of the Model I's memory that the RAM and detection tests run
against, and the board models (`boardsim/`) that the probes, the elimination and the
interface checks are tested on; `scripts/emu_facts.py` checks the memory model's rules
against an emulator. It also holds what several test programs share: the panels the
firmware is built for, with the areas the library lays out on them (`Panels.h`), for every
test of a layout; a ledger read back from a serial log (`LedgerReplay.h`, which
`scripts/diagnosis/replay.cpp` uses too); and the kits of the RAM, keyboard and dictionary
tests ([../../test/README.md](../../test/README.md)).

Six things are computed, not written. `scripts/check.sh` checks the first five: their files
against `scripts/generated.sha256` everywhere, CI included (rule 19; the packed texts are
not in it); the dictionaries' sources against the hash they carry (rule 11); the packed
texts against what their generator writes from the sources now (rule 23); and, only with a
checkout of the reference (`TRS80_M1_INFO`) or of the KiCad projects (`TRS80_KICAD`), the
board models and the board map against what their generators write now (rules 10 and 22).
The sixth is run by CI. How to run each generator, and what it needs, is CONTRIBUTING.md's
"Generated files"; the table here says what each is for:

| What | From | By | Used by |
| --- | --- | --- | --- |
| `test/support/boardsim/boards/Board*.h`: a model of each board, part by part and net by net - the Rev A, D, E and G, the TEC 20 (1.8.0), the Expansion Interface, the ALPS keyboard and the Tandy-to-TEC keyboard adapter | The KiCad netlists of the reference (`TRS80_M1_INFO`) | `scripts/boardsim/gen_board.py` | The host tests of the probes, of the elimination and of the interface checks; the dictionaries; the simulated bench |
| `M1TestHarness/dictionaries/Dictionary*.h` and [../reference/parts-coverage.md](../reference/parts-coverage.md): which probe fails for which fault of which part - four tables: the Rev G, the Rev G with an interface, the interface alone and the Rev D or E (1.8.0) | The board models, with every fault put onto them and the firmware's own probe code run against each | `scripts/diagnosis/gen_dictionary.py` | `Ledger.cpp` |
| `M1TestHarness/PackedTexts.{h,cpp}`: every `TX()` text, packed; and `test/test_packed_text/texts.h`, every text as written, for the test that unpacks them | The `TX("...")` texts of `M1TestHarness`, and the pairs and phrases in `scripts/texts/pairs.txt` and `phrases.txt` | `scripts/texts/gen_texts.py` | The consoles and the log, through `PackedText.h`; `test_packed_text` |
| `M1TestHarness/BoardMaps.h`: where each part of the ledger sits on its board | RetroStack's KiCad projects of the Rev G, the ALPS keyboard and the interface's Rev D (`TRS80_KICAD`) | `scripts/boardmap/gen_board_map.py` | The board map |
| `test/test_qr_code/vectors.h`: QR symbols made by two other encoders | The links Help and the board map encode | `scripts/qr/make_vectors.py`, with qrcodegen 1.8.0 and qrcode 8.2 | `test_qr_code`, which holds `QrCode.h` to them |
| What the firmware image does on those models, pin by pin | `sim/`: the image in an AVR simulator, the board models on its pins | `sim/run.sh` ([../simulated-bench.md](../simulated-bench.md)) | CI, and whoever changes something that touches the bus |

A dictionary is computed for exactly the boards that are on the cable together: the Rev G
alone, the Expansion Interface alone, the two together, and the Rev D alone - which serves a
Rev E as well, the same board to the model (1.8.0). They are not combined at run time. A
fault on an address or select line of one board makes it answer where the other board's
memory is, so a table computed for one board judges findings from two wrongly: a Rev D or E
with an interface has no table (`LedgerTables.h`'s `tableFor()`), and only the tables of the
Rev G and the interface have a board map (`hasMap()`).

Shared code that does depend on the Arduino core: `BusScope.{h,cpp}` (the takeover, the
canary's state and the refusals' log lines), `BusChecks.h` (the bus check's work on the pins,
for `BusCheckConsole` alone), `BusRefusal.{h,cpp}` (what the
operator is shown of a refused bus), `HeldLineGate.cpp` (what a menu or a console shows of
the held-line question), `BusIo.{h,cpp}` (the Model I as the
host-tested checks see it: `Model1Io` with the bus held, whose writes `WriteGuard.h` holds to
the blocks they may reach, `BusListener` without), `ControlLines.{h,cpp}`,
`StatusLed.h`, `ConsoleStyle.h`, `ConsoleAccess.h` (what several consoles do alike, as free
functions), `Texts.{h,cpp}`, `Log.{h,cpp}` (the harness's log calls, through `Globals.logger`;
`globals.h` includes it), `SystemReport.{h,cpp}` (the report About writes to the log),
`SettingsStore.cpp` (the EEPROM under `SettingsStore.h`, `StoredResults.h` and `RunAll.h`:
the settings read at the start, the results and a run checked there and offered by
Diagnosis, all written when they have changed),
`FreeRam.{h,cpp}` (free RAM now, and the least since the start), `Buttons.h`,
`ScreenFactory.{h,cpp}`, `MemoryDump.{h,cpp}`, `AutoForward.{h,cpp}`, `Ledger.{h,cpp}` (the
ledger read from `Globals` for the screen and for the log), `EdgePin39.h` (the one place that
names connector pin 39), `Logo.{h,cpp}` (the boot logo, its runs in flash), and
`screens/common/QrDraw.{h,cpp}` (a QR symbol on the panel, for Help and the board map: free
functions, which cost no table of virtual functions). A screen's own folder may hold a module
only its screens use: `cassette/CassetteSongData` (the songs),
`advanced/AdvancedSignalController` (the pins of the Signal Generator and the oscilloscope).

## Two build paths

The Arduino IDE compiles the sketch as one translation unit, with every `.cpp` under
`screens/` included from `arduino_ide_includes.h`; PlatformIO compiles each file on its own
through `src/main.cpp`. Both are built on every change, for every display option on the
Arduino path. The consequences for code are in
[../constraints.md](../constraints.md#11-new-screen-cpp-files-must-be-added-to-arduino_ide_includesh).

## Adding things

Each list names the files a change touches and the documents that follow it.

**A screen.**

- The class in `screens/<folder>/`, the folder of its main-menu entry; its `.cpp` in
  `arduino_ide_includes.h` (constraints section 11; `check.sh` rule 3). File-scope names
  carry the screen's prefix, and a constant is no macro (rule 27): the Arduino path compiles
  every screen as one file. Its header's guard is its file name (conventions 1.5; rule 28).
- Created with `makeScreen<T>()`, which returns null when there is no room. A new class
  costs about 62 B of static RAM for its table of virtual functions: say so in the commit.
- Its title is its menu label; its name, its footer hints and its log lines follow
  conventions 2.3, 2.4 and 3.1. The bench's table of menus has every row, and a title at
  most 13 characters (`sim/scenarios/menus.txt`, `check.sh` rule 17).
- What it does to the Model I goes into "Who takes the bus" above, and every bus access
  through `BusScope`, or into constraints section 5 if it cannot.
- A section in the user guide, and a scenario. Help on the device is a QR code to the guide
  (`AboutConsole::Mode::HELP`): it has no page per screen.

**A test area** - something that judges and keeps a result:

- `TestArea` in `test_types.h`; the ledger's areas come first, nine of them since 1.6.0,
  and sixteen fit - a bit each in the 16-bit masks of the ledger and of a swap
  (`SwapCheck.h`).
- `keepOutcome()` when it has a verdict, `keepNoOutcome(area, NoVerdict::SKIPPED` or
  `ABORTED)` when it has none (`showBusRefused()` with its area for a refused bus): the LED
  and the mark beside its menu row together; its field in the report (About, the `Report:`
  lines), where a run without a verdict reads `skipped` or `aborted` (`keptOf()`,
  `test_types.h`: every other reader takes those as none).
- If it notes probes: `Globals.recordEvidence()`, its name in the ledger's areas
  (`LedgerLog.h`), and `Diagnosis::Test` if Diagnosis is to ask for it.
- Its `RESULT` line and its log tag (conventions 3.1), and a scenario that ends in each
  verdict it can give.

**A probe** - one yes or no that the ledger counts:

- Its group or its place in one in `Probes.h` (`GROUP_SIZE`, `COUNT`), what its failure is
  called (`LedgerText.h`), and which test asks it (`Diagnosis::testOf()`).
- The board models must ask it as the firmware does (`boardsim/ProbeRun.h`), the generator
  must name it (`GROUP_TEXTS` in `gen_dictionary.py`, `groupName()` in `faults.cpp`), and
  the tables are computed again: about an hour (CONTRIBUTING, "Generated files").
- `test/test_probes`, and the scenarios that count probes in their `Ledger:` lines.

**A scenario:**

- A `.scn` file in `sim/scenarios/short/` or `long/` - 116 and 35 of them in 1.8.0, each set
  hours to run ([../simulated-bench.md](../simulated-bench.md#running-it)) - written as
  [../simulated-bench.md](../simulated-bench.md#a-scenario) describes; rows chosen by
  their label, and the run closed with the monitors' rules, fights and refresh, or a line
  that says why not.
- Run it with `sh sim/run.sh -v <file>`; a step whose words the bench should refuse gets a
  scenario in `sim/selftest/`.

## What is not here

No test registry, and run-all only as Diagnosis's mode ([test-framework.md](test-framework.md),
"As built"), no persistence but the settings, what the tests found and a run of all tests,
no SD card use, no Expansion Interface tests beyond its clock, its interrupt line, its RAM,
EI Writes and a read of the RS-232 card ([ei-test-design.md](ei-test-design.md)), no roles
([roles-and-modes.md](roles-and-modes.md)). The backlog is [`../../TODO.md`](../../TODO.md).
