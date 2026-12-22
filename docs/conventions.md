# Conventions

**Maturity: Binding** for new code.

How the firmware is written - its source, the text it shows and the log it writes - so that
one screen reads like another. `constraints.md` holds the rules the hardware and the
toolchain impose; these are the ones the project chose. A change to one of them is a change
to this file first.

## 1. Screens

### 1.1 Lifecycle

A screen that overrides `open()`, `close()` or `loop()` calls the same function of its
**direct** base class - the class it derives from, not `Screen`.

| Override | Base call | Why |
| --- | --- | --- |
| `loop()` | first | `ContentScreen::loop()` is where a notification times out |
| `close()` | last | the screen gives back what it holds (bus, LED, pins) while it is still whole |
| `open()` | where the first frame allows | the base draws the screen at once |

`open()` needs the remark. `Screen::open()` draws immediately, so anything the first frame
shows has to be in place before the base is called, and anything that needs an active screen
comes after it. The existing screens differ in which side they do their work on, each for
that reason, and were left as they are.

A screen that draws for itself (a `ContentScreen` subclass) draws from `loop()` and nowhere
else. A button handler changes state and sets a flag. A pass of `loop()` that drew something
ends with one `M1Shield.display()`: the OLED panels are buffered and show nothing without it.
`_drawContent()` draws the whole content area and does not flush; the framework does that
after it has called it.

A screen does not replace itself. Leaving happens by returning the next screen from
`actionTaken()` or from a menu's item handler. The one exception is the boot chain's timer
(`AutoForward.h`), and it has to be the last thing its `loop()` does: the screen it is made
from goes once that `loop()` has returned to `M1Shield`.

Screens are created with `makeScreen<T>()` (`ScreenFactory.h`), never with a bare `new`.

A console pages when it is full, and how it does so is set for what is being printed
(`setPagingMode()`):

| While | Mode | Why |
| --- | --- | --- |
| a test runs, and whenever the bus is held | `PAGING_AUTO_CLEAR` | The lines are progress. Nothing may wait for a button with the Model I's bus held |
| a result is shown | `PAGING_WAIT_BUTTON` | It is read, not watched. In the boot chain the library's default stays, which also moves on by itself |

Auto-clear is set with `setAutoClearPaging()` (`ConsoleStyle.h`), and a page that starts over
is cleared with `Paging::newPage()`, not `cls()`: one spelling for each (`Paging.h`; check.sh
rule 18). The library (2.2.1) keeps a full page until a character needs room; then, in a mode
that waits, it shows its prompt and the print returns once the page is turned. On a panel
without a footer the prompt stands in a band at the bottom of the content area, and a page
that can wait ends above it. A new page and auto-clear both turn a page that waits.

### 1.2 Input

`actionTaken()` has one shape:

1. `BUTTON_MENU` first. It returns the screen above - or, while a pop-up is open on the
   screen (the oscilloscope's bar), closes the pop-up.
2. Directions use the `*_ANY` masks (`UP_ANY`, `LEFT_ANY`, ...). They include the joystick,
   so a screen works the same with and without one. An exact `BUTTON_*` mask is for a
   combination of buttons only.
3. Every branch returns. One press is one action.
4. A direction - LEFT, RIGHT, UP or DOWN, a button or the stick - is reported again while it
   is held: after 400 ms, then every 120 ms. Stepping through a list, a page or a view may
   repeat; a screen that steps on a direction asks `isJoystickRepeat()` (`Buttons.h`) after
   the MENU branch and ignores the action when it says so. Anything else acts once a press: an
   action that drives the Model I, writes, changes a setting or answers a question, and a
   question that a second press answers, right after it is asked, call `oneActionPerPress()`
   (`Buttons.h`), which drops the press that is still held.
5. A screen that leaves on any button tests `BUTTON_ANY`, and its text says "any button".

In a menu, the item handler either returns a new screen, or runs one action and returns
`nullptr`. A row that steps a setting through more than two values takes the next on RIGHT
or SELECT and the one before on LEFT (DRAM Size, Signal Gen): the library opens a row on
all three, so the menu notes LEFT in `actionTaken()` before it hands the press on. The main
menu's TESTMod goes back on LEFT only as far as Unknown, not round to Yes: a press too many
does not say the fix is there (`stepTestMod()`, `SettingsStore.h`). A menu that other screens return to opens on the row it was left from
(`Globals.getMenuItem()`), and a list of choices opens on the current one. Items are named
by a private `enum Item` whose first enumerator is `ITEM_BACK = -1`, and a `static_assert`
ties the number of labels to `ITEM_COUNT`. A menu whose rows are a table - row n is entry n,
as in Board Rev, Song Player, the single RAM tests and Signal Gen - names only `ITEM_BACK`.
The main menu has none: there is nothing above it.

### 1.3 Class layout

One section of each, in this order:

1. `public` - types the interface needs, the constructor, the overridden public virtuals.
2. `protected` - overrides of the base's protected virtuals (`_executeOnce()`,
   `_drawContent()`, `_getSelectedMenuItemScreen()`, ...). An inherited virtual keeps the
   access level it has in the base class.
3. `private` - types, helpers, data.

Types are the nested types, the enumerations and the `static const` members; helpers are the
private member functions; data are the members that make up the object. Tidying a class
moves types and helpers, never the data: their order is the object's layout, and every
initialiser list follows it (`-Wreorder`, an error in the PlatformIO build).

In new code a member gets its first value where it is declared (`uint8_t _titlePage =
0xFF;`), or, when the value comes from the constructor's arguments, in the constructor's
initialiser list - not by an assignment in the constructor's body. One constructor does not
mix the list and the body. Older screens that set their members in the body keep that until
they change for another reason.

A helper that touches no member is `static`, or a free function in the source file. A member
function that changes nothing is `const`.

### 1.4 Names

- Types are `PascalCase`. Enumerations are `enum class` with a fixed underlying type and
  `UPPER_SNAKE` enumerators; the exceptions are at the end of this list.
- Public methods are `camelCase`. Everything that is not public starts with an underscore:
  `_camelCase` for methods and for data members.
- A screen class says what kind it is: `...Menu` for a `MenuScreen`, `...Console` for a
  `ConsoleScreen`. A `ContentScreen` subclass is named for what it is (`KeyboardTester`,
  `SignalOscilloscope`).
- Names at file scope: see `constraints.md`, section 11.
- A header that is not a screen has a `PascalCase` file name and puts what it defines in a
  namespace of that name (`Crosstalk.h`, `LedgerText.h`, `QrDraw.h` under `screens/`).
  `memory_map.h`, `test_types.h` and `globals.h` are older than this rule and keep their
  names. Three other forms are accepted:
  - A family of headers shares the family's namespace: the `Ledger*.h` headers use `Ledger`,
    `TargetMemory.h` uses `Target`, `DramSizes.h` and `memory_map.h` use `MemoryMap`,
    `PackedText.h` and `PackedTexts.h` use `PackedTexts`, `ControlLine.h` uses `ControlLines`
    and `KeyTestState.h` uses `KeyTest`. The last two are sources of the fault tables
    (`CONTRIBUTING.md`): a rename would wait for a regeneration.
  - A header named for the one type it defines has that type at global scope, with what
    belongs to it: `BusScope.h`, `HeldLineGate.h`, `RefusedRow.h`, `MemoryDump.h`,
    `TextBuilder.h`, `BoardRevision.h`, `ConsoleAccess.h`, `AdvancedSignalController.h`.
    `Timing.h` keeps its timer classes beside its `namespace Timing`.
  - What every file speaks is global vocabulary: `Bits.h`, `CountOf.h`, `Buttons.h`,
    `BusIo.h`, `BusRefusal.h`, `EdgePin39.h`, `FlashData.h` (the host's stand-in for
    `avr/pgmspace.h`), `Log.h`, `FreeRam.h`, `SystemReport.h`, `ScreenFactory.h`,
    `AutoForward.h` and `Logo.h`, and the free functions of `ConsoleStyle.h` and `Texts.h`
    beside their namespaces.
- A helper that only the header and its family use, and no caller, goes in a nested
  namespace named `Internal` (`Ledger::Internal`, `QrCode::Internal`).
- The exceptions to `enum class` are plain `enum`s, still with a fixed underlying type:
  - a menu's `enum Item` (1.2) and the oscilloscope's bar cells, which number rows and cells;
  - the probe groups of `Probes.h` and the element kinds of `FaultDictionary.h`, because they
    index the generated fault tables. Both headers are sources of those tables, and a rename
    waits for a regeneration;
  - an enumeration that indexes a table in flash or numbers bits: `BoardMap::Style`,
    `RamIcNames::Row`, `ShieldButtons::Button`, `Songs::Pitch`.

### 1.5 Headers

A header is guarded by `<FILE_NAME>_H` and closed with `#endif  // <FILE_NAME>_H`: the file's
name in upper case, with `_` before each word. A word begins at a capital after a lower-case
letter or a digit, or at the last capital of a run that a lower-case letter follows, so an
acronym is one word and a number belongs to the word before it: `DRAMMenu.h` is
`DRAM_MENU_H`, `Rs232Check.h` `RS232_CHECK_H`, `EdgePin39.h` `EDGE_PIN39_H`.
`config.h` uses `HARNESS_CONFIG_H`, like the options it defines; `arduino_ide_includes.h` is
guarded too. `scripts/check.sh` rule 28 holds every header of `M1TestHarness/` to this.

A class has a comment above it that says what the screen is for, what it does to the
Model I (the bus, the refresh, what it overwrites) and how it is left.

### 1.6 Folders

| Where | What |
| --- | --- |
| `M1TestHarness/screens/` | The boot chain - `WelcomeConsole`, then `TargetConsole` (kept in `target/`), `BusCheckConsole`, `HardwareDetectionConsole` - and `MainMenu`. Three of the boot screens are main-menu entries as well. |
| `screens/<entry>/` | One folder for each other entry of the main menu: `about` (About, and Help, which is About's `HELP` mode), `advanced`, `board`, `cassette`, `diagnosis`, `dram`, `expansion` (Exp Interface), `keyboard`, `rom`, `shield`, `target`, `video`. It holds the entry's menu, the screens reached from it, a module that only they use (the signal controller, the song data), and the part of a common class that is the entry's own (`dram/DRAMSuite.cpp`, `video/VRAMSuite.cpp` and `expansion/EiRamSuite.cpp` for `RAMTestSuiteConsole`). |
| `screens/common/` | A class that the screens of several folders use or derive from: `RAMTestSuiteConsole`, `RamSingleTestMenu`, `MemoryViewerConsole`; and `QrDraw`, free functions that draw a QR symbol for Help and the board map. |
| `M1TestHarness/` | Everything that is not a screen. Most of it is headers without an Arduino dependency, which the host tests compile. |

Every `.cpp` under `screens/` is listed in `arduino_ide_includes.h`, and a `.cpp` next to the
sketch is not (`constraints.md`, section 11). Local includes are written relative to the
including file and start with `./` or `../`.

### 1.7 Formatting

The sources are formatted by `clang-format` with the repository's `.clang-format`: Google
style, 100 columns, pointers and references bound to the type (`Screen* next`). The reference
version is 19.1.7 (`pip install clang-format==19.1.7`); `scripts/check.sh` names it, compares
against it, and CI installs the version the script names and fails on a file that is not
formatted. With another version installed, or none, the rule is skipped locally - the script's
last line counts it among the skipped rules - and CI, which sets `CHECK_REQUIRE=format`, fails
instead of skipping it.

### 1.8 Host code

What runs on the host - the host tests, the board model and the simulated bench - follows the
firmware's conventions, with these differences:

- A test program is `test/test_<subject>/test_main.cpp`, in the skeleton of `test/README.md`
  ("Writing a test"); every test in it is registered with `RUN_TEST` (`scripts/check.sh`,
  rule 16).
- A helper that two test programs need lives in `test/support/`: `ModelIo.h`
  (`BasicModelIo`), `Model1Memory.h`, `DiagnosisKit.h` (the dictionaries, a part's number, a
  machine judged), `boardsim/BareCable.h`; so does a header a tool shares with its test
  (`LedgerReplay.h`). A source of the fault tables is not one of them; a helper that would
  have to change one waits for a regeneration.
- Includes name the header alone (`#include "Probes.h"`, `#include "boardsim/SimBus.h"`): the
  test build has `M1TestHarness/`, `test/support/` and `sim/` on its include path.
- A header's guard is its file name with the folder as a prefix where it is not
  `test/support/` itself: `BOARDSIM_SIM_BUS_H`, `SIM_TRACE_H`, `MODEL_IO_H`.
- In the board model and the bench, what is private ends in an underscore (`outputCount_()`,
  `file_`), the form those classes were written in; the test programs use the firmware's
  leading underscore.
- A Python tool that needs a value a header defines reads it from the header, or a test of the
  tool compares the two (`scripts/boardsim/test_parts.py`, `scripts/trace/test_compare.py`).

## 2. Text on the display

Everything the operator reads follows one vocabulary, so that the same thing has the same
name on every screen, in the log and in the documentation. `scripts/check_texts.py`
(check.sh, rule 26) holds every string of the firmware to the words of section 2.1 - none
of its "Not" column, matched whole and case-sensitively - and to 2.5's ending; "EI", key
and button, and the three dots are the writer's to get right.

### 2.1 Words

| Write | Not | Remark |
| --- | --- | --- |
| TRS-80 Model I, Model I | Model 1, MODEL 1, M1 | Identifiers such as `Model1` and `M1Shield` are the library's and stay |
| Test Harness, the harness | Testharness | |
| button | key | What the shield has: MENU, LEFT, RIGHT, UP, DOWN, SELECT |
| key | button | Only a key of the Model I's keyboard |
| main board | motherboard, keyboard unit | The board in the Model I's case |
| Expansion Interface | EI, expansion box | "EI" where a column is too narrow |
| bus connector (`J2`) | own bus connector, input connector | The Expansion Interface's connector where the Model I's cable goes, and where the harness may go |
| outward connector (`J3`) | expansion connector, pass-through connector, the one on the other side | The Expansion Interface's connector for devices behind it. The harness never goes there |
| DRAM, VRAM, ROM | Dynamic RAM, Video Memory | "video RAM" in a sentence |
| `TEST*`, `RD*`, `SYS_RES*` | TEST, Test signal, /RD | A line has the name of the schematic, with `*` for active-low. `LineList.h` holds the control lines' names (`ControlLines::name()`, `LineList::controlLineName()`); nothing else spells them |
| HIGH, LOW, Float | Active/Inactive, on/off, Hi-Z | The level on a line. The two driven levels are upper case |
| Yes, No | Enabled/Disabled | Whether hardware is fitted or was detected |
| On, Off | Active/Inactive | A switch the operator sets |
| `<` | `*`, `>` | Marks the current choice in a list. One exception: the oscilloscope's pop-up marks it with `>` before the option (section 2.4) |
| `13KB*` | | A `*` after a value: it was detected and is not one of the standard choices |

A result is one of three words, in upper case, wherever it appears:

| Word | Meaning |
| --- | --- |
| PASS | Everything that was checked is in order |
| FAIL | A fault was measured |
| INCONCLUSIVE | The check could not decide: nobody pressed RESET, a line reads LOW for a reason that can be normal |

A screen announces its result with `printVerdict()` (`Texts.h`): `=== RESULT: FAIL ===`, in
the ink of the outcome. No other line has that form.

**RESULT first.** Once a run has given the bus back, its results open with that line - under
the line that said what ran, or at the top of a page of their own. Then, where the word
alone does not say it, what it means in a line or two: the finding (`D3 is stuck LOW: check
its buffer and trace.`, the checks that could not decide, the steps that did not pass) and
what to check first. The details follow, and the prompt is last. Nothing in those first
lines points at text above them: on a panel 128 pixels high that text has gone with an
earlier page. The LED, the menu's mark and the log's `RESULT` line come before any of it, as
a page that waits would hold them too.

The result of a test's last run is shown beside the menu rows that lead to it. Four
characters are what such a row has left: PASS, FAIL, and `INC.` for INCONCLUSIVE. A run
without a result shows nothing there.

Three more words say that there is no result. SKIPPED: the check did not run (the bus was
not available). ABORTED: the run was stopped, by the operator or by the harness. DONE: the
step only drives outputs and checks nothing. A run that ends SKIPPED or ABORTED clears the
result its menu row shows, turns the LED off and ends with "Press MENU to go back." An
ABORTED run says so with `printNoVerdict()`, `=== RESULT: ABORTED ===`. A SKIPPED one shows
no RESULT line: the text that says what stopped it - the refusal of the bus, "DRAM size is
not set", "WR* is held LOW" - stands for it, so that a refusal still fits the page of a small
panel. One exception: Bus Check aborted at `TEST*` - held LOW before the harness drives it,
or not LOW when it does - has measured a fault, and keeps FAIL: its page opens with
`=== RESULT: FAIL ===` and "Bus tests aborted.", and its log line says `RESULT ABORTED`. For
a refused bus `showBusRefused()` (`BusRefusal.h`) prints the refusal and the prompt, logs the
SKIPPED line and turns the LED off; given the test's area it clears the result too (a RAM
suite clears its own at the start of a whole run). `keepOutcome()` and `keepNoOutcome()` (`globals.h`) set the LED and the
mark together. A step that is shown and not judged - ROM Detection's write check -
writes no RESULT when its bus is refused, and leaves the run's verdict, LED and mark as they
are. `test_types.h` holds the outcome type and its LED colour (`StatusLed.h`); a screen does
not invent a fourth verdict.

### 2.2 Numbers

- Hex is upper case and zero-padded: two digits for a byte, four for an address or a 16-bit
  value.
- An address or a range of addresses is written bare, because an address is never decimal:
  `4000-7FFF`, `37E0`. Any other hex value in a sentence or a label has the prefix: `0x55`.
  In a dump or a table of bytes nothing has a prefix. `printHex()` in `ConsoleStyle.h` prints
  the digits; `Print`'s own `HEX` drops leading zeros.
- A memory size is a number and its unit without a space: `16KB`.
- A text that names a duration is built from the constant that holds it, or checked against
  it with a `static_assert` (`Timing.h`).

### 2.3 Names of screens

A screen has one name. It is the label of the menu row that opens it and the title of the
screen itself. It is at most 13 characters long: titles are drawn 18 pixels to the character,
and 13 is what a 240-pixel panel shows. `scripts/check_menus.py` holds every name of
`ScreenName` to it, and every text a `setTitleF()` sets, there or through the functions it
calls. On a panel 128 pixels high or lower a menu that runs over a page adds the page to
its title, `Main Menu 2/3` (`showMenuPage()`, `MenuPages.h`), and the library's count of
the row, `7/15`, is not shown beside it (`pagedListPosition()`); a larger panel shows the
library's alone. One counter, never two. A name too long for the title's line is cut,
never its page.

A menu row that changes a setting is not a screen. Its label says what is set and its value
shows the setting. Label and value together are at most 16 characters long: a row is drawn 12
pixels to the character, and 16 is what a 240-pixel panel shows beside the selection mark. The
same holds for a row that shows the result of its test's last run (`PASS`, `FAIL`, `INC.`),
asks again (`Again?`) or could not take the bus (`No bus`). A row that cannot be set now says
why as briefly: `TEST*?` where it needs `TEST*` first, `Walk` while Walk all sets it (Signal
Gen). `scripts/check_menus.py` adds each row of every menu to the longest value it can show.
These rows are longer, and are cut on a 240-pixel panel rather than renamed - a screen's,
a song's or an algorithm's name stays whole elsewhere: Exp Interface with a result
(`Exp Inter... PASS`), HW Detection asking again, the ROM menu's ROM Detection with a
result, Cass. Tests asking again, Motor Relay without the bus, Screen Mirror asking again,
the test screens All Characters and All 1st Char without the bus, the Song Player's songs
and the DRAM, VRAM and EI Single algorithms asking again or without the bus, and Signal
Gen's Addr while its bus moves (`Sweep1 0x0100`: the pattern and the value are both needed).

| Menu | Rows |
| --- | --- |
| Main Menu | Board Rev, TESTMod, Target (settings), Bus Check, HW Detection, Diagnosis, DRAM, ROM, Cassette, Video, Keyboard, Advanced, Exp Interface, About, Shield Test, Help |
| DRAM | DRAM Size (setting), DRAM Viewer, DRAM Tests, DRAM Single |
| ROM | ROM Detection, ROM Viewer, ROM Dump |
| Cassette | Cass. Tests, Song Player, Motor Relay (setting) |
| Video | Screen Mirror, VRAM Viewer, VRAM Tests, VRAM Single, Char Mode, Char Gen, Lowercase Mod (settings), Test Screens |
| Advanced | Oscilloscope, Signal Gen |
| Exp Interface | EI Check, EI Writes, EI RAM, EI Single, EI Viewer, Port Scan |

A name used in more than one place - a row and a title - is stored once, as a function of
`ScreenName` in `Texts.h`. The tests whose results the ledger keeps (nine) take theirs from
its table (`LedgerLog.h`), so that a ledger line (`Ledger: next ROM Detection`) names a test
as its menu row does. `scripts/check_menus.py` reads both, and holds the table above to the
bench's menus (`sim/scenarios/menus.txt`), which it holds to the firmware.

The keyboard test has two views and its title names the one that is shown: Keyboard, Key
Matrix; its Done page is `Keys: Done`, either view without the bus `Keys: No bus`, its
hands-off watch `Keys: Watch`, and what the watch found `Watch: closed` or `Watch: none`
until the view or the page changes. The
oscilloscope has pages, and a plot that can be held; its title says which page is shown and
whether the plot runs: `Scope 2/6`, `Hold 2/6`. The screen mirror is
`Mirror: Hold` while its picture is held, and `Mirror: Stale` while the bus is refused for
the next read of it. On a panel without a footer (128 pixels high or lower), a run that MENU
held stops - a RAM suite, Cass. Tests, ROM Dump, a song - is titled `Hold M:Stop`, the
footer's hint, from the moment it has the bus until it gives it back (`cueInTitle()`,
`Texts.h`): its introduction, which said so, is cleared as the run begins. A title is set
when what it says changes, never per frame: setting one copies it to the heap.

A screen that draws its own content takes its sizes from the content area, not from the
panel it was written on: the functions that do this are in headers without an Arduino
dependency (`KeyGeometry.h`, `ScopeLayout.h`), with host tests for every supported
display. Where colour alone tells two states apart, a monochrome panel gets a shape for
each instead. In a sentence a screen may have its full name - the Signal Generator, hardware
detection - but a text that sends the operator somewhere quotes the label: "Set DRAM > DRAM
Size".

### 2.4 Footer

The footer says what the buttons do on this screen, now. It is drawn 6 pixels to the
character and divides the width evenly between its hints.

- A hint is `<button>:<verb>`: `M:Back`, `RT:Reset`, `UP/DN:Page`.
- Buttons are `M`, `LT`, `RT`, `UP`, `DN` and `SEL`. `UP/DN` is either of the two, `LT+RT`
  is both together, `DIR` stands for the four direction buttons where they move something
  the way they point, and `Any` for any button.
- A display that follows the Model I can be held: `Hold` stops it where it is, and what
  takes it up again is `Run` for the oscilloscope's plot and `Live` for the screen mirror.
  While it is held, its title says so: `Hold 2/6`, `Mirror: Hold`.
- `M:Back` comes first on every screen that MENU leaves, and "Back" is the only word for it.
  Where every button leaves, the hint is `Any:Back`. One exception: the welcome screen's
  `M:Main menu`, where MENU skips the start and nothing lies behind the screen.
- At most four hints. With four, a hint is at most 8 characters long; with three, 10; with
  two, 13: what a 240-pixel panel, the narrowest with a footer, spreads evenly. A fifth is
  shown only where the panel is at least 320 pixels wide; the button does the same on a
  narrower one (a viewer's `SEL:+1KB`). A footer that may show a fifth, or whose hints are
  chosen at run time, shows them through `Notices::hintsShown()` (`Notices.h`), which counts
  them so. The held-line question's `RT:Again?` is 9 characters: while it waits, its footer
  has three hints at most.
  `scripts/check_menus.py` (check.sh rule 17) holds every footer of the firmware to these
  limits.
- A hint is never stale. When a button stops doing what the footer says - a run has ended,
  a view was switched - the footer changes with it.

The oscilloscope's footer is the one that is not hints: it is a bar of soft keys, as on an
oscilloscope (`ScopeBar.h`). Each cell is a label and a value in at most 11 characters
(`Addr Multi1`, `AStep 100ms`, `Walk Off`; `scripts/check_menus.py` holds them to it), the
highlighted one inverted, a greyed one dim; `<` and `>`
mark that there are more. `LT` and `RT` walk along it and `SEL` acts on the highlighted
cell or opens its pop-up, a framed list of the cell's options above the bar, with the
current one marked `>`. On a panel without a footer the bar is shown on demand, in the band
the library's notifications use, and goes 5 seconds after the last button press. A
notification keeps the band on every panel until it goes, and the bar is drawn again then
(`ScopeBar::drawnNow()`).

`Hint::back()` and the footer of a menu, `setMenuFooter()`, are in `Texts.h`. On a panel 128
pixels high or lower the library draws no footer; its paging prompt, notifications and dialogs
stand in a band at the bottom of the content area. A menu sends its notifications there too,
and so do the keyboard tester and the oscilloscope: the band covers a row, keys or the bar,
which they draw again when it goes (`notifyOnEveryPanel()`). A console and the Screen Mirror
do not, because the band would hide a line of text (`notifyIfShown()`); the screen says the
same in its own text. `Notices.h` decides which. A notification holds at most 19 characters,
whole on every panel (`fitsNotification()`), and goes after a few seconds: a screen must be
usable without a footer and without notifications.

### 2.5 Prompts and messages

- A prompt names the buttons that are accepted and where they lead: "Press any button for
  the main menu". It is not "to continue" when the next screen takes the bus. A screen that
  only MENU leaves ends with "Press MENU to go back.", because the smallest panels have no
  footer to say so.
- A prompt is drawn in `Ink::PROMPT` (`printPrompt()`, `Texts.h`): the one that starts a run
  and the one that leads away at its end alike, and a page's line of buttons ("RIGHT: the
  next test. LEFT: clear the ledger. MENU: back."). Never in the green of a PASS or the
  yellow of a warning: a prompt under a FAIL is not green. A hue is used directly only where
  a colour identifies something (`ConsoleStyle.h`).
- A message about a failure says what was measured, and then what to check - the cheapest
  cause first, which is nearly always "Is the Model I on, and the connector seated?". It
  does not name a cause the check cannot tell from others.
- A step in progress ends in three dots and is completed on the same line: `Reading
  ROMs... done`. Nothing else ends in dots, and nothing ends in an exclamation mark. Where
  the label and the step's longest result do not fit the line, the step has a short label
  that leaves its word room on 21 columns, `Data bus... done`, and a detail in brackets
  that does not fit after the word goes on the next line, indented: `Taking bus... OK` over
  `(pin LOW)` (`printStep()`, `Texts.h`).
- A sentence is given to `printWrapped()` (`Texts.h`) whole. It breaks the text between
  words for the width of the display: the panels show from 21 to 79 characters to the line,
  and the console itself breaks at the character. A word longer than the line - a link -
  ends it after its last `/` or `-` that fits (`TextWrap.h`). A sentence put together from
  parts - a name, a number - is a `Sentence` (`Sentence.h`): its parts are read where they
  are, and nothing is copied. A text printed with `println()` is one
  that fits 21 characters, or a line built from parts - a label and a value - that is as
  short as it can be. A label and its value go through `printLabelled()`: on one line where
  the two fit, else the value on the next line, indented 2 - `Quick probes:` over
  `28 passed` on 21 columns - so that neither breaks inside a word or a number.
- Where even the wrapped text is too much for a panel 128 pixels high - five lines, six when
  the console auto-clears (`Paging::pageLines()`) - the screen has a short one for it
  (`isSmallDisplay()`), as the welcome screen does. A longer page waits for a button, and the
  press meant for the screen only turns the page.
- A heading inside the content does not repeat the title above it.
- Every text is ASCII and is stored in flash (`F()`, `PROGMEM`). A text that only the
  harness prints is packed, `TX("...")`, and printed with `printText()`, `printLine()`,
  `printWrapped()` and the others of `Texts.h` (`PackedText.h`, CONTRIBUTING). A phrase
  that several screens show exists once: `Text::powerCycleNotice()`, `busRefusedText()`
  and the texts in `Texts.h`.

## 3. The serial log

The log is the record that outlasts the screen: what the harness was, what it was set to,
what every test found. It is written at 115200 baud through `Globals.logger`.

### 3.1 Lines

Every line starts with the area it comes from:

```text
<Tag>: <what happened> [key=value ...]
```

| Tag | Area |
| --- | --- |
| `Boot` | Start-up: version, build, the library's version and commit, a start without a reset, display, the joystick found or not, free RAM |
| `Config` | A setting that changed, and the caution shown before one changes (Board Rev's first press on Rev A); the settings kept in EEPROM - applied at the start, found invalid, stored again (1.8.0) |
| `Target` | What is on the cable: the signs heard, the questions asked, what is proposed |
| `Bus` | Taking and releasing the Model I's bus; the takeover canary |
| `Diag` | The bus check |
| `Detect` | Hardware detection |
| `Ledger` | The parts ledger: what each test recorded, and the block that Diagnosis and the report write |
| `Swap` | A swap of two chips: offered, entered, dropped |
| `RunAll` | Diagnosis's run of all tests (1.8.0): started, refused, stopped and why, done; offered after a reset, continued, forgotten |
| `DRAM`, `VRAM` | The RAM tests and viewers |
| `EI`, `EI Writes`, `EI RAM` | EI Check; the checks that write to the interface's latches; the RAM tests and the viewer on the interface's memory. `EI Writes` and `EI RAM` are the two tags with a space |
| `ROM` | ROM detection, viewer and dump |
| `Video` | The video menu, the mirror, the test screens |
| `Keyboard` | The keyboard test |
| `Cassette` | The cassette menu, songs, the cassette tests |
| `SigGen`, `Scope` | The signal generator and the oscilloscope |
| `Report` | The system report that About sends, and `r` on the serial port |
| `Serial` | The serial port's commands: the list (`?`), and `r` answered busy outside a menu or with the bus held |
| `Shield` | The shield test: which buttons were seen |
| `UI` | The harness itself: a screen that could not be created |

The tag is written out in the format string. The library's own lines carry its tags, with
the screen's title in brackets where a screen writes it, and then the function that writes
the line: `M1Shield: loop(): opening screen 'Main Menu'`, `MenuScreen[Main Menu]:
actionTaken(): item 12 'About' activated`, `Model1: begin(): ...`. Some of them are at the
library's debug level (section 3.2). `scripts/check_log.py` (check.sh, rule 20) holds the
firmware's lines to this table, to the verdict words below and their levels (section 3.2)
and to the length of section 3.3 - every format, whether it is written at the call, chosen
there with `?:`, given to a name in the function, or handed on by a function of the
harness's own - and the scenarios to the lines: a verdict is expected with its level
(`"[ERR ] DRAM: RESULT FAIL"`), and an expected, counted or refused text has to be one a
format of the firmware can print, or one put together at run time that the script names.
The simulated bench holds every scenario's whole log to the length and to one `RESULT` for
each `START` ([simulated-bench.md](simulated-bench.md), "The log's own rules").

A test writes three kinds of line, and the third exactly once per run:

```text
DRAM: START range=4000-7FFF tested=FF passes=19 board=Rev G soak=No
DRAM: March C- errors=12 first=4A31 exp=FF bits=08
DRAM: RESULT FAIL errors=12 first=4A31 exp=FF bits=08 failedPasses=1 ms=184220
```

`RESULT` is followed by one of PASS, FAIL, INCONCLUSIVE, SKIPPED or ABORTED (section 2.1),
so that `grep RESULT` over a captured log lists every verdict. A FAIL of a test that takes
the bus says what the screen says, in the same words and from the same variable. A `START`
carries what the run's results depend on - where it was started from, the target, the board,
the range - and a `RESULT` what decided its verdict: `Diag: RESULT ... stuck= release= reset=`,
`ROM: RESULT INCONCLUSIVE ..., ROM canary`, and before an inconclusive `Detect: RESULT` the line
`Detect: inconclusive: lowerCaseProbe= dramScan= canary=`, each part's own verdict.

A run that cannot begin writes `RESULT SKIPPED` and no `START`: a setting is missing or
refused (`DRAM: RESULT SKIPPED DRAM size is not set`, a test range that must not be
written), the target must not be driven (Bus Check on an interface's outward connector), or
the bus is refused before the run is offered (EI RAM's introduction). A run that has begun
has written its `START`; refused the bus then, it ends with `RESULT SKIPPED bus not
available`. So a `RESULT SKIPPED` may stand alone, and any other `RESULT` follows a `START`.
Bus Check's wait for RESET again (RIGHT after a reset step nobody answered, run from a menu,
1.8.0) is a run of its own: `Diag: START reset again`, the step's `Diag: reset PASS` line,
and a `Diag: RESULT` from it and from what the run's other checks found.

Five runs are written otherwise:

- Target ends with `Target: RESULT proposed=Model I`: what it proposes, which the operator
  then takes or changes. It is the one `RESULT` without a verdict.
- The keyboard test writes `Keyboard: START` when it opens, and then what it saw. It writes
  its `RESULT` - PASS or FAIL, with `passedRows=` and the other masks - only when its Done
  page records, once a session; a session left without recording has a `START` and no
  `RESULT`. Where the ROM canary did not agree as it took the bus, the `RESULT` is
  `INCONCLUSIVE ..., ROM canary`, followed by `Keyboard: not kept for the ledger (ROM
  canary)` (1.8.0). Its hands-off watch (LEFT, 1.8.0) writes no `START` or `RESULT` of its
  own: `Keyboard: watch begins, hands off for 60 s`, a warning `Keyboard: WATCH key Q closed
  at 12 s` for each key that goes down during it, and at its end `Keyboard: watch 60 s, 2
  keys closed by themselves` - the time it ran, a warning when a key closed - with the keys
  a row at a time, as the test's other lists: `Keyboard: closed by itself, row 2 (3804): Q`.
- The port scan (Exp Interface > Port Scan, 1.8.0) writes `EI: START ports=00-FF
  target=Model I`, then `EI: port scan driven=4: E8=AF/F1 EA=47/F8 EB=55/FF FF=7F/C0` - each
  port where a line is driven, its value with the pull-ups on and its driven lines; past
  seven ports a second line of the same form, fourteen ports named at most while `driven=`
  counts them all - and `EI: RESULT INCONCLUSIVE port scan, not judged` (`, ROM canary`
  where the canary did not agree): it shows the ports and judges none, and keeps no mark or
  report line.
- HW Detection's soak (SELECT after a run whose quick probes the ledger kept, 1.8.0) writes no
  `START` or `RESULT` of its own - it judges nothing new, and the run's verdict stands: `Detect:
  SOAK lap 12, 1 failing` each time a probe fails for the first time in it, the number of
  probes failed so far; at its end `Detect: SOAK laps=4210 failing=DRAM 4000 bit 3` - the
  first that failed and how many more (`+2`), `-` for none - and the ledger's one or two
  lines, the probes that passed and those that failed, never one a lap.
- Shield Test writes what it saw when it closes, `Shield: buttons seen=6 of 6`, and of the
  joystick `Shield: joystick seen=3 of 9, not seen: left down up-left ...` (its eight
  directions and its button; a warning while one is not seen; `not seen: all` for none) or
  `Shield: joystick none at power-on` (1.8.0), and no `START` and no `RESULT`: it tests the
  harness, not the Model I.

A setting is logged where it is stored, once, and only when it changes:

```text
Config: DRAM size 16KB -> 48KB
```

The three kept in EEPROM (1.8.0) - Board Rev, the DRAM size chosen, TESTMod - are applied at
the start through the same setters, after `Config: stored settings applied`, so each that
differs from the default has its line; a block that does not check out is `[WARN] Config:
stored settings invalid (crc), not used` (`magic`, `version`, `field`). What the tests found
is kept beside them, and checked at the start: `Config: stored results invalid (tables), not
used` where the generated tables have changed since (`magic`, `version`, `crc` as well).
Writing either is one line, `Config: EEPROM written, 2 bytes` - the cells written, only those
that changed - and none where no byte changed. Diagnosis's offer of the stored results
(1.8.0) logs `Ledger: stored results offered` as it asks, and the answer, `Ledger: stored
results kept` or `Ledger: stored results forgotten`, before the ledger that follows. A run
of all tests is kept in the same way, and found invalid as they are (`Config: stored run
invalid (crc), not used`).

Diagnosis's run of all tests (1.8.0) writes `RunAll: started` at SELECT, or `[WARN] RunAll:
refused, TESTMod is not Yes`; then the tests' own lines, each `START` and `RESULT` in the
ledger's order, with Diagnosis's ledger between them; and at its end one line, `[WARN]
RunAll: stopped at DRAM Tests (fail)` - the test and why: `fail`, `menu`, `operator`,
`held` (after the gate's own `Bus: A12 was found held, press again to drive it`) or
`again` - or `RunAll: done`. After a reset that cut it short, `RunAll: offered` as Diagnosis
asks, and `RunAll: continued` or `RunAll: forgotten`.

Four things are written on request, as text to attach to a support request. These are
from the simulated bench, firmware 1.8.0: the report and the ledger from
`ram-ledger-report.scn` - a Rev G with one DRAM output stuck, Board Rev set, and ROM
Detection run on the bench's ROM, which is not a set the library knows - the dump from
`video-all-characters-32.scn` and the snapshot from `scope-bar.scn`. `...` stands for lines
left out. The build, the library's commit (`unknown` where the build was not given it) and
the memory figures differ from build to build:

```text
[INFO] Report: BEGIN
[INFO] Report: firmware=1.8.0 build=33a1345 library=2.2.1
[INFO] Report: path=PlatformIO libraryId=unknown
[INFO] Report: display=ST7796S 480x320 480x320 refresh=OCR2A:200 joystick=0
[INFO] Report: target=Model I board=Rev G lowerCase=No dramSize=16KB assumed dramDetected=0KB
[INFO] Report: charGen=not written charMode=not written
[INFO] Report: runAll=idle testMod=Unknown
[INFO] Report: held address=0000 data=00 control=0000 dramChosen=No
[INFO] Report: crosstalk=none
[INFO] Report: picture=- fits=Rev G
[INFO] Report: busCheck=INCONCLUSIVE detection=INCONCLUSIVE dram=none vram=none
[INFO] Report: rom=INCONCLUSIVE eiCheck=none eiRam=none
[INFO] Report: romSet=-
[INFO] Report: keyboard=none eiWrites=none
[INFO] Report: cassette=none
[INFO] Report: takeovers=3 refused=0 raw=1 canaryUnstable=0 canaryChanged=0 retries=0
[INFO] Report: freeRam=4387 minFree=2464 uptime=69s startedWithoutReset=No
[INFO] Ledger: BEGIN board=Rev G passed=95 failed=1 ran=no target=Model I
...
[INFO] Ledger: END
[INFO] Report: END

[INFO] Ledger: BEGIN board=Rev G passed=95 failed=1 ran=no target=Model I
[INFO] Ledger: evidence target=2 board=4 ran=0 picture=0 results=13 areas=13 bridges=0 passed=FFFFFFFFFFFFFFFF8FFFF70000FF070000000000 failed=0000000000000000000008000000000000000000
[INFO] Ledger: suspect=4 undecided=0 untested=0 partly=11 good=110 seen=0 eye=0 unreached=31
[INFO] Ledger: swap Z19 with Z18 (4116)
[ERR ] Ledger: suspect Z19 4116 explains "DRAM 4000 bit 3" alone=1
[ERR ] Ledger: suspect Z33 2364_20L explains "DRAM 4000 bit 3" alone=1
[ERR ] Ledger: suspect Z34 2332_20L_21L explains "DRAM 4000 bit 3" alone=1
[ERR ] Ledger: suspect Z68 74LS367 explains "DRAM 4000 bit 3" alone=1
[INFO] Ledger: next ROM Detection decides=7
[INFO] Ledger: then DRAM Tests
[INFO] Ledger: PARTLY TESTED: Z3 Z21 Z36 Z52 Z67 Z73-74 kb.Z1-4
[INFO] Ledger: TESTED GOOD: J4 R50-51 R58 Z7 Z13-18 Z20 Z22 Z24-25 Z27-28 Z30-31 Z35 Z37-39
[INFO] Ledger: TESTED GOOD: Z42-49 Z51 Z53-55 Z59-64 Z71-72 Z75-76 kb.SW1-65
[INFO] Ledger: OUT OF REACH: Q1-6 Y1 Z1-2 Z4-6 Z8-12 Z23 Z26 Z29 Z32 Z40-41 Z50 Z56-58
[INFO] Ledger: OUT OF REACH: Z65-66 Z69-70
[INFO] Ledger: map https://retrostack.github.io/h/?v=1&b=g&p=J4.Q1-6.R50-51.R58.Y1.Z1-76&s=n__8k_7_8__8kkgjnk8nk4Eck_kkkk8ck_8kkn7H8jcn
[INFO] Ledger: map https://retrostack.github.io/h/?v=1&b=k&p=SW1-65.Z1-4&s=kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkjbf
[INFO] Ledger: END

[INFO] VRAM: DUMP BEGIN range=3C00-3FFF
3C00: 40 40 41 41 42 42 43 43 44 44 45 45 46 46 47 47
...
[INFO] VRAM: DUMP END bytes=1024 checksum=BE00

[INFO] Scope: snapshot addr=FFFF data=FF low=MUX
[INFO] Scope: snapshot out addr=0000 data=00 ctrl=-
```

- **The report** (About, RIGHT; and since 1.8.0 `r` typed on the serial port, from a menu
  with the bus let go - `Serial: busy, ...` otherwise, and `?` lists the commands): the firmware, how it was built, the display, what is set,
  what the session learnt, and what each test said when it last ran - `none` where it has
  not, `skipped` where its last run could not begin and `aborted` where MENU stopped it
  (1.8.0; both read `none` before, as the menus' marks still do) - and the ledger. Bus Check aborted at `TEST*` says `FAIL` there, beside its
  `Diag: RESULT ABORTED` line: it has measured a fault (section 2.1). The two tests the
  operator takes part in, Keyboard and EI Writes, have a line of their own (1.6.0), and the
  cassette tests one more, `Report: cassette=` (in every build since 1.7.0). The other seven
  are two lines since 1.8.0, `busCheck=` to `vram=` and `rom=` to `eiRam=`, so that each
  stays within 100 characters with every word `INCONCLUSIVE`: one line before. Since 1.8.0
  `Report: takeovers=` counts the session's rolls of the dice from start-up - clearing the
  ledger keeps them: the takeovers through a `BusScope` that got the bus, those `refused`,
  the `raw` ones of Bus Check and Signal Gen, which assert `TEST*` themselves, the ROM
  canary's distrusting verdicts, and the takeovers given back and taken again because of
  them, `retries=` ([bus-acquisition.md](architecture/bus-acquisition.md#accounting)). A
  result that needed a retry says so there, and in the log before it, `Bus: canary retry 1
  (DRAM Tests)`. What the session learnt, also since 1.8.0: `Report: held` - the lines the
  last Bus Check found held, as masks (bit n for line n, the control lines in the order of
  `ControlLine`; above them in `control=` three flags of `HeldLines.h`: 8000 a Rev A's own
  pattern seen, 4000 `WR*` held LOW, 2000 a takeover has said it drove one) - and
  `dramChosen=`, the size set by hand, which HW Detection then leaves alone; `Report:
  runAll=` - where Diagnosis's run of all tests is, `idle`, `running`, `done` or
  `stopped-` and why (`stopped-fail`) - and `testMod=`, what the operator says of the TESTMod
  fix in the main menu, `Unknown`, `No` or `Yes`, which a run needs; `Report:
  crosstalk=` - the pairs of lines the last Bus Check found following each other, the first
  two by their lines and `+N` for the others (`D3 D4, A5 WR* +1`), `none`, or `not run` where
  its crosstalk check did not run; `Report:
  picture=` - the operator's answer on Test Screens, `right`, `wrong` or `-` - and `fits=`,
  the boards that fit what HW Detection saw (`RevisionHints.h`), `none fits`, or `not run`;
  and `Report: romSet=`, the ROM set the last ROM or HW Detection recognised, `-` for none;
  and at the end of `Report: freeRam=`, `startedWithoutReset=` - `Yes` where the firmware
  started again without a reset, a jump to address 0, which `Boot: started without a reset`
  said as it started (with `, the bus was held` where the refresh was running).
  A value that can hold spaces is the last on its line.
- **The ledger** (Diagnosis, and in the report): the Diagnosis screen in words, between
  `Ledger: BEGIN` and `Ledger: END`. The `Ledger: evidence` lines after `BEGIN` are what it is
  computed from - the probes passed and failed as 156 bits each (128 before 1.6.0), which
  tests have run (`results=` and `areas=`, a bit each of the nine areas: two hexadecimal
  digits, three once EI Writes has a bit), `bridges=`, the pairs of lines the last Bus Check
  found following each other (1.8.0; a `Ledger: bridged D3 D4` line names the first two, at
  warning level: said, not judged), `picture=` - the answer on Test Screens, 0 none, 1 right,
  2 wrong (2 since 1.8.0) - and a swap - so that
  `scripts/diagnosis/replay.cpp` can compute it again; they and the `map` lines at the end are
  two of the three kinds of line longer than 100 characters (section 3.3). Then the counts of
  each state, a swap offered or being judged - after one the fault went with, `Ledger:
  cleared by swap Z33 Z34 Z68`: the suspects that did not move and explain only what passed
  before it, no longer told as suspects though the counts still have them (1.8.0) - the
  suspects with what each explains, the failures no part
  explains or that come and go, `next` - the test that would decide most - and, where that
  test does not stand, `then`: the suite the screen offers, or `nothing`. The parts follow,
  state by state; where the picture was judged wrong, `Ledger: picture wrong, look at Q1-2
  Z5-6 ...`, the video chain's parts (1.8.0); and last a `Ledger: map <link>` line for each board of the table: the board
  on RetroStack's site with every part coloured by its state (`MapLink.h` has the format;
  about 120 characters). After `END`, where HW Detection found memory above 16K and Target
  says no interface, `Ledger: table assumes no interface, 48KB answered` at warning level:
  the table of a main board alone judged it (1.8.0, as HW Detection's `Detect: memory above
  16K, Target says no interface`); a replay does not read it.
- **A dump** (RIGHT in a viewer, and ROM > ROM Dump): the lines between `DUMP BEGIN` and
  `DUMP END` are the bytes, sixteen to the line behind their address, without a tag, so
  that a program can turn them back into the bytes. `checksum` is their sum. A dump that was
  stopped ends with `DUMP ABORTED`; one that could not start writes `DUMP SKIPPED` and why
  (`bus not available`, `DRAM size is not set`) in their place. `scripts/dump/dump2bin.py`
  (1.8.0) is that program: it holds each dump to its addresses, `bytes=` and `checksum=`,
  writes it to a `.bin` file, and compares it with a known image.
- **A snapshot** (Log in the oscilloscope's bar): the address, the data byte, and the control
  lines that read LOW, by name. Every control line that is not named reads HIGH; `low=-`
  when none is LOW. With all twelve LOW the line is 103 characters long, the third kind of
  line longer than 100: the names are what the line is for, and they are not cut. A second
  line (1.8.0), `Scope: snapshot out addr=FFFF data=00 ctrl=TEST*`, says which lines the
  harness drives - masks of the address and data lines that are outputs, and the control
  lines that are, by name, `ctrl=-` for none - as the library has them set (its own
  per-pin direction accessors, `Model1LowLevel.h`). It stays within 100 characters: the ten
  control lines the harness can drive fit, and `SYS_RES*` and `INT_ACK*` are never outputs
  here.

A value in a field is decimal, except an address, a byte or a mask, which are bare hex as in
section 2.2 (`range=`, `first=`, `exp=`, `bits=`, `tested=`, `stuckHigh=`, a checksum). A
mask has the digits its lines need: one for up to four lines (EI Writes' `drives=F` and the
printer's `bits=F`, EI Check's `answered=7`), two for eight, three for the twelve control
lines (`control=` of Bus Check's crosstalk line, beside `data=` in two and `address=` in
four); the ledger's `results=` and `areas=` have two, three once their ninth bit is set. Bus
Check's stuck masks are the exception: the three buses share one format,
`Diag: %S stuckHigh=%04X stuckLow=%04X`, so the data bus's masks have four digits too, as
have those read on a Rev A (`high=`, `low=`) and under the pack (`stuckHigh=`; `gaveWay=`
has two). The unit is part of the key or of the value: `ms=184220`, `dramSize=16KB`. A key
holds one value everywhere: `dramSize=` is the size that is set (`assumed` after it where
detection set it to other than what answered: the fallback where nothing answered, or the
16K bank a faulty chip or a repeat ended the scan in), `dramDetected=` what answered, and
`dram=` the DRAM test's verdict. In the example, `first` is where the first wrong byte was
read, `exp` what it should have been and `bits` a 1 for every bit that was wrong.

### 3.2 Levels

| Level | For |
| --- | --- |
| `errF` | A fault was found, or the harness could not do what was asked: the bus was not available, a screen could not be created |
| `warnF` | Something the reader should not miss, short of a fault: an inconclusive result, a timeout, an assumed value, a caution shown to the operator |
| `infoF` | The run of things: start-up, a test's START and its PASS, a changed setting |
| `LOG_DEBUG` | Detail per event, wanted only while something is being investigated. Written in every build (since 1.7.0) |

In the log each line starts with its level: `[ERR ]`, `[WARN]`, `[INFO]` and `[DBUG]`. The
harness writes four kinds of `[DBUG]` line (the DRAM menu opened, a key let go, a page of
the oscilloscope turned, a page of a memory viewer shown); the library writes its own, and the logger lets them through: where it takes and releases the bus (`Model1:
activateTestSignal(): taking the bus`, `deactivateTestSignal(): bus released`, logged outside
the bus's timing), where a menu row is activated, which the simulated bench follows the menus
by, and a few more.

A `RESULT` line that names its verdict is written at the verdict's level, as
`logByOutcome()` writes it: `PASS` at `infoF`, `INCONCLUSIVE` at `warnF`, `FAIL` at `errF`.
`SKIPPED` is at `errF` - the harness could not do what was asked - and `ABORTED` at `warnF`
where the operator stopped the run, at `errF` where a fault stopped it (Bus Check at
`TEST*`). Never at the debug level.

### 3.3 What a line costs

The library (2.2.1) formats a line once, into a buffer of 255 bytes on the stack
(`ILogger::LOG_MESSAGE_SIZE`): a call with an `F()` format needs about 330 bytes of stack
while it runs, and an interrupt that comes then about 20 more (measured on the simulated
bench, 1.8.0). What is longer than 254 characters is cut off. Heap and stack share the few
kilobytes that the static data leaves of the 8 KB. So:

- Only `logInfo()`, `logWarn()`, `logErr()` and `logByOutcome()` with a `TX()` format
  (`Log.h`), or the `...F` calls with an `F()` format - where the format is chosen at
  run time, or a debug line. Never `info(String)`. A packed format is formatted into one
  line of the library's size, a conversion at a time: about 370 bytes, some 40 more than an
  `F()` one, and no copy of the format beside it. An argument for `%S` stays `F()`; the
  packed calls refuse a `TX()` there.
- A line is at most 100 characters long, its level not counted. Three kinds are longer,
  each for what it holds (section 3.1): the ledger's evidence lines and its `map` lines, and
  an oscilloscope snapshot with every control line LOW.
- A line is written from a method of the screen, not from a helper deep inside a test loop,
  and never once per byte, cell or sample. A test keeps what it found in a variable and logs
  it when the pass is over.
- A line takes up to 9 ms to send. Where the harness holds the bus without refreshing DRAM -
  the bus check, the song player - nothing is logged until the bus has been given back. The
  RAM tests hold it with refresh running and log one line as each pass ends, so that a run
  of many minutes can be followed. The signal generator is the exception: the operator holds
  `TEST*` for as long as they like, the memory is lost from the first moment, and its lines
  record what was driven while it is driven.
- A line describes what has happened, after the hardware was touched. It does not announce
  what is about to be tried.

Format arguments on the AVR:

| Value | Write |
| --- | --- |
| `uint8_t`, `uint16_t` | `%u`; hex `%02X`, `%04X` |
| `int8_t`, `int16_t` | `%d` |
| `uint32_t`, `unsigned long` | `%lu`, `%lX` |
| A text in flash (`F()`, `PROGMEM`) | `%S`, upper case |
| A text in RAM | `%s`, lower case |
| `bool` | A flag in a `key=value` field: `%u`, 0 or 1 (`joystick=0`, `plug=1`). A setting, or a word in a sentence: `%S` with `Text::yesNo()` - Yes, No - or `Text::onOff()` - On, Off (`lowerCase=Yes`, `soak=No`, `Cassette: motor relay On`); Diag's crosstalk `more=` is one too. `Ledger: BEGIN`'s `ran=no` and `picture=yes` are the one lower-case form, kept for the reports that have it and their replay |
| `float`, 64-bit | Not available. Split a 64-bit value into two `%lX` |

`%d` for a `uint16_t` prints a negative number from 32768 on. Nothing checks a format against
its arguments when the format is in flash, so a wrong letter compiles.
