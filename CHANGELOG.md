# Changelog

Newest entry first. Versions follow `major.minor.revision`: revision for additions and
non-breaking changes, minor for breaking changes, major for rewrites.

## 1.8.0 - 17 December 2026 - Codebase sweep: one action per press, verdicts that hold, small panels that fit, unfinished features built

A third sweep of the whole codebase - 37 finders over twelve subjects, a verifier for each,
a critic, an independent pass and an adversarial review - found 517 things to do. This
release does them in ten phases: the instruments that test the firmware first, then what
could harm a machine or send a repair the wrong way, the other bugs, the log lines and
messages, a cleanup that changes nothing visible, the screens, the features that were half
built, the fault tables, CI and releases, and the documents. Some buttons mean something
new, which makes it a minor version. The largest image is 245,821 B of the 248,000 B
budget (Footprint, below).

**Read before installing:**

- **None of it has run on a machine yet**, as for 1.7.0: builds, host tests and the
  simulated bench. A run on yours, healthy or not, is what the issue form "I ran it on a
  machine" asks for (README, its status).
- **Your library copy has to be the library's tag 2.2.1, commit `7551221`** (README,
  "Building with the Arduino IDE"), whose archive README links. Both are on the library's
  GitHub repository, the tag since 19 December.
- **Help's QR code and the board map's links lead to a page that does not exist.** 1.6.0
  said those pages would go live when RetroStack's site was next deployed; they are written
  now, on the site's `main`, but not deployed yet (TODO.md, "Repository set-up"). Until then
  the user guide is read on GitHub ([troubleshooting](docs/troubleshooting.md)).
- **Newer display libraries and AVR core.** Building it yourself, install Adafruit GFX
  Library 2.0.1 - a new major version - with the panel's driver at its new version, and the
  "Arduino AVR Boards" 1.8.8 (README). No panel has shown a picture drawn with them yet.
- **Bus Check's verdict on a Japanese (TEC) board changes.** With Board Rev set to a TEC
  board, the data lines its pull-up pack holds high are no longer a FAIL; the start, which
  runs with Board Rev Unknown, still FAILs them and now says why. Set Board Rev, then run
  Bus Check again (Verdicts, below).
- **Other verdicts change** (Verdicts, below): one RAM algorithm no longer settles a swap -
  the ledger waits for the whole suite; Address Uniqueness sees `A6` in video RAM; DRAM
  that repeats a lower block is an address fault, `Detect: DRAM at 6000 repeats 4000`, not
  wrong bits of a chip; setting Board Rev to the other family, or Lowercase Mod, drops from
  the ledger what is no fact of the new setting (`Ledger: dropped probes=`), and Diagnosis
  can say "Nothing answers." with Lowercase Mod set; a keyboard row or column a key of
  which went down is not recorded dead, and where the ROM canary did not agree the
  Done page records INCONCLUSIVE and the ledger takes nothing; a takeover the canary
  rejects is tried again, up to twice, before anything is written (`Bus: canary retry`).
- **A held button acts once.** Held down, a direction still moves through a list, a page or
  a view, but a setting, a write, a song or a report happens once a press, and a question
  that asks for a second press needs a second press. A held RIGHT no longer steps through
  Signal Gen's options: press it for each (What could harm a machine, below).
- **Signal Gen asks again on a Rev A** - set in Board Rev, or recognised by the Bus Check -
  before it drives `RAS*` or `CAS*` LOW or `MUX` HIGH, from its menu and from the
  oscilloscope's bar (What could harm a machine, below).
- **More screens ask again while Bus Check has found a line held**: a row of DRAM, VRAM or
  EI Single, Diagnosis's RIGHT, Screen Mirror, a viewer's dump, ROM Dump, Cass. Tests and
  each song. The first press names the line; a second within three seconds goes ahead.
- **EI Check and EI Writes refuse while `WR*` is held LOW**, found so by the last Bus Check
  or read back LOW once the bus is held: a read at `37E0-37FF` is a write there then. The
  screen says "WR* is held LOW", the log `RESULT SKIPPED` (What could harm a machine,
  below).
- **Cass. Tests start on RIGHT**, as the RAM suites do, where any button but MENU started
  them (Screens and messages, below).
- **LEFT steps back in Signal Gen**: it takes the option before, where it took the next one
  as RIGHT does - stepping back one pattern put every pattern in between on the bus. RIGHT
  and SELECT take the next, as before (Screens and messages, below).
- **Test Screens take the answer on two rows, Looks right and Looks wrong**, where one row,
  "Looks right?", took Yes at the first press and No only after a Yes: an operator who
  pressed it about a garbled picture put the video chain into the ledger as seen by eye.
  `<` marks the answer given; selecting it again changes nothing (Screens and messages,
  below).
- **The memory viewers jump a KB**: SELECT to the next 1 KB boundary, LEFT to the one
  before, where both did nothing (Screens and messages, below).
- **The report's results are two lines, and it has more lines and two more words**:
  `Report: busCheck= detection= dram= vram=` and `Report: rom= eiCheck= eiRam=`, where the
  results were one line; `Report: held address= data= control= dramChosen=`, `Report:
  crosstalk=` and `Report: picture= fits=` after `Report: charGen=`, `Report: romSet=` after
  `Report: rom=`, and `Report: takeovers= refused= raw= canaryUnstable= canaryChanged=
  retries=` before `Report: freeRam=`, and `startedWithoutReset=` at the end of that line; a
  test whose last run could not begin or was stopped reads `skipped` or `aborted` there,
  where it read `none`. A program that reads the report by the order of its lines, or takes
  `none` for "not run", reads them too (Report and log format, below).
- **Log lines a program may read differently** (Report and log format, below): Bus Check's
  `RESULT` ends with `stuck= release= reset=`, and `Detect: START` and `ROM: START` carry the
  target and the board; the keyboard tester's `RESULT` says
  `passedRows= passedColumns= deadRows= deadColumns=` and its Done page
  `unseenRows= unseenColumns=`; Bus Check's Rev A line ends `(read high= low=)`, EI Check's
  clock line says `high=` and its status line ends `, not judged`; the ledger writes levels
  in upper case, `D3 held LOW`; `Detect: DRAM 16KB` has no space; the RAM suites' `Bus:`
  lines name the screen, `(DRAM Single)`; a RAM run the ROM canary does not trust logs its
  chip and pass lines as `[WARN]`; EI Writes' `RESULT FAIL` says `none` for a check that did
  not run; the boot line names the library's commit; and Address Uniqueness writes other
  values (`exp=`).
- **The ledger's evidence line has `bridges=`**, after `areas=`, and a `Ledger: bridged D3 D4`
  line can follow it, in Diagnosis's log and the report's; its `picture=` reads 2 for a
  picture judged wrong, where it read 0 as for no answer, and the ledger then ends its parts
  with `Ledger: picture wrong, look at ...`. After a swap the fault went with, the suspects
  the swap has cleared are one `Ledger: cleared by swap Z33 Z34 Z68` line where they were
  `Ledger: suspect` lines, and `Ledger: table assumes no interface, 48KB answered` can follow
  the ledger's `END`. `replay` reads them, and a log without them as
  before; a program of your own that reads the evidence line by the order of its fields
  reads one more (Report and log format, below).
- **Diagnosis names parts on a Rev D or E.** With Board Rev set to Rev D or Rev E and Target
  Model I or not set, the ledger - on the screen, in the log and in the report - has the
  suspects, every part's state and NEXT, where it said `Ledger: no table of parts for
  target Model I, board Rev D` and listed the failures. It has no `Ledger: map` line: there
  is no map of those boards. With an Expansion Interface on the cable a Rev D or E still has
  no table (Screens and messages, below).
- **Two more lines outside the ledger**: Shield Test writes a `Shield: joystick` line after
  its buttons' line, and the oscilloscope's Log a second line, `Scope: snapshot out ...`,
  after its first - a program that takes every `Scope: snapshot` line for the levels reads
  the outputs too (Screens and messages, below).
- **LEFT starts a hands-off watch in the keyboard tester**, where it did nothing: for 60 s
  the keys that go down are logged as closing by themselves (`Keyboard: WATCH key Q closed at
  12 s`, then `Keyboard: watch 60 s, 1 keys closed by themselves` and `Keyboard: closed by
  itself, row 2 (3804): Q`) and are not counted as pressed (Screens and messages, below).
- **The keyboard tester calls the left-arrow key `LT`**, where it said `LF`: `Keyboard: key LT
  down (row 6, col 5)`, and `LT` in the lists of keys not pressed or closed. A search for
  `key LF` finds nothing more (Report and log format, below).
- **Exp Interface has a sixth row, Port Scan**, and EI Check one more log line where an RS-232
  card answers, `EI: RS-232 E8 CTS=1 ... (programming model)`; the scan writes `EI: START
  ports=00-FF`, `EI: port scan driven=` and a `RESULT INCONCLUSIVE` that judges nothing
  (Screens and messages, below).
- **EI Check writes three more lines and more cells**: `EI: write path 8000 RAS-first=1
  WR-first=1 readsAnswer=1` after each bank's `EI: RAM` line, `EI: printer 37E8 read 100 times
  more, differ=0` after the status line and, with a Model I, `EI: overlap 4000/8000
  independent=1 read=5A/A5` last. It writes one cell of each bank twice and, with a Model I,
  one at `4000` and `8000`, each put back; its verdict is as before (Screens and messages,
  below).
- **RIGHT waits for RESET again on Bus Check's result** where nobody pressed RESET in time
  and the check was run from the main menu or Diagnosis; it led back as every button does.
  The log has `Diag: START reset again` and a second `Diag: RESULT` after it (Screens and
  messages, below).
- **SELECT soaks HW Detection's quick probes** on its result, opened from the main menu or
  Diagnosis after a run whose probes the ledger kept; it led back as every button does, and
  still does where nothing was kept. The log gets `Detect: SOAK` lines and the ledger one or
  two lines at the soak's end (Screens and messages, below).
- **The serial port takes two commands**: `r` writes the report, as About's RIGHT does, while
  a menu is shown and no bus is held - elsewhere one line, `Serial: busy, ...` - and `?` lists
  them. Every other character is passed over. `Serial:` is a new tag in the log (Screens and
  messages, below).
- **Your settings are kept, and the main menu has a TESTMod row.** Board Rev, the DRAM size
  chosen in DRAM > DRAM Size and TESTMod are written to the Mega's EEPROM once one changes,
  and set again at every start, a reset and a power cycle included: the log says `Config:
  stored settings applied` and each setting it changes. TESTMod, after Board Rev, is
  whether the board has the TESTMod fix - `Unknown` until you say; with `Yes` a screen
  does not take the bus while `WAIT*` reads LOW. The report has a line of its own for it,
  `Report: runAll=idle testMod=Yes` (Screens and messages, Report and log format, below).
- **Settings that do not check out stop the start.** Where the kept settings cannot be read,
  the Welcome page says "Settings invalid." and waits for a button instead of counting down
  to Target and the bus check: set Board Rev, TESTMod and the DRAM size again. Kept settings
  that were applied are shown under the version on the colour panels.
- **A reset no longer forgets what the tests found.** The results, the parts ledger and a
  swap being judged are kept in the Mega's EEPROM as well, written as each verdict lands.
  After a reset - its button, a terminal opening the serial port, a power cycle - the first
  visit to Diagnosis asks: "Stored results from before the reset: RIGHT keeps them, LEFT
  forgets them." RIGHT and the ledger, the menus' marks and the report read as before the
  reset; LEFT and they are this start's alone. Until you answer, what the start finds is not
  stored. It asks only where they add something, on the boards they were found on.
- **SELECT on Diagnosis's page runs all tests**, where no swap is offered (it did nothing
  there): with TESTMod Yes, the tests the ledger names one after the other, each leading back
  to Diagnosis by itself after a five-second countdown, until the first FAIL, MENU, a test
  that needs you or a held line stops it. **A RAM suite then starts without its RIGHT** - the
  one place where it does - and a page of results turns after its time as well as at a
  button. With TESTMod No or Unknown, SELECT says what is missing and opens nothing. A run a
  reset cut short is offered at the next visit, before the stored results. The log has
  `RunAll:` lines, a new tag, and the report's `Report: testMod=` line is `Report: runAll=idle
  testMod=Yes` (Screens and messages, Report and log format, below).

### What could harm a machine

- One long press no longer answers the harness's own questions. Library 2.2.1 sends a held
  LEFT, RIGHT, UP or DOWN again after 400 ms and then every 120 ms, as a new press, and a
  menu selects its row again on each: a RIGHT held for half a second both asked and
  answered "drive the line Bus Check found held?", Board Rev's Rev A caution, EI Writes'
  "RIGHT twice", the keyboard tester's reset and Signal Gen's write strobe and data
  contention. It also switched the motor relay, Char Mode, Char Gen and Lowercase Mod at
  8 Hz, wrote a test screen and turned "Looks right?" over and over, played a song again,
  and sent About's report, a viewer's dump and a RAM run's summary again. Each of them now
  drops the press that is still down (the library's `dropHeldInput()`), as do the
  oscilloscope's choices, the keyboard tester's views and Screen Mirror's font. A new
  scenario, `held-button-acts-once`, holds RIGHT on Rev A and on Motor Relay, and
  `held-line-asks-first` on the row that asks about the held line.
- Every screen that holds the bus for more than about a second asks before it drives a line
  Bus Check found held, at short-circuit current for as long as it runs. 1.3.0 put the
  second press on the menu rows of HW Detection, Keyboard and the three RAM suites only: a
  row of DRAM, VRAM or EI Single - EI Single writes as soon as it opens - and Diagnosis's
  RIGHT, which after a failed Bus Check names HW Detection next, opened their tests at one
  press, and Screen Mirror, a viewer's dump, ROM Dump, the cassette tests and the songs never
  asked. Each asks now: "Again?" on the row, `RT:Again?` in the footer of Diagnosis and of a
  viewer, and on a small panel a page of its own where a menu row is not there to say it. EI
  Writes asks for RIGHT twice anyway; its page now names the line. Target, ROM Detection,
  EI Check, a viewer's page, a test screen and a port write, which read or write a little,
  still do not ask, nor do Signal Gen and the oscilloscope, which drive what the operator
  sets; ROM Detection and a viewer's page hold the bus while they draw, though, which TODO
  keeps open. `held-line-asks-first` asks from DRAM Single and Diagnosis too, and a new
  scenario, `held-line-every-door`, walks the others.
- EI Check and EI Writes refuse while `WR*` is held LOW, at any press. The Expansion
  Interface makes its write strobes from the address and `WR*`, and nothing waits for an
  edge: with `WR*` held low every read at `37E0-37FF` selects drives, loads the printer
  latch or gives the floppy controller a command, which can format a disk. Each refuses
  before it takes the bus when the last Bus Check found `WR*` held LOW, and right after it
  when `WR*` reads back LOW while the harness drives it HIGH; the screen says "WR* is held
  LOW", the log `RESULT SKIPPED`. Target reads `WR*` back the same way and then does not ask
  about the interface's clock at `37E0`: it proposes a Model I without the interface, which
  UP and DOWN change. Read from the interface's netlist; no machine has shown it.
- Target, opened again while it is set to EI outward and `RAS*` is still, proposes EI outward
  again. It asks nothing there, as before, but it proposed what it had heard - "nothing", or
  a Model I where pin 39 is at ground - and any button but MENU, UP and DOWN took that: the
  next screen could then take the bus on an interface's outward connector and drive against
  its buffers. `target-outward-still` now presses SELECT there and keeps the setting.
- Signal Gen and the oscilloscope ask again before they drive a Rev A's own `RAS*` or `CAS*`
  LOW or its `MUX` HIGH. That board keeps driving the three - `RAS*` and `CAS*` HIGH, `MUX`
  LOW - while `TEST*` is held, and the other level drives against its buffer for as long as
  it is set: one press on the `RAS*` row did that, where Walk all already left the three to
  such a board. With Board Rev set to Rev A, or after a Bus Check that saw a Rev A's lines,
  the first press shows "Again: Rev A drives" and logs `SigGen: Rev A drives RAS*, press
  again to drive`; the board's own level and Float are set at once. A new scenario,
  `siggen-reva-asks-again`. Read from the Rev A netlist; no Rev A has been measured.
- `abort()` and `exit()` stop the harness with the bus let go. Both jump to `_exit`, which
  falls through to avr-libc's halt - and the fault tables lie between the two (`FAR_FLASH`,
  section `.fini7`): a pure virtual call, the one way known to reach `abort()`, would have
  run table bytes as instructions, which can write any port while `TEST*` is held. A halt of
  the sketch's own now comes first: interrupts off, every bus pin an input as at a reset,
  `TEST*` last, and a loop. No such call is known. `scripts/size_check.sh` fails an image
  whose `_exit` does not run into it, on every display CI builds.
- One place refuses a write to the interface's latches or to the keyboard. Each test kept
  to the rules on its own - the RAM suites check their range, EI Writes writes only what
  its list has - and nothing broke one; now every write a check makes through the bus's own
  path is held to them again (`WriteGuard.h`): a write to `3800-3BFF`, or one to
  `37E0-37FF` that EI Writes' list does not have, is not made, and the log says `Bus: write
  to 37EC refused`. EI Writes, whose own refusals were set aside unread, now ends
  INCONCLUSIVE when one happened and records nothing. Nothing changes in a run today.
- A takeover of the bus asserts `TEST*` once. Since library 2.2.0 the library reads `TEST*`
  back 5 us after it asserts it, and the harness still drove the line LOW and read it back
  before it asked: every takeover pulsed `TEST*` twice, and each pulse cuts a running Z80 off
  its buffers - Screen Mirror takes the bus about twice a second. A `TEST*` that stays HIGH
  is now told by the library's own line, `Model1: activateTestSignal(): TEST* does not read
  low after 5 us ...`, before `Bus: not taken`.
- Signal Gen does not assert a `TEST*` that something else holds LOW. Every other screen
  refused such a line; Signal Gen drove it LOW and read it back, which a line held LOW
  passes, took the bus and drove what the operator set, against whatever held it. It now
  logs `Bus: not taken (signal generator), TEST* is already LOW` and shows "Bus not
  available"; `test-held-low` asks it. On an Expansion Interface alone, which has no pull-up
  on `TEST*`, it switches the harness's own on when the Advanced menu opens, so that a line
  nobody holds reads HIGH (`long/ei-alone-bus-check`).
- EI Writes leaves no drive selected. Its last step selects drive 0 and leaves it to the
  motor timer to clear the latch; where the timer did not let go within 5 s, drive 0 stayed
  selected after the run had given the bus back. The run now writes `00` to `37E0` before
  it lets go, a write its list has. `long/ei-writes-motor-timer-out` runs EI Check after it,
  which reads the floppy controller NOT READY.

- With TESTMod Yes, a takeover while `WAIT*` reads LOW is refused. 1.8.0's first answer
  took the bus all the same and said so, which on a board with the TESTMod fix drives
  against buffers that wait for a grant the held Z80 never gives - and the harness cannot
  see the fix. The operator now says it in the main menu's TESTMod row; with Yes, `Bus: not
  taken (ROM detection), WAIT* is LOW: the Z80 cannot let go` in the log, "No bus: WAIT*
  LOW" on the screen - Target and every screen that shows a refused bus - and nothing is
  driven. With No or Unknown the warning stands, as on a stock board. Bus Check and Signal
  Gen, which assert `TEST*` themselves, do not ask. A new scenario, `testmod-wait-refused`;
  `wait-held-low` still takes the bus with the warning.

### Verdicts

- A Japanese (TEC) board's data pull-up pack is not a fault. The TEC 20 and 50 boards hold
  `D0`-`D7` high through a 4.7k pack (`RP1`), which nothing else drives while the harness
  holds the bus: Bus Check failed all eight as stuck HIGH on every such board, sent the
  repair to the cable, skipped the crosstalk check and made the RAM menus ask twice. It now
  drives each data line it finds held high LOW for a moment, on its own. With Board Rev set
  to a TEC board the lines that give way are shown as held by the board's pack and not
  counted; one that does not give way stays a FAIL. With anything else set the eight stay a
  FAIL, with a line that says to set Board Rev if this is a Japanese board: an output that
  drives a line HIGH gives way too, so only the setting decides. The pack also makes every
  line read as driven: on a TEC board the parts ledger no longer keeps the data lines held
  high, the ROM's place or the gap at `3400` - which failed on every healthy one - and HW
  Detection says the gap's edges are not judged, where it said "odd". Read from the
  netlists; no Japanese machine has been measured.
- What the ledger kept under one board setting follows a change of it. Board Rev is Unknown
  at every start, which counts as a US board, so a Japanese board set afterwards listed
  "3000-37DF answers" - its ROM socket D is there - and the data lines held high, however
  often HW Detection ran again. Setting Board Rev to the other family now drops what is no
  fact of that board from the ledger, and setting Lowercase Mod drops video bit 6, which the
  Rev G table would have blamed on the gate that makes it; the log says how many probes
  went (`Ledger: dropped probes=10, not facts of TEC 20`). A swap being judged forgets
  them as well.
- Diagnosis says "Nothing answers" on a board with the lower-case modification set too.
  It wanted every sign of a machine failed, video bit 6 among them, which the ledger does
  not keep on such a board: a dead machine after a swap listed dozens of suspects without
  the line that says to look at the power first. Replayed with
  `scripts/diagnosis/replay.cpp`, an older log of such a machine now differs from what it
  says there, as it should.
- A keyboard row or column that answered is not recorded dead. The keyboard tester still
  reads the keys while its Done page is open, but the page kept the list it opened with: a
  key of a listed row pressed there, and the row then ticked, recorded the row as dead, and
  the ledger suspected its row driver, which had just worked. A key that goes down there
  now takes its row and column off the list, with their ticks, and RIGHT records no line a
  key of which went down as dead. A new scenario, `keyboard-done-key-seen`.
- One RAM algorithm no longer settles a swap. After a swap the ledger waits for every test
  that had found something to run again, and for a RAM test that is the whole suite, as
  the user guide says: one algorithm from DRAM, VRAM or EI Single counted as the suite, so
  a clean Checkerboard pass could call the swap "Nothing fails now" while the cell the suite
  had found was never read again. A single algorithm still adds what it finds, and the
  ledger goes on saying `Run again: DRAM Tests`. A new scenario,
  `long/swap-waits-for-the-suite`.
- Memory that repeats is named as an address fault. HW Detection's count of the DRAM ends
  at the first 4K block that does not give back what was written to it. Where that block
  answers with the cells of one below - an address line that does not reach the chips, as
  `A13` lost in the multiplexer makes `6000` the cells of `4000` - it read back the lower
  block's bytes and called the difference of the two block numbers wrong bits: "DRAM at
  6000 answers with bits 02 wrong - a chip or a data line", which points at the chip of
  bit 1. It now says `Detect: DRAM at 6000 repeats 4000 - an address line or the
  multiplexer, run the DRAM tests`, and the screen "6000 repeats 4000"; the bank still
  counts whole, so that the DRAM tests reach the fault. A Rev A, whose `MUX` is held low
  under `TEST*`, shows "5000 repeats 4000" (`long/boot-reva`). Read from the netlist; the
  `A13` path has not been seen on a machine.
- Address Uniqueness sees `A6` in video RAM. It writes each cell a value made from its
  address, so that two addresses that reach the same cell disagree - but two addresses one
  line `A6` apart disagreed only in bit 6, which stock video RAM does not store and the
  test does not compare. Run alone from VRAM Single, it passed such a fault, and the run
  failed only through the check after it, with "Those bits keep no two values: no chip
  answers there"; the whole suite found it through its marches. Bit 6 of the address now
  changes bit 7 of the value too; every other line still changes one bit, and each 256
  bytes still hold every value once. The values written - `exp=` in its log lines - are
  not those of 1.7.0.
- All Characters shows every code in 32-column mode. The Model I then shows only the even
  cells of video RAM, and the screen wrote code n to cell n whatever the mode: the 128 odd
  codes never reached the monitor, and "Looks right?" took Yes for the video latch and the
  character generator all the same - a latch with bit 0 stuck looked right. With Char Mode
  at 32 (the mode Char Mode wrote last, or the port's where it wrote none) each code now
  goes to two cells in a row, the notification says "256 codes, 2 times" and the log `Video:
  test screen All Characters written, 32 to the line`. A new scenario,
  `video-all-characters-32`, reads it back through the VRAM viewer's dump.
- Bus Check records `TEST*` as this run saw it. Where the line read LOW every time once the
  harness had let go of it - something holds it, and the run FAILs - the ledger was still
  told it was fine at rest, "or the run would have been aborted", and cleared what could
  hold it: the edge connector, `R58`, `Z52` and `Z53`. That probe now fails there, and a
  line that floats once let go records nothing. A new scenario,
  `bus-check-test-held-after-takeover`.
- A quick tap of RESET passes Bus Check's last step. It read `SYS_RES*` once every 100 ms,
  and a tap of some 50 ms - a Rev G holds the line LOW for the press and 30 to 40 ms more -
  fell between two readings now and then: "RESET: timeout", INCONCLUSIVE. It reads the line
  every 5 ms now. A new scenario, `bus-check-reset-tap`.
- On an Expansion Interface alone the crosstalk check leaves `INT_ACK*` out, as the bus
  check does. Nothing drives the line there, and the harness has no pull-up for it; a line
  that floats beside `RD*` on the ribbon could follow it, and a healthy interface showed
  `RD* - INT_ACK*`, an inconclusive pair. The results list it under "Not judged:", and the
  log's `notJudged` mask has it. A new scenario, `long/ei-alone-int-ack-floats`.
- HW Detection runs before it takes a button. Library 2.2.1 hands a screen a press before
  the screen's run, which starts 100 ms after the screen is drawn, and HW Detection left on
  any button: a quick second press after Bus Check's "Press any button for HW Detection"
  went past it, with no START, no RESULT and nothing detected. Like Bus Check and Target it
  now counts a button once its run has said what it found. A new scenario,
  `detection-press-before-run`.
- HW Detection stores nothing from a takeover the ROM canary rejects. It kept its quick
  probes out of the ledger then and said the bus was not reliable, but stored the
  lower-case flag and the DRAM size it had read - the one decides whether bit 6 of video
  RAM is tested, the other the DRAM tests' range. It now shows what it read beside what it
  keeps, logs `Detect: settings kept, ROM canary` and says so on the screen. A new
  scenario, `detection-canary-keeps-settings`.
- EI Check no longer reports an alias of `37E0` as not answering when the interface's
  clock ticks between its two reads: it reads the alias once more then, as its clock check
  does.
- A takeover the ROM canary does not agree with is tried again before anything is written.
  The RAM tests, ROM Detection, HW Detection, EI Check and EI Writes give the bus back,
  take it again about 100 ms later and ask again, at most twice, and go on when a takeover
  reads the start of the ROM as the one before it: a RAM test whose first takeover went
  wrong ran every pass, or a soak for as long as it was left, and ended INCONCLUSIVE. The
  log says `Bus: canary retry 1 (DRAM Tests)` and the report counts the retries,
  `retries=`, so that a PASS after one is not a silent PASS. Nothing is tried again once a
  test has written. A new scenario, `canary-retry`.
- The keyboard test asks the ROM canary too. It took the bus and recorded what its Done page
  said with no check: after a takeover that went wrong, garbage read from the keyboard's
  addresses could pass rows and columns and clear their chips in the ledger. It now asks as
  it takes the bus, takes it again up to twice as the other tests do, and where no takeover
  agrees still shows the keys, but its Done page says "Bus not reliable", `RT` records
  `Keyboard: RESULT INCONCLUSIVE ..., ROM canary` and the ledger takes nothing (`Keyboard:
  not kept for the ledger (ROM canary)`). A new scenario, `keyboard-canary`.

### Libraries

- Built with Adafruit GFX Library 2.0.1 (1.12.6 before), Adafruit ST7735 and ST7789 Library
  1.12.0 (1.11.0), Adafruit ILI9341 1.7.1 (1.6.3), Adafruit HX8357 Library 1.2.0 (1.1.20),
  Adafruit SSD1306 2.5.18 (2.5.16), Adafruit SH110X 2.1.15 (2.1.14) and the Arduino AVR core
  1.8.8 (1.8.7), with the same compiler. BusIO 1.17.4 and SD 1.3.0 are unchanged.
- Every image is about 1.4 KB larger in flash and holds about 20 B more static RAM (22 B on
  the ST7796): GFX 2.0 draws characters and lines with larger routines, and its classes
  have two more virtual functions, whose tables are kept in RAM. Measured at that step,
  before the rest of 1.8.0: the largest image, the ST7735 one, was 225,917 B of the
  248,000 B budget; the SH1106 image, 3,650 B of static RAM, had 180 B of its budget to
  spare (200 B), the SSD1306 307 B (325 B). Heap and stack held 3,256 B at most in
  `ram-mirror-report.scn` (3,244 B); its untouched RAM was 549 B on the PlatformIO image
  (583 B) and 431 B on the arduino-cli one (462 B). The release's figures are under
  Footprint, below.

### Footprint

Measured for 1.8.0 on 17 December 2026 ([docs/README.md](docs/README.md#build-footprint),
"Build footprint"); 1.7.0's in brackets:

- The largest image in flash is the ST7735 one, 245,821 B of the 248,000 B budget, 2,179 B
  to spare (224,489 B). The PlatformIO image is 244,607 B with 3,366 B of static RAM
  (223,363 B and 3,336 B), the arduino-cli ST7796 one 245,647 B and 3,479 B.
- The SH1106 image holds the most static RAM, 3,658 B, and has 172 B of its budget to spare
  (200 B); the SSD1306 image 299 B (325 B).
- Heap and stack hold 3,267 B at most, on Screen Mirror in `ram-mirror-report.scn`, on both
  ST7796 images (3,244 B): 5 B below `HEAP_STACK_MOST`. The RAM neither has touched there,
  the report's `minFree`, is 1,117 B on the PlatformIO image (583 B) and 1,004 B on the
  arduino-cli one (462 B), 689 B on the SH1106 and 807 B on the SSD1306.

### Screens and messages

- The held-line question names the line - "A12 held: again?", where it said "Line held:
  again?" - and its "Again?" goes when its three seconds are up: the row, and Diagnosis's
  and a viewer's footer (`RT:Next`, `RT:Dump`), show what they did before, where "Again?"
  stayed although the next press asked again rather than answered. Board Rev and Signal Gen
  already did so with their own questions.
- Diagnosis has one NEXT line. Where the test the ledger asks for had run already - ROM
  Detection on ROMs it does not know, EI Check on an interface whose clock does not run -
  the page said "NEXT: ROM Detection (RIGHT): decides 103 faults" and, below it, "NEXT: DRAM
  Tests (RIGHT)" or "NEXT: nothing is left to ask.", and RIGHT opened the second. Only the
  second is shown now. The log is as before.
- The cassette tests ask for the cassette cable in the Model I's own socket, not in an
  Expansion Interface's, whose cassette sockets go through a relay the harness does not
  switch: in what the run needs, and in the advice when nothing came back. The user guide
  and troubleshooting say so too.
- On a 128x64 panel a page that waits for a button holds five lines, not six: library 2.2.1
  keeps a band under it for its prompt. Pages of six lines and more waited, and the press
  meant for the screen only turned them. MENU on the first page reaches the main menu again,
  where Target and the bus check started; the first page, Target and the bus check's intro
  are five lines or fewer there. Target shows the proposal and the buttons in a short form,
  `UP/DN: change. Other: take it.` (its signs stay in the log), and a screen that cannot take
  the bus says why in one line.
- Every judged test shows its last result beside its menu rows. The main menu's Exp
  Interface row takes EI Writes in with EI Check and EI RAM: an EI Writes FAIL showed `PASS`
  there, behind the other two. The main menu's Cassette row and the ROM menu's ROM Detection
  row show their test's last result, as the other test rows do; on a 240-pixel panel ROM
  Detection is cut to make room for it.
- Bus Check and HW Detection opened from Diagnosis - RIGHT on its page - end with "Press any
  button for Diagnosis.", where a button leads; they said "for the main menu". Opened from
  the main menu, or at the start, they say what they did.
- Shield Test counts every press. A redraw started by a button the library had not seen yet
  could outlast the press - about 0.7 s on a 480x320 panel - and the press never reached the
  screen: MENU twice did not leave. A press now counts once the library has taken it. On a
  128x64 panel the screen is five short lines (`Seen 2 of 6, not yet:`, `Stick: none`) that
  never wait; it printed seven into a page of five.
- Screen Mirror draws the Model I's screen whole once the bus is free again. Opened while
  `TEST*` read LOW - as a Model I that is still off holds it - it showed the refusal on
  blue, and the first read that took the bus drew on it only the characters that differ
  from code 0, without the bars. A picture the bus was refused for is now titled `Mirror:
  Stale` until a read takes the bus again, which the log says (`Video: mirror reads
  again`). A refusal is logged once: while `TEST*` reads LOW the mirror only looks at the
  pin, on an interface's outward connector it does not try again, and a `TEST*` that does
  not go LOW - driven twice a second, with `Bus: not taken` each time - is tried after 0.5,
  1, 2 and 4 s and then every 8 s, with the library's own line each time; `SEL` twice tries
  at once. Leaving, it says how often it was refused: `Video: mirror left, bus taken 6
  times, refused 6`. A new scenario, `mirror-bus-refused`.
- The keyboard tester says where it cannot read the keys, and shows its count on every panel
  but the 128x64. On 160 x 128 and 320 x 170 the keys took the whole height, so "37 of 52
  keys" and the note on keys closed at entry never showed; the rows are closer there now.
  With the bus refused - Target EI outward, `TEST*` held - the title is `Keys: No bus`, and
  where the two lines that say why do not fit under the view (the keys on a 128x64 panel,
  the matrix on 160 x 128 and 320 x 170) they are drawn in its place, with `M:Back`: a
  keyboard whose keys never react looked like a dead one. The tester takes the bus before
  it draws, so a working machine no longer shows "Bus not available" for a moment as it
  opens.
- The keyboard tester's keys and the mirror's bars read again on the 128x64 panels. Library
  2.2.1 lights a pixel there from a low luminance up, the dark green of a pressed key with
  it: the tester took those panels for colour ones, so a pressed key came out as a blank lit
  block and a key closed at entry looked like one held down - the stuck key the screen is
  there to show. It now asks the panel, and shows the four looks by shape as it was meant
  to: empty, filled, filled without its label, struck through. The mirror's gray track was
  lit like its bar, one even line; there it is now two end marks, with the bar between.
- The keyboard tester's Done page has its own footer, `M:Back SEL:Tick RT:Record`; it kept
  the keys' `RT:Reset DN:View SEL:Done`, every hint wrong there. RT:Record goes once the
  result is recorded, SEL:Tick once no line is left. Its heading says what a tick asserts,
  "Tick: all keys tried", and a ticked line reads "[x] Row 3 (A3) dead" where the panel has
  the width; its own hints are in footer notation. RIGHT's "RT again: reset" shows on
  every panel: on those 128 pixels high or less it was not drawn at all, so a second RIGHT
  wiped the session with nothing said first. `keyboard` asks it and now runs on the OLED
  images too.
- A RAM summary's bank ends where the run ended. With more than one bank, each header showed
  a whole 16K, and HW Detection measures in 4K steps: a 28K run headed its second bank
  "Exp. Interface 8000-BFFF", where only `8000-AFFF` was tested, and the rest could be taken
  for tested good. It now says `8000-AFFF`.
- DRAM Tests names the fault HW Detection counted the size past. Where the count ends at
  memory with a bit or two wrong, or at memory that repeats, detection sets the size to the
  end of that 16K bank so that the tests reach it - and the first page then said "Only 16KB
  was detected: errors from 8000 up are to be expected", steering the repair away from the
  fault. It now says "Detection found a fault at 8000: errors there are the fault.", and the
  log `DRAM: testing 32KB, detected 16KB and a fault at 8000`; a size you set above the
  memory keeps the old warning. The `Detect: RESULT` and `Report:` lines say `assumed` after
  such a size, as the screen did. A new scenario, `dram-size-past-a-fault`.
- MENU leaves Target while a direction is held, a minor fix. The library sends a held or
  repeating direction in the same action as a press of MENU, and Target looked at UP and
  DOWN first: such a MENU stepped the choice and was lost. MENU now comes first, as the
  conventions say - there, and in Diagnosis and EI Writes, where nothing changes: from the
  main menu it goes back with the target as it was, at the start it takes the proposal.
- The cassette tests' "Input pulse rates" line is whole: `rates set 01111; CR1 5, 10, 25 Hz`.
  Its 44 characters were cut at 40, on the screen and in the log, to "... CR1 at 5, 10, 2",
  a wrong last rate without its unit. Each step's longest line is now held to the 40 when
  the firmware is built.
- A takeover says when `WAIT*` is held LOW. A Z80 in a wait state never lets go of its bus:
  on a stock board that does no harm, since `TEST*` switches the buffers off by itself, but
  on one with the TESTMod fix the buffers wait for that grant, and the harness would drive
  against them. Every takeover now reads `WAIT*` first, for up to 50 us while the Z80 still
  has its bus, and where it is LOW throughout takes the bus all the same and says so:
  `Bus: WAIT* is LOW (ROM detection): taken anyway, harmless on a stock board` in the log,
  once a screen while the line stays LOW, and "Caution: WAIT* LOW" on a panel with a
  footer. The user guide says to fix `WAIT*` first on a modified machine. A new scenario,
  `wait-held-low`.
- The Cassette menu knows the motor relay is On when it is. Leaving the menu switches a
  relay that is On off, when the bus can be taken; where it could not - `TEST*` held LOW -
  the relay stayed On with no word in the log, and the menu opened again at Off, so that
  the next press on its row wrote On once more. The log now says `Cassette: motor relay
  left On, bus not available`, and the row shows what was written last, from one visit to
  the next. A new scenario, `cassette-relay-left-on`.
- ROM Detection's write check is not fooled by an empty socket. It wrote a byte and read it
  back from the same address, and with library 2.2.1 lines that nothing drives keep the
  byte just written as their charge: areas B and C of a 4K Level I machine said "kept,
  memory answers" at every press. The lines are now pulled to the byte read first before
  the read-back, and an empty socket reads "ignored", as the write was. The decision is in
  `Detection.h`, with host tests on a bus that keeps its charge, on memory and on a ROM. The
  bench keeps no charge and cannot show it.
- One refusal on an interface's outward connector. Advanced > Signal Gen said "Not on this
  target" in a notification, which the 128 x 64 panels do not draw: there the press did
  nothing visible. Its row now reads "No bus" until the next press, as every menu's refused
  row does, and the notification says "No bus: EI outward". Bus Check there shows what
  every refused test shows - "No bus: EI outward", and to move the cable and run Target -
  where it had a sentence of its own with another remedy.
- Bus Check asks for RESET only where there is one. With an Expansion Interface alone on
  the cable it said "Then: press RESET on the Model I when asked to." and, a few lines
  on, that there is no RESET to press.
- Video's Char Mode no longer shows `64` as if it had been read when the menu could not take
  the bus as it opened: the row reads `No bus` until the next press, and `?` until the mode
  is read. Char Gen says `Not set` before the harness has written one, where it said
  `Unknown` (the report's `not written`).
- EI Writes' confirmation fits a 240-pixel panel: "RIGHT again: start", where "RIGHT again
  to start" was cut to "RIGHT again to s...". Every notification text kept as an array is
  checked against the 19 characters such a panel shows when the firmware is built
  (`fitsNotification()`, `Texts.h`), where four files each had a check of their own. The log
  line is unchanged.
- Messages that say what to do. A test the ledger does not keep says "Not kept for
  Diagnosis: Target does not have this board. If it is on the cable, set Main menu >
  Target." Diagnosis asks "was the Model I off, or the connector loose? Clear the ledger
  (LEFT) and run the tests again.", offers "NEXT: DRAM Tests (RIGHT): tests every cell" and
  lists "and 3 more suspects", as the log does. Diagnosis and EI Check ask one question of
  an interface that gives no sign of itself: "Is the Expansion Interface on the cable, and
  does it have power? It has a supply of its own."
- Help writes INCONCLUSIVE in upper case, as PASS and FAIL below it, and its short form on
  the narrow panels names it too: `Yel:you,INC`, where it said only "Yel: you". Every line
  of the page is held to its columns when the firmware is built, as only the longest of
  each form was. The cassette tests' introduction says they take the bus "for some
  seconds", where it said about five: the bench measures 5.5 s without a cable and 8 s with
  one. The texts of EI Check, EI Writes and Shield Test that name a duration - 30 ms, 1.5 s,
  5 s, 40 times a second, a second each - are held to the constants they quote.
- Target, finding an interface's outward connector, says to move the cable "to the
  interface's bus connector", the conventions' name for `J2`, where it said "own bus
  connector"; the troubleshooting table with it.
- EI Check and EI Writes write Yes and No as every other screen does: `37E1-37E3 as 37E0:
  Yes` and `Plug fitted: No`, where they were in lower case, and the prompt says "SELECT:
  plug Yes/No". The log is as before.
- Menus show their notices on every panel. Library 2.2.1 draws a notification on a panel
  128 pixels high or lower, in a band over the content's last line, but the harness sent
  none there: on the ST7735 and the 128x64 panels what a test screen should look like - the
  whole of that test - "Show a screen first", "Rev A: press again", Signal Gen's questions
  and warnings ("Again: write strobe", "DRAM not refreshed"), "A12 held: again?" in a menu
  and a refused row's "Bus not available" were only in the log. A menu, the keyboard tester
  and the oscilloscope now send them on every panel; the band covers the last row, the keys
  or the bar for a few seconds, which are drawn again when it goes. A console and Screen
  Mirror still say theirs in a line of their own there, where the band would hide text. On
  every panel the oscilloscope's bar no longer paints over a notice one pass after it
  shows, which hid every question and warning of the bar's, and the keyboard tester sends
  "Recorded", "No key pressed" and "All keys pressed" once it has drawn its page again,
  which painted over them on the small panels. `keyboard` expects "Keys read closed", and a
  new scenario in the oled set, `menu-notices`, Board Rev's caution and "Show a screen
  first".
- A menu's header counts once on the small panels. Library 2.2.1 shows where the selection
  stands at the right of a menu's header, `7/15`, where the harness's title already said the
  page on the panels 128 pixels high or lower: `Main Menu 2/3` and `7/15` side by side, two
  counts that differ, and beside a two-digit count `DRAM Single 1/3` was cut to `DRAM
  Single...`. The title's page stays there, alone and whole; the larger panels keep the
  library's `7/15`. A name too long for the title's line is cut, never its page, which a
  title of 21 characters lost on a 128-pixel line of 20.
- A result page opens with its verdict. Bus Check printed a section per check and its
  verdict last, about four waiting pages on from the first on a 128x64 panel, with "See the
  INCONCLUSIVE entries above" or "(see above)" on a console that cannot scroll back; HW
  Detection, EI Check and EI Writes put theirs under every detail too. Now
  `=== RESULT: ... ===` comes first, then what it found, then the details. Bus Check names
  its finding: the one stuck line ("D3 is stuck LOW: check its buffer and trace."), the
  checks that could not decide ("RESET not pressed", "INT* is LOW", "INT_ACK* is LOW",
  "Crosstalk pairs", "TEST* floats"), or what `TEST*` or RESET did. HW Detection, whose
  PASS is about the settings, says under it in yellow "Quick probes found faults: Diagnosis
  names the parts." where it ended on a green PASS below a red count. Conventions 2.1 makes
  it a rule, "RESULT first", and says that a SKIPPED run shows its refusal in place of a
  RESULT line.
- Bus Check stopped at `TEST*` opens its page with `=== RESULT: FAIL ===` and "Bus tests
  aborted.", the form of every other result, where it printed "*** BUS TESTS ABORTED ***";
  it still counts as FAIL, and the log still says `Diag: RESULT ABORTED`.
- Every prompt is drawn in the prompt's cyan. Bus Check drew its way back in green, under a
  FAIL too, and the one after an abort, the outward connector's and "Waiting for RESET:" in
  yellow; the end of a run, Diagnosis's line of buttons, Target's, About's and Shield Test's
  were white. Conventions 2.5 says so, and `ConsoleStyle.h` no longer lists texts whose
  colour has no role.
- Cass. Tests start on a deliberate RIGHT, `RT:Start` and "Press RIGHT to start, MENU to go
  back. While it runs: hold MENU to stop.", as the RAM suites do. Any button started them -
  an UP pressed to look back over the introduction's first page on a small panel took the
  bus and clicked the relay - under "Press any button to start, MENU to go back.", which
  counted MENU among them. Their results open with the verdict, and under a FAIL "Did not
  pass:" names each step that failed or gave no answer ("Output levels: FAIL"), where the
  summary said "See the steps above" over steps most panels had cleared; the advice on a
  step with no answer comes only where there is one. The LED, the menu's mark and the
  `Cassette: RESULT` line come before the summary, whose pages held them on a 128x64 panel.
  `verdicts-before-pages` runs the suite on the 128x64 images now, and
  `cassette-suite-no-cable` presses SELECT and UP before RIGHT. Their introduction says
  before the run what only the result said: "Experimental: the limits come from the circuit
  and are not yet confirmed on machines." - as 1.7.0 said every experimental screen would.
- ROM Detection keeps its sums on the 128x64 panels. It printed the four sums while it
  held the bus, in auto-clear, and "Identifying ROM type..." cleared them before the result:
  "If the checksums repeat" pointed at nothing. Now one line, "Reading ROMs... done", while
  the bus is held; then the verdict, "ROM Type:" with the set - its value on a line of its
  own where the two do not fit, as on 21 and 26 columns - what it means, and the four sums.
  ROM Dump's line for an area broke inside its sum on the 128x64 panels, and auto-clear took
  the sums of A to C off the page: there it is now `ROM A... AE5D`, one line an area, the
  same sum as ROM Detection's in the same form. The larger panels keep
  `ROM A 0000-0FFF... 0xAE5D`.
- The start-up checks no longer break a word or a number on the 128x64 panels. Bus Check's
  steps broke at the character there, "Listening for the Mod|el I... running", "Testing
  control signa|ls... done", and so did HW Detection's lines, "Quick probes: 28 pass|ed",
  "Lowercase Mod: inconc|lusive". A step whose line does not fit has a short label now,
  "Model I... running", "Data bus... done", and what it read in brackets goes on the line
  under it where it does not fit after the word: "Taking bus... OK" over "(pin LOW)". A
  value that does not fit beside its label stands on the line under it, indented: "Quick
  probes:" over "28 passed", "8000 answers," over "wrong bits 0x08". ROM Detection's "ROM
  Type:" follows the same rule. A line that fits keeps its form, so the larger panels show
  what they showed.
- Diagnosis, EI Check, EI Writes and the RAM suites no longer break a word or a number on
  the 128x64 panels either. Diagnosis printed its sentences in pieces, "NEXT: ROM Detection
  (" over "RIGHT): decides 12 fa" and "ults", and EI Writes' drive rows were a copy of EI
  Check's rows without their narrow form, "Drive 0 selected: REA|DY". Now a sentence put
  together from names and numbers is broken between its words as one, read from its parts
  where they are, with nothing copied on the ledger's deep stack; a suspect's failures go
  under the part where the two do not fit; the drive rows put their word under the label
  below 32 columns, as every other row of the screen does; Bus Check's section verdicts,
  "INCONCLUSIVE (timeout)", break between words; and "Requests 37E0:", "RS-232 E8-EB:",
  "Failed passes:" and "Writes to the ROM:" put their values under them where the two do
  not fit. The larger panels show what they showed.
- The cassette tests, the VRAM suite and About no longer break a word or a number on the
  128x64 panels either. A cassette step's word goes under its name where the two do not fit,
  "Motor relay..." over "NO ANSWER", what the step measured breaks between words, the counts
  put "no answer" under the rest, and "Stopped before step 11 of 11." no longer breaks
  inside its number. The VRAM suite's range stands over "(1KB), 19 passes". About's version and credits are sentences,
  its repository breaks after a "/" or a "-" ("github.com/" over "RetroStack/", where
  "github.com/RetroStac" stood over "k/"), the display's name and DRAM go under their labels
  where they do not fit, and on 21 and 26 columns the memory lines take a short form,
  "Free: 1234B": on a 128x64 panel About is six pages, not seven. The larger panels show
  what they showed.
- About shows the least free memory since the start, "Least free since start: 702 bytes" -
  the report's `minFree=`, the figure troubleshooting asks for when the harness ran out of
  RAM - so that a photograph of About has it.
- Target's UP and DOWN start a page of their own on every panel: "LOOKS LIKE:" what it
  proposed, "YOU SAY:" the choice, the buttons and, from the main menu, the warning about the
  ledger. The larger panels added a "YOU SAY:" line per press until the page was full, and the
  press after that only turned it: a new scenario, `target-choice-pages`, presses DOWN
  twenty-one times and SELECT, which took the target set before on a 480x320 panel. On the
  small panels the buttons are a sentence, "UP/DN: change. MENU: back. Other: take it.", where
  `UP/DN:Change SEL:OK` and `M:Back` said less than the buttons do, and "Forgets the ledger."
  comes only where the choice is another target than the one set: taking the same one keeps
  the ledger. The larger panels keep their texts.
- Every footer says what the buttons do in the conventions' words, and fits. The board map's
  line is `M:Back LT/RT:Brd SEL:Link`, MENU first, where it was `L/R:Board SEL:Link M:Back`;
  its link page says "Any button: back" - a key is one of the Model I's - and where a board
  has no link, "Press any button for the map.". Diagnosis's Clear page says `M:Back`, where
  it said `M:Keep`; its parts page, and HW Detection opened from a menu, say `Any:Back`, as
  every button leaves them; Target says `UP/DN:Pick`, where `UP/DN:Change` was cut. Bus
  Check, which had no footer, says `Any:Back` once it has run - at the start `Any:Detect`,
  where a button opens HW Detection. On a panel 320 pixels wide or more Diagnosis shows
  `DN:Parts` as a fifth hint. The RAM suites say `SEL:Soak` beside `RT:Start` where SELECT
  soaks, and `RT:Summary` after a run, where `RT:Again` read as if RIGHT ran it again. While
  RIGHT asks again about a held line, Diagnosis's footer has three hints and a viewer's reads
  `M:Back UP/DN:Page RT:Again?`: four hints do not hold `RT:Again?` on a 240-pixel panel.
  `scripts/check.sh` rule 17 holds every footer to the limits of the conventions now.
- Words written as the conventions write them. Bus Check's aborted step ends in " FAIL",
  where it said " FAILED"; HW Detection says "Lowercase Mod: INCONCLUSIVE" and "8000
  answers, wrong bits 0x08", ROM Dump "13KB". "Running Bus Check..." and "Detecting hardware
  configuration...", which nothing completed, are "Checking the bus." and a step completed
  once the probes are done, "Detecting... done" on the narrow panels. Target's short
  buttons from the main menu say "MENU: back.".
- The parts ledger writes the levels in upper case, as Bus Check does: "D3 held LOW",
  "TEST* LOW at rest", "INT* not pulled LOW", where it said "D3 held low" beside Bus Check's
  "Stuck LOW: D3". Its log lines change with it: a search for "held low" finds them no more.
  [reference/parts-coverage.md](docs/reference/parts-coverage.md), which the generator of the
  fault tables writes, writes them so too, in its probes and its faults: "D0-D7 not held
  HIGH", "pin 3 LOW".
- Signal Gen steps back on LEFT: the option before, and from the first to the last - Addr
  from Float to Multi0 - as DRAM Size does. LEFT took the next one, as RIGHT does, so that
  going back one pattern of twelve drove the ten in between, each put on the bus at once; a
  choice that asks for a second press still asks, whichever way it goes. Its rows fit a
  240-pixel panel: a row that cannot be set without `TEST*` reads `TEST*?`, where "Walk all
  needs TEST*" and "Addr Step needs TEST*" were cut, and the oscilloscope's bar names Walk
  all `Walk`, so that `Walk Off` is whole where it read `Walk all Of`. Rule 17 holds every
  menu's rows and the bar's cells to their characters now, and conventions 2.3 name the
  rows that are cut rather than renamed: screen names asking again, the songs, the RAM
  tests' algorithms, Motor Relay and two test screens without the bus, and Addr's moving
  value.
- The oscilloscope's overview tells HIGH from LOW on the 240-, 170- and 128-pixel-high
  panels. Its traces are 3 or 4 pixels there, and the pixel for LOW lay inside the two for
  HIGH: a change of level showed as a line grown a pixel thicker. HIGH now starts at the top
  of a trace, LOW is under it, and the trace's last row stays empty as the gap to the next
  (`ScopeLayout::levelRows()`, host-tested on every panel).
- The board map's texts end within every colour panel. Its legend names the states in the
  ledger page's words and order - "Tested good", "Not tested", "Seen working", "By eye" -
  where it said "Good", "Untested" and "Seen" and showed By eye as Seen, and it starts a
  line where the next entry would not fit: on the 160x128 panel "Partly" was cut and
  "Untested" lay off the panel. The legend takes four lines there, three on the 240x240
  panel and two on the others, the 480x320 one included; the board is drawn smaller on the
  160x128 panel to make room. The suspects line names the parts that fit before its `+N`,
  which ran off the 160- and 240-pixel-wide panels. The link page writes what fits beside
  its code or under it: "retrostack." over "github.io/h", and "EI" for the interface, where
  the site was cut on the 320x240 and 160x128 panels; on the 240x240 panel, where nothing
  was written, the code goes to the top with the text under it - "Any button: back" alone
  under the main board's larger code; on the 160x128
  panel the keyboard's and the interface's codes, which left no room, are a pixel a module
  smaller. Each layout is a function of `BoardMap.h` and `QrPicture.h`, host-tested on
  every colour panel.
- The board map tells its states apart by shape as well as by colour. Undecided, Partly
  tested and Tested good were orange, yellow and green boxes, Not tested and Seen working
  yellow and green outlines: the hues a red-green colour-vision deficiency merges, so that
  a part partly tested could read as tested good. Undecided is now crossed by a dark line,
  Partly tested an outline with its lower half filled, Seen working and By eye an outline
  with a dot in the middle; the legend's swatches show the same. A part smaller than 4
  pixels either way keeps the colour alone.
- The board map numbers its suspects. With several, nothing said which red box was which
  part: the first nine of a board, in the order of their references, now carry a digit, 1
  to 9, where one fits in the box - on every colour panel but the 160x128 one - and the last
  line names them with the same numbers, `Suspects: 1 Z19 2 Z33 3 Z34 4 Z68`; without a
  digit on the board, without numbers. The board is still visited once: the boxes are
  noted on the way and numbered after it.
- Video > Test Screens answers with two rows, Looks right and Looks wrong, the one given
  marked `<`, where the last row, "Looks right?", turned Yes into No and back: its first
  press recorded Yes whatever the monitor showed, nothing on the screen said so, and No
  could only follow a Yes. Looks right still needs All Characters and Frame shown first;
  Looks wrong is taken whenever a pattern is on the monitor, the first answer too; the one
  given, selected again, changes nothing and logs nothing. The log lines are those of
  1.7.0. `ledger-by-eye` answers wrong on a blank screen first, and gives each answer twice.
- A picture judged wrong names the parts to look at. Looks wrong was logged and then
  dropped: the ledger read it as no answer, and the menu forgot it. Diagnosis now lists the
  video chain's parts - those a picture found right puts by eye - under "PICTURE LOOKS
  WRONG", after "Try another monitor", as a monitor can be the fault; its log says `Ledger:
  picture wrong, look at Q1-2 Z5-6 ...` and its evidence `picture=2`; the answer alone is
  something to read and to clear. Test Screens marks Looks wrong again when it opens, as it
  did Looks right. A new scenario, `ledger-picture-wrong`.
- A swap the fault went with clears the suspects that stayed. After "it went with the chip"
  the ledger still listed the other parts on that chip's line - in the DRAM example the two
  ROMs and the data buffer - as suspects, though each explains only what passed before the
  swap, when it sat where it sits now. Diagnosis now names them under "CLEARED BY THE SWAP",
  before the suspect that is left, and logs `Ledger: cleared by swap Z33 Z34 Z68`; the
  counts, the parts' page and the map still show them as suspects, as the tables have them.
  `swap-follows-the-chip` expects the line.
- Memory above 16K judged by the table of a main board alone is said. With Target Model I or
  not set, the memory of an interface whose clock gives no sign is judged as the main
  board's, where a fault on an address or select line can clear the faulty part. HW
  Detection now says "Memory above 16K, Target says no interface." under DRAM Detected and
  logs `Detect: memory above 16K, Target says no interface`; Diagnosis says it with how to
  set Target, and logs `Ledger: table assumes no interface, 48KB answered` after the
  ledger's `END`. A new scenario, `ledger-48k-model-i`.
- Board Rev marks the rows that fit what HW Detection saw. The hint - pin 39, `RAS*` and
  `CAS*` under `TEST*`, bit 6 of video RAM - was shown on HW Detection's page and in
  Diagnosis, not where the revision is chosen: the rows that fit now say `fits` (Rev D and
  Rev E together, the five TEC boards together), the row that is set keeps `<`, and none
  says it where the hint rules nothing out. It sets nothing.
- Diagnosis names parts on a Rev D or E. The ledger had tables of parts for a Rev G, alone
  or with an Expansion Interface, and for an interface alone; on every other board it listed
  the failures and named no part. A fourth table, computed from the Rev D's netlist, serves
  the Rev E as well - the two are the same board to the model - with Target Model I or not
  set: the suspects, the parts by state, NEXT and the swap, as on a Rev G
  (`docs/reference/parts-coverage.md`, its last section). A Rev D or E with an interface
  has no table: one for those boards alone would judge the interface's memory as the
  board's. There is no map of these boards: UP does nothing on their ledger, and the log
  has no `Ledger: map` line. The page without a table names the boards that have one. Rev
  A's table waits for a later regeneration of the tables (TODO.md). A new scenario,
  `ledger-revd-report`.
- Shield Test tallies the joystick. It showed where the stick was and kept nothing, and
  its closing line named only the six buttons: a trial of the module left no record of a
  dead direction. It now counts the eight directions and the stick's button, "Stick seen: 3
  of 9" (in the six lines of the small form too), and logs `Shield: joystick seen=3 of 9,
  not seen: left down ...` when it closes - at warning level until all nine are seen - or
  `Shield: joystick none at power-on`. `joystick-found` moves the stick and presses it,
  `shield-test-small` expects the line without one.
- The oscilloscope's Log says which lines the harness drives. Its snapshot gave the levels
  only, so a log could not tell a line the harness holds - `TEST*` under Signal Gen - from
  one it only reads. A second line, `Scope: snapshot out addr=FFFF data=00 ctrl=TEST*`,
  gives the outputs as the library has them set, within 100 characters; the bench holds it
  to that, where the line of levels may be longer. `scope-generator` expects it.
- The keyboard tester watches for keys that close by themselves. A key that closes now and
  then was seen only by someone looking at the screen, and the tester could not tell it from
  a press. LEFT starts a watch of 60 s with hands off the keyboard - `Keys: Watch` in the
  title, "Hands off: watching 60 s" where there is a line for it, the time on the progress
  bar - and each key that goes down meanwhile is logged with the second it closed at. LEFT
  again ends it sooner, and only MENU and LEFT act during it. Its end counts the keys, at
  warning level when any closed, and names them a row at a time as the tester's other lists
  do; the title says `Watch: closed` or `Watch: none`. Those
  keys are not counted as pressed: neither the count, the Done page nor the ledger takes
  them. Not on a bus the ROM canary did not trust. `LT:Watch` is a fifth hint, on panels 320
  pixels wide or more. `keyboard-watch` closes Q during one watch and nothing in another.
- EI Check decodes the RS-232 card's registers. Where a card answers, the page and the log
  say what `E8` and `EA` read, bit by bit - `CTS`, `DSR`, `CD`, `RI`, `RXD`, and `DR`,
  `TBE`, `OE`, `FE`, `PE` - with `EA`'s bits by the Model I's published programming model,
  which the card's drawing does not settle. Shown, not judged.
- Exp Interface > Port Scan reads every port, `00` to `FF`, as EI Check reads `E8`-`EF` - two
  IN cycles each, in one takeover of about 55 ms with the refresh running - and lists
  the ports where something drives a line, `FF=7F/C0`: on a Model I alone `FF`, with an
  interface and its card `E8`, `EA` and `EB` too. It writes nothing; of the Model I's, the
  interface's and the card's ports only `EB` changes anything when it is read, taking the
  card's received byte, and the screen says so. Shown, not judged: how soon a board answers
  an IN cycle is not measured. It runs with `WR*` held LOW, where EI Check does not: an IN
  cycle's address is never one of the latches at `37E0`-`37FF`. `port-scan-revg` and
  `port-scan-with-ei` run it.
- EI Check tries the interface's write path in both orders, the design's step 5. "Nothing
  answers" at `8000` or `C000` could mean no memory or writes that never reach the chips,
  and nothing told them apart: the interface makes its RAM's `RAS*` and `CAS*` from the
  Model I's `RAS*` through a delay line, so the harness's usual write - `RAS*`, then `WR*` -
  may be a late write there, which a board can lose. Now one cell of each bank is written in
  that order and again with `WR*` low before `RAS*` (the address and data on the bus first,
  only at `8000-FFFF`), read back and put back, and the page says under each bank "Writes
  kept: both orders" - on the 128x64 panels and the 160x128 one only where it says more -
  "WR* first only", "RAS* first only", or "Reads answer, writes do not." where a chip
  answers reads and keeps neither. EI Check also reads `37E8` a hundred times more and
  counts the reads that differ ("100 reads, differ: 0"), and with a Model I writes a marker
  to `4000` and another to `8000` and reads both back ("4000, 8000 apart: Yes"): the
  design's status stability and mainboard overlap. All three are shown, not judged: the
  verdict, the ledger and the report are as before. `ei-check-alone` and
  `ei-check-with-model-i` expect them.
- Bus Check waits for RESET again without the whole check. Run from the main menu or
  Diagnosis, a reset step nobody answered in five seconds - the usual INCONCLUSIVE - could be
  redone only with every other check again, which takes the bus without the refresh and
  drives every line. Now its page says "RIGHT: wait for RESET again. Any other button: the
  main menu." (or "Diagnosis."), its footer `RT:Retry`, and RIGHT takes the reset step alone:
  five seconds with the bus let go, then the verdict from it and from what the other checks
  found, its LED and its mark, in the log `Diag: START reset again`, the step's line and the
  `RESULT`. It is offered again while nobody presses RESET; the evidence is recorded again
  only where `SYS_RES*` is now found held. At start-up every button moves on, as before. A new
  scenario, `bus-check-reset-again`.
- HW Detection soaks its quick probes, the test catalogue's second idea, which 1.6.0 built for
  the RAM suites alone. A fault that comes when the machine is warm, or now and then, showed
  in one quick probe or not at all; the ledger tells a probe that passed and failed as one
  that "comes and goes", and only runs repeated by hand fed it. SELECT on the result (from a menu,
  after a run whose probes the ledger kept; asked twice while a line Bus Check found held
  would be driven) runs the probes lap after lap in one hold of the bus with the refresh on,
  until MENU is held - `Hold M:Stop` in the footer, or the title on the small panels, the LED
  blue. Nothing is detected again and no setting changes. The log has `Detect: SOAK lap 12, 1
  failing` when a probe fails for the first time and `Detect: SOAK laps=4210 failing=DRAM 4000
  bit 3` at the end - never a line a lap - and the ledger what passed and what failed, a
  line each, once, where the ROM canary still agrees at the end. No verdict of its own: the run's
  stays. The page has the RAM soak's summary line, `Soak: 4210 laps, 37 failing (minutes
  0-2)`. `ProbeSoak.h` (host-tested) gathers the laps; a new scenario, `detection-soak`.
- All 1st Char says what the monitor shows: "Same as All @" on a US board, where it said
  "Every cell: 0x00" - a stock board makes bit 6 of video RAM from bits 5 and 7, so the 0
  written reads back as 0x40 and shows an `@`, and with the lower-case modification the 0
  is kept and drawn as `@` all the same (the emulator shows both) - and "Cells: glyph 0x00"
  on a Japanese board, whose eight bits and character generators are its own.
- A run that holding MENU stops says so on the panels without a footer too: while it holds
  the bus, the title of a RAM suite, Cass. Tests, ROM Dump and the Song Player reads `Hold
  M:Stop`, the footer's hint. On the 128x64 and 160x128 panels the hint was the footer's
  alone, and the introduction that said it was cleared as the run began - a 48 KB soak runs
  for hours. ROM Dump's introduction says "Hold MENU to stop." as well, in the five lines it
  had on a 128x64 panel.
- The Song Player says "Power-cycle Model I" after the first song of a visit, played or
  stopped, as every feature that overwrites the Model I's memory does: a song holds the bus
  without DRAM refresh.
- ROM Dump and a memory viewer's dump light the LED blue while they hold the bus, for five
  and up to fifteen seconds, as the tests do; it was off. The takeovers of a few
  milliseconds - a viewer's page, a load of the Screen Mirror - still do not light it. The
  user guide names the keyboard tester's own colours: green as a key first goes down, white
  while one is down, blue while none is.
- The start's screens fill the progress bar while they wait to move on by themselves, as
  the library's own auto-forward does; a button on Target that keeps it there empties it.
- EI Check, EI Writes and a memory viewer's dump move the progress bar while they hold the
  bus, as the other long runs do; the screen stood still for two, seven and up to fifteen
  seconds. EI Check moves it on after the clock and after the status registers. EI Writes
  fills it with the time its run takes, a step between two polls of the motor timer: the
  polls keep their 20 ms - one comes late where a step takes longer to draw, and the next
  are short until the time is made up - so the timer is read as before. A viewer moves the
  bar on before each 1 KB of its region; the dump's lines, its `DUMP BEGIN` and `DUMP END`
  lines, its byte count and its checksum are as before.
- A soak says how far it is on the screen: each lap begins with `Lap 3`, or `Lap 3, 1
  failing`, and the summary has `Soak: 37 laps, 2 failing (minutes 14-52)` under the range.
  The laps, the failing ones and their minutes were in the log alone, and the summary of a
  soak looked like that of one run while its counts added up every lap.
- Diagnosis on the 160 x 128 and 128x64 panels gives its counts of parts by state after what
  the ledger concludes - a swap's verdict, the suspects, what failed and NEXT - and leaves out
  the states no part is in, all but Suspect. The counts took the first eight lines of a
  128x64 panel and pushed the suspects and NEXT onto later pages: the ledger of a Rev G with
  a DRAM chip stuck takes seven pages there, where it took eight. The larger panels and the
  log are as before.
- EI Writes' SELECT changes the answer about the loopback plug on the page that asks: a line
  under it says `Plug fitted: Yes`, where the whole page was printed again - four pages on a
  128x64 panel - and a RIGHT that had asked asks again. Once the page is read, what it adds
  clears a full page instead of waiting for a button, so that a press answers rather than
  only turning a page. The footer says `RT:Start`, as the page's "RIGHT twice: start" does,
  where it said `RT:Run`.
- The keyboard tester's matrix names its rows `A0`-`A7` and its columns `D0`-`D7`, the
  address and data lines the Done page names, where it showed bare numbers.
- The memory viewers jump a KB: SELECT to the next 1 KB boundary, LEFT to the one before,
  round the region, one page and one takeover each. A 128x64 panel shows 16 bytes a page, so
  48 KB of DRAM were 3,072 presses of DOWN from end to end, each taking the bus. The footer
  says `SEL:+1KB` from 320 pixels wide, as a fifth hint; LEFT is in the user guide.
- On a 128x64 panel a viewer's line has its characters beside the hex, its address without
  the colon - `4000 52 45 41 44 READ`, the 21 columns exactly - where it showed the hex alone:
  the video RAM's `READY` and the ROM's strings can be read there. The colour panels' lines
  and the dump are as before.

- The harness reads what is typed on the serial port, a character at a time between two
  runs of the screen's work (`SerialCommands.h`): it read nothing, and a support session had
  to reach About's RIGHT for the report. `r` writes the system report, the same function; it
  is answered only while a menu is shown and the harness holds no bus - the report is the
  deepest the stack goes, and the keyboard tester holds the bus from start to end, Signal
  Gen leaves `TEST*` LOW in its menus - and otherwise with `Serial: busy, r answers in a menu
  with the bus released`. `?` writes `Serial: r writes the report (in a menu, bus released),
  ? lists the commands`. Any other byte - a line's end, what a terminal sends as it opens -
  is passed over, and so is what comes in while an answer is written: one answer a burst.
  No command takes the bus, drives a pin or changes a setting (constraints section 6). No
  byte of RAM: the receive buffer was there. Uploading into the Model I's memory stays
  open (TODO.md).

- A TESTMod row in the main menu, after Board Rev: `Unknown` at the first start, SELECT
  steps it to `No`, `Yes` and back. The harness cannot see the fix (the library's
  `docs/TESTMod.md`), so the row is what you say. The user guide's TESTMod section says
  what Yes changes.
- The settings outlive a reset. Board Rev, the DRAM size chosen and TESTMod were RAM only,
  forgotten when a terminal opened the serial port; they are kept in the EEPROM now
  (`SettingsStore.h`, the layout of `docs/architecture/roles-and-modes.md`: magic, version,
  crc8), read before the first screen and applied through their setters - each logs what it
  changes - and written from the main loop once one has changed and no bus is held, only
  the bytes that differ, with `Config: EEPROM written, 2 bytes`. A block that does not check out is
  said in one line, `Config: stored settings invalid (crc), not used`, and not used. Target
  and the lower-case modification still start afresh.

- What the tests found outlives a reset (`StoredResults.h`): the evidence, the results, a
  swap, HW Detection's boards and Bus Check's pairs, as `Globals` holds them, behind the
  board they were found on and the generated tables' hash. Diagnosis offers them after a
  reset - RIGHT keeps (`M:Back LT:Forget RT:Keep`), MENU leaves the question for the next
  visit - where they would change the session's and the boards are the same; else the
  session's are stored over them. Target and the lines Bus Check found held are not kept.
  The swap page's "Leave the harness on: it remembers what failed." holds after a reset too.

- Run all from Diagnosis (`RunAll.h`; the test framework's run-all in its smallest form,
  `docs/architecture/test-framework.md`, "As built"). SELECT on the ledger's page, where no
  swap is offered (`SEL:All`, "SELECT: run all tests."), opens the test NEXT names as RIGHT
  does; once its verdict has landed its page counts down five seconds - the bar, `Hold
  M:Stop` in the footer, on the 128x64 panels in the title with "Next screen in 5 s" - and
  leads back as its MENU does, and Diagnosis opens the next. It runs only with TESTMod Yes
  (constraints, section 1: an unattended run of takeovers needs the fix); with No or
  Unknown "Run all needs TESTMod Yes, in the main menu." and nothing opens. It stops at the
  first FAIL, at MENU on a test's page or a run MENU stopped, before the Keyboard tester and
  EI Writes, before a test it has run already, and where the held-line question asks - a
  run never gives the second press - each with the page's last line, "Run all stopped at
  DRAM Tests (fail).", or "Run all: done." where nothing is left to ask. A RAM suite starts
  by itself in a run: RAMTestSuiteConsole's rule that it never does, and the guide's, now
  say "except in a run of all tests from Diagnosis". Pages of results that wait for a button
  wait for their time too while a run goes on. The run is kept in the EEPROM beside the
  results, at `0040`: after a reset Diagnosis asks "A run of all tests was cut short: RIGHT
  continues, LEFT forgets it." before the stored results - RIGHT keeps them and goes on from
  the test the reset cut short, LEFT forgets the run alone. 2 bytes of RAM.

- The Welcome page shows what the start found kept (`WelcomeConsole`, which takes
  `loadStoredSettings()`'s answer): `Kept: board Rev G, DRAM 16KB, TESTMod Yes` under the
  version on the colour panels, in the blank line that was there; "Settings invalid." in
  that line - in the version's on the 128x64 panels - and "Any: start. MENU: main menu." for
  the countdown, which does not run. A first start, with nothing kept, is as before. A
  revision kept from another machine meets HW Detection at the start, which says it does
  not fit.

### Report and log format

- The report's ledger has its map lines. 1.6.0 ended every ledger with a `Ledger: map` line
  for each board of its table, and said the report's did too; only the Diagnosis screen's
  had them. The report, the text a support request carries, now writes the ledger as the
  screen does, map lines last - on a 128x64 panel, which has no map, the only way to the
  board's picture. `scripts/diagnosis/replay.cpp` called every report with a table "differs
  from the log", the answer that means the tables or rules changed; it now replays a report
  of 1.6.0 to 1.7.0 without the map lines, as logged, and says so.
- `scripts/diagnosis/replay.cpp` refuses a ledger it cannot read, says why, and exits 2. An
  evidence line that lost a digit in the capture read as other evidence - "differs from the
  log" - or as none, and three lost read past the end of the line; a log of 1.3.0 to 1.5.x,
  whose sets of probes are 32 digits, was said to have no evidence lines; and a swap naming a
  part past its table was read from beyond the table. It now names the set and its length,
  or says that the log is of 1.5.0 or earlier and that version's tool replays it, and it does
  not replay an earlier ledger of the log in place of the last.
- `scripts/diagnosis/replay.cpp` says what it replays: the firmware and build the log names
  before the ledger beside this tree's version (`log: firmware 1.7.0 build 0c36106; this tree:
  1.8.0`), the ledger's `BEGIN` line, and a warning where a later ledger is cut off before its
  `END` or the evidence is cleared after it - it took the last whole ledger without a word,
  one the session could have gone past. Evidence of another firmware's width exits 3 and
  names the tag or commit to build the tool from, where it read as a garbled line or only as
  "1.5.0 or earlier". A difference shows the first pair of lines that differ, with its line in
  the log, before the whole block.
- `scripts/dump/dump2bin.py` turns the dumps in a log back into bytes, as their format was
  made for: it checks each dump's addresses, its count and its 16-bit sum, writes one `.bin`
  file for each whole dump, names one that was stopped or skipped, and with `--compare` holds
  the bytes against a known image - a data bit stuck at 0 or 1, and an address line whose
  flip explains every difference. Nothing read a dump back before: a line garbled in the
  capture went unseen, and so did a ROM that differs from its image only in a line.
- A soak stopped in its first lap keeps what its passes counted. MENU drops the lap it
  stops, and in the first lap that was everything: passes that had FAILed were followed by
  "Wrong reads until then: 0", no chip lines and `RESULT ABORTED ... errors=0`. With no lap
  to give a verdict, such a soak now ends as any stopped run does - no verdict, the counts
  kept chip by chip. A later lap is still dropped, and the log now sums what it found
  (`VRAM: SOAK lap 3 dropped, stopped errors=0`); the RAM suites' `START` line ends with
  `soak=Yes` or `soak=No`. A new scenario, `ram-soak-stopped-first-lap`.
- Signal Gen moves and logs only an address it drives. With Addr set to Float, asserting
  `WR*` or `RAS*` still "guarded" the value the row kept and logged `SigGen: address moved
  from 37E5 to 3800`: the record of what was driven described a bus the harness did not
  drive. An address that floats is left as it is, and guarded once a pattern drives it.
- A start without a reset is heard again when it comes while a log line is being sent. A
  jump to address 0 - a call through a null pointer, a stack run into the heap - left the
  serial port's transmit interrupt on, which then moved the emptied buffer on by one byte,
  and the restarted harness waited at its first log line for room that never came: the bus
  let go, but nothing on the screen or the port until a reset. The start now switches the
  serial port and the I2C port off first, as a reset does. A new scenario,
  `restart-while-sending`, jumps in the middle of a line, just after one and inside ROM
  Dump's stream; each hung before.
- A memory viewer logs each page it shows, at the debug level, once it has let go of the
  bus: `ROM: viewer page 01D0`. With it the bench sees that the first press after a page
  turns the page: lost on library 1.4.0 (1.3.0), it is not with 2.2.1, and
  `memory-viewers` - on the ST7796 and the two 128x64 images - and `long/ei-single-viewer`
  no longer press once more to make up for it. TODO's item is closed.
- The report's results are two lines, `Report: busCheck= detection= dram= vram=` and
  `Report: rom= eiCheck= eiRam=`, where they were one: a program or a search that reads the
  report looks in both. The one line was 105 characters in the conventions' own example and
  up to 145, against the log's limit of 100 (conventions 3.3); each half now stays within it
  with every word `INCONCLUSIVE`. Three more lines are shorter: Bus Check's Rev A line ends
  `(read high=... low=...)`, where it said `stuckHigh=` and `stuckLow=`, EI Check's status
  line `, not judged`, where it said `(shown, not judged)`, and its clock line `high=`, where it
  said `highLines=`. An oscilloscope snapshot with all twelve control lines LOW stays at 103
  characters, now written down as the third kind of line longer than 100, beside the ledger's
  evidence and map lines. `scripts/diagnosis/replay.cpp` reads only the ledger, and replays
  a report of either form.
- On a 128x64 panel a verdict is in the log before a page waits for a button. Library 2.2.1
  holds every line written while a full page waits, and such a page holds five lines: an
  aborted Bus Check, ROM Detection, HW Detection opened from a menu, EI Check and EI Writes
  printed their results first, and their `RESULT` line - with ROM Detection's LED and the
  mark beside its row, and Diagnosis's `Swap: offered` and `Ledger: clear asked` - came
  only once the operator had turned the pages. Each now sets the LED and the mark, keeps
  its evidence and writes its lines, in the order they had, before it prints. ROM
  Detection's LED changes before its result appears. Target, and Bus Check on an
  interface's outward connector, write theirs before their text too. A new scenario,
  `verdicts-before-pages`, in the OLED set.
- EI Writes' `RESULT FAIL` says `none` for a check that did not run: `registers=none` where
  the controller refused and its registers were not written, `printer=none` where no
  loopback plug was seen. Both said PASS, and a reader would clear parts nothing had tested.
- A RAM run the ROM canary makes INCONCLUSIVE logs its chip lines as warnings,
  `[WARN] VRAM: Main board bit 3 (Z45) errors=...`: they were errors, and a search for
  `[ERR ]` blamed a chip for a takeover the harness does not trust. A run stopped with MENU
  keeps them errors - its counts are real reads. A new scenario,
  `ram-chip-lines-inconclusive`.
- ROM Detection's write check writes no second `RESULT`. Refused the bus, SELECT after a run
  logged `ROM: RESULT SKIPPED bus not available` beside the run's own verdict and switched
  the LED off; it now logs `ROM: write check not run, bus not available`, a warning, and the
  run's verdict, LED and mark stay. SELECT and `SEL:Writes` are offered once a run has taken
  the bus: after a refused run SELECT tried the bus again. Conventions 2.1 no longer says
  that `showBusRefused()` clears a refused run's mark: the screen does.
- Three `RESULT` lines say why, and two `START` lines where. Bus Check's ends with `stuck=`
  (how many lines were found stuck), `release=` (TEST*'s release) and `reset=` (the reset
  check, `none` where there is no Model I to press RESET on): `inconclusive=1` alone did not
  tell a stuck line from a RESET not pressed. ROM Detection's `INCONCLUSIVE` ends with
  `, ROM canary` where the takeover is not trusted, as the RAM suites' does. An inconclusive
  HW Detection writes `Detect: inconclusive: lowerCaseProbe= dramScan= canary=` before its
  `RESULT`, each part's own verdict. `Detect: START` and `ROM: START` carry the target and
  the board, as the other tests' do, and Detect's `from=boot` or `from=menu`. Conventions 3.1
  says which runs write `RESULT SKIPPED` without a `START`: those that cannot begin.
- Lines that were missing. Clearing the ledger with nothing recorded but the marks beside the
  rows - after the cassette tests, which keep no evidence - writes `Ledger: cleared`, as a
  change of Target then does too: the marks went without a line. A viewer's dump that is
  refused the bus or has no DRAM size writes `DUMP SKIPPED` and why, as ROM Dump does, and
  takes the bus under the viewer's name (`Bus: not taken (ROM viewer)`), not "memory dump".
  A second record on the keyboard's Done page logs `Keyboard: recorded already, once a
  session` - on the 128x64 panels, which draw no notification, the press left no trace.
  The cassette tests' `START` ends with `experimental=1`, as their screen says. Leaving
  Advanced with `TEST*` LOW logs `SigGen: TEST* = HIGH, bus released on leaving` and, where
  TEST*'s row has not shown it yet, the power-cycle caution.
- A screen that drives a line Bus Check found held says so, once a Bus Check:
  `Bus: A12 found held, driven by video menu`. The screens that read a little - the video
  menu, a viewer's page, ROM Detection, EI Check, Target - take the bus without asking first,
  and nothing in the log said a held line had been driven. The mark that it has been said is
  a spare bit of the held lines' record: no RAM. A new scenario, `held-line-driven-once`.
- A RAM run whose takeover the ROM canary distrusts from its start logs its pass lines as
  warnings too, `[WARN] VRAM: Checkerboard normal errors=...`, and a soak's failed laps and
  the check of two values with them; the chip lines were warnings already. A canary that
  changes only by the end cannot reach back to lines already written: the `RESULT` says it.
- The keyboard test's lines have one key for each value: `Keyboard: RESULT FAIL passedRows=
  passedColumns= deadRows= deadColumns=` (and `PASS passedRows= passedColumns=`), where the
  line said `rows= columns= dead rows= columns=` - `columns=` twice, and a key with a space -
  and `Keyboard: done asked, unseenRows= unseenColumns=`, where `rows=` and `columns=` meant
  the lines with no key seen. A program that reads these lines reads the new keys.
- Choosing, in the oscilloscope's pop-up, the option a setting is at logs `SigGen: Data Step
  restarted, 1s chosen again`, where it logged the setting as if it had changed.
- Diagnosis does not log the whole ledger again when MENU leaves its Clear or its Swap page:
  the ledger has not changed, and the log has it from a moment before - twenty lines and
  more, map lines of about 120 characters among them.
- `Detect: DRAM 16KB`, as conventions 2.2 write a size and as the same run's `RESULT` line
  does (`dramDetected=16KB`), where it said `16 KB`. The RAM suites name their screen in the
  `Bus:` lines, `Bus: ROM canary learnt (DRAM Single)` - they named their log tag, `(DRAM)`,
  which did not tell DRAM Tests from DRAM Single, where every other screen names its test.
- The boot line names the library's commit after its version: `Boot: build 0c36106
  (PlatformIO), library 2.2.1 75512219b9c1` - one version of the library can be two
  commits, and only the report said which, which a harness that never reaches About does
  not write. A build that was not given the commit says `unknown` there, as the report does.
- The conventions and the user guide describe the log as the firmware writes it: the
  keyboard test writes its `RESULT` when its Done page records - conventions 3.1 said it
  never did - and Shield Test writes what it saw and no verdict, where the guide said every
  test writes `START` and one `RESULT`. A mask narrower than a byte has the digits its lines
  need (`drives=F`), and Bus Check's stuck masks have four on every bus; `Config:` also
  carries the Rev A caution shown before the setting changes; and a log call needs about 330
  bytes of stack, 370 with a packed format, measured on the bench - not the 520 to 600 that
  conventions 3.3 gave.
- The report counts the session's takeovers of the bus: `Report: takeovers=2 refused=0 raw=1
  canaryUnstable=0 canaryChanged=0 retries=0` - those through the guard every screen takes
  the bus by that got it and those refused, the `TEST*` Bus Check and Signal Gen assert
  themselves, the ROM canary's verdicts that distrust a takeover, and the takeovers tried
  again after one (Verdicts, above). The bus design asked for them, so that a clean run on a
  machine without the TESTMod fix can be told from a lucky one; nothing counted them. They
  count from start-up: clearing the ledger keeps them.
- The report says what the session learnt. `Report: held address=0000 data=00 control=0000
  dramChosen=No`: the lines the last Bus Check found held, which make the screens that drive
  them ask twice and which clearing the ledger keeps, and whether the DRAM size was chosen by
  hand, which HW Detection then leaves alone. `Report: picture=right fits=Rev G or
  Japanese`: the answer on Test Screens, and the boards that fit what HW Detection saw, the
  hint Diagnosis shows. `Report: romSet=LII v1.3`: the ROM set the last ROM or HW Detection
  recognised. Each was kept, or logged once, and the report had none of them: it could not
  say why a screen asked twice, why `dramSize=` differed from `dramDetected=`, whether the
  picture was found wrong or not looked at, or which Board Rev to set.
  The hardware-variant form asks for the start's `Detect: revision hint` and `Target: ras=`
  lines as well.
- The lines Bus Check finds following each other reach Diagnosis and the report. They were
  logged as Bus Check ran and lost when it closed: with D3 and D4 bridged its own probes
  pass, HW Detection's then fail on bits 3 and 4, and the ledger suspected the chips on those
  bits and never named the bridge. The count and the first two pairs are kept (6 bytes) and
  said, not judged - no part of the ledger is a bridge, and none gates a test: Diagnosis
  shows "LINES THAT FOLLOW EACH OTHER (Bus Check, not judged)" after the ledger, its log
  `Ledger: bridged D3 D4` at warning level with the evidence, whose line counts them
  (`bridges=1`), and the report `Report: crosstalk=D3 D4` (`none`, `not run`). A Bus Check
  that does not get to the check, and clearing the ledger, forget them. A new scenario,
  `ledger-crosstalk-bridge`.
- The report keeps a test that was skipped or stopped: `dram=aborted`, `rom=skipped`, where
  both read `none`, as for a test that never ran - the failure a report that leaves out what
  it did not run was to avoid. The menus' marks, the LED and the ledger take them as no
  result, as before.
- A start without a reset says so. The firmware that runs away to address 0 starts again
  with its registers as they were; since 1.7.0 it lets the bus go first, but its log looked
  like that of a restart by the serial port's DTR or the Mega's RESET, and nothing kept the
  difference. Before anything else it now notes whether Timer 0 runs - `init()` starts it, a
  reset stops it, and the Mega's bootloader does not start it - and whether the refresh
  interrupt was on, the bus held: a warning after the first two lines, `Boot: started without
  a reset, the bus was held - a firmware fault, report it with the log above`, and in the
  report `startedWithoutReset=Yes` at the end of `Report: freeRam=`. No byte of RAM: the
  processor's register GPIOR0 keeps it until the next reset. `restart-without-reset` expects
  both; `boot-revg` never sees the warning.

- `Report: runAll=idle|running|done|stopped-<why> testMod=Unknown|No|Yes`, a line of its
  own after `charGen=`: where Diagnosis's run of all tests is - `stopped-fail`,
  `stopped-menu`, `stopped-operator`, `stopped-held`, `stopped-again` - and what the operator
  says of the TESTMod fix, which a run needs. The run's lines carry a new tag: `RunAll:
  started`, `[WARN] RunAll: refused, TESTMod is not Yes`, `[WARN] RunAll: stopped at DRAM
  Tests (fail)`, `RunAll: done`, and after a reset `RunAll: offered`, `RunAll: continued` or
  `RunAll: forgotten`; `Config: stored run invalid (crc), not used` where its block does
  not check out. `Config: TESTMod No -> Yes`, `Config: stored settings applied`,
  `Config: stored settings invalid (...), not used` and `Config: EEPROM written, 2 bytes` are new
  lines, and `Bus: not taken (<who>), WAIT* is LOW: the Z80 cannot let go`.

- `Ledger: stored results offered`, then `Ledger: stored results kept` or `Ledger: stored
  results forgotten`, before the ledger, are new; so is `Config: stored results invalid
  (tables), not used`, where the stored results are of other generated tables (or `magic`,
  `version`, `crc`).

- The keyboard tester calls the left-arrow key `LT`, as the shield calls its left button,
  where it said `LF` beside `RT` - in a log, `Keyboard: key LF down` read like a line feed.
  Every line that names that key changes: `Keyboard: key LT down (row 6, col 5)`, its `up`
  and `WATCH` lines, and the rows of keys not pressed or closed, `ENT CLR BRK UP DN LT RT SP`.
  The tester's picture of the keyboard says `LT` too.

### Host tests and checks

- The host tests compile with glibc: three headers named a constant `CHAR_WIDTH`, which
  glibc's `<limits.h>` defines as a macro, and CI's host tests stopped there. The size-1
  font's glyphs are `GLYPH_WIDTH` and `GLYPH_HEIGHT`; `scripts/check.sh` rule 24 refuses an
  identifier named after a limits macro of C2x or POSIX.
- Host-test assertions that could not fail can now: the RAM suite's first-fault check counts
  the passes that find its stuck bit, the ledger's "alone" and "not explained" are asserted,
  the Target test asks on its own signs, the console's line widths are tied to the lines
  they come from, and the text builder's overrun guard is a byte it would really reach. A
  misspelt part in a fault-table test fails it instead of matching nothing, and an
  assertion in a loop names its case.
- The board model's tests: a fault is put on a part looked up by a checked name
  (`test/support/PartLookup.h`), so a misspelt reference fails the test instead of putting
  the fault nowhere; the counters, the one-shot and the floppy controller are each shown to
  find no edge at their first look; every element of the six generated boards has the pins
  its kind is read at (`scripts/boardsim/test_parts.py`); the one-shots' periods are checked
  as the generator wrote them - 1,800 ns, and the motor timer's 2.97 s held as 3.00 s; and
  the interface's tables keep the open inputs of its three CMOS chips, and only those, in
  the class that fails nothing.
- The board model stops, saying what it was asked, where a call names a part the board does
  not have - `part()`'s -1 for a reference it does not know: a fault put on it went nowhere,
  and out of its socket wrote one byte before the list of parts. A loop through a
  flip-flop's own preset and clear, which never comes to rest, is reported as a loop of
  gates is, with its part; it hung the model, and would have hung the fault tables'
  generator on such a fault. Every result that settled is the same, and so are the tables.
- The layout tests - the keyboard tester, the oscilloscope and its bar, the video mirror,
  the Help page, the board map and the boot logo - take every panel and the areas the
  library lays out on it from one table (`test/support/Panels.h`), copied from library
  2.2.1 and held to it by `test_panels`. Several kept the areas of an older library, one
  a 128 x 160 panel there is not, and the board map's those of a layout it no longer
  draws; the 320 x 170 and 160 x 128 panels are tested as they are. `scripts/check.sh`
  rule 5 fails when the library pin moves until that table names the new commit.
- The generators' checks name the right next step: a board map that differs names
  `gen_board_map.py`, not the hour-long `gen_dictionary.py`; every generated file that
  differs names its generator and each step after it, down to
  `generated_manifest.py --write`, and a changed generator script is told so in its own
  words. `gen_dictionary.py --check` and `--full-check` name that step too, and the hour
  the tables take; the tools it builds, `faults` and `verify`, print their usage where a
  command line they cannot read - a share of 0 - ended them without a word.
  `gen_board.py --check` fails where the manifest cannot be compared - a board file or the
  manifest missing - where it passed. `scripts/emu_facts.py` checks all ten of its facts
  again: the emulator took the first call for the value of a bare `--lowercase` and stopped
  it after two.
- `scripts/check.sh` sees every form of what it guards. Rule 7 checks the formatting of the
  sources under `M1TestHarness/screens/` and of the fault tables, which the shell's own
  expansion of its patterns had kept from it (one header was not formatted). Rule 12
  refuses the library's name for pin 39, `PIN_DETECT_5V_NUMBER`. Rule 14 refuses a
  `setLEDColor` with a colour and an intensity, which reaches the refresh timer as three
  channel values do, and finds three values with a cast among them or over several lines,
  Timer 2's registers set a bit at a time, a `writeTEST` with `0`, `false` or a choice of
  `LOW`, and `begin( 2 )`. Rule 20 checks the words after a refused level, and the title a
  refused screen opening names.
- CI fails any display's Arduino IDE build on a warning in the sketch's own files, not only
  the ST7796's: the 128 x 64 panels compile code of their own in place of the board map,
  which no leg held to it. All nine build without one.
- `scripts/check.sh` rule 25 ties the heap-and-stack figures together. Every `ram used
  below` of the bench's scenarios has to be `scripts/size_check.sh`'s `HEAP_STACK_MOST`,
  3,272 B, by which the static budgets are computed, or, on the board map, which only the
  colour panels have, its newly named `COLOUR_FLOOR` less `INTERRUPT_FRAME`, 4,032 B: a
  figure raised in a scenario and not in the budget left the OLED images short without a
  word. The rule also wants each scenario to have a refresh step or the comment why not.
  `size_check.sh` names the three scenarios, says which display its usage takes, and gives
  the same figures as before. Measured again: the board map needs 2,118 B of heap and stack,
  Screen Mirror 3,256 B, the most.
- `scripts/log_normalise.py` compares two logs of the bench with what differs from one image
  to another masked - the build id, the library's commit, free RAM and `minFree`, the
  uptime, how long the firmware took - and `scripts/check.sh` rule 13 runs its tests with
  those of the trace comparison. CONTRIBUTING says how a change that must not change what
  the harness does is shown: the same trace of every line and the same log, before and
  after it.
- A PlatformIO build given one of the two build ids takes the other from
  `scripts/build_id.py`. The header it writes was included only where the firmware's id
  was not given, so `-DHARNESS_BUILD_ID` alone reported `libraryId=unknown`, and
  `-DHARNESS_LIBRARY_ID` alone defined the macro twice, which `-Werror` stops. The header
  now defines each in its own `#ifndef`, and `M1TestHarness/BuildId.h` includes it
  wherever it is found. `scripts/test_build_id.py`, which `scripts/check.sh` rule 13 runs,
  puts the script's header and `BuildId.h` through the C++ preprocessor for every way the
  ids are given. Builds that give neither or both are unchanged.
- `scripts/check.sh` rule 20 reads every log line's format. It read only a format written
  as the first argument of the call: a format chosen with `?:`, held in a name, passed to
  `logByOutcome()` or handed on by a function of the harness's own - about twenty calls, the
  verdicts of Bus Check, HW Detection, ROM Detection, the cassette tests and EI RAM among
  them - was never checked for its tag or its verdict. It now reads each of them, names a
  format it cannot find the text of, and checks two things more: a line is at most 100
  characters with every value as short as it can be, the ledger's evidence and map lines
  excepted; and a verdict that a line names is written at its level (conventions 3.2) -
  which moves EI Writes' `RESULT INCONCLUSIVE` for a write not on its list, a line no run
  reaches today, from `[ERR ]` to `[WARN]`. `scripts/test_check_log.py`, which rule 13 runs,
  plants a line of each form and one that breaks each rule. `logByOutcome()` now refuses a
  packed text among its arguments when it compiles, as the other packed calls do.
- `scripts/check.sh` rule 20 holds what a scenario expects, waits for and counts to the
  firmware's formats, as it held what one refuses: a line reworded fails there, not only
  when its scenario runs - for the long set, once a week. The texts put together at run
  time - a cassette step's line, a ledger heading with its parts, the board map's link, a
  dump's line, the oscilloscope's title - are named with where they come from.
- `scripts/check.sh` rule 17 holds the menu table of the conventions (section 2.3), which
  is binding and written by hand, to the bench's table of menus, as it holds that one to
  the firmware: the Exp Interface row had been without EI Writes since 1.6.0, unseen. The
  conventions now list it, the keyboard tester's `Keys: Done` and `Keys: No bus` titles,
  and the nine tests the ledger keeps, which all take their names from its table:
  Keyboard kept a copy of its own.
- `scripts/check.sh` says what failed. Its last line, which CI's step summary repeats, names
  the rules that failed as it named those skipped: `28 ok, 0 skipped, 1 failed (6).` Rule
  11 - fault tables older than their sources, whose hash is of their bytes, a comment
  included - names the sources changed since the commit that last wrote the tables, where
  the history has it, and says that writing them again takes about an hour on all cores and
  that a change not meant for the tables can be undone instead. Rule 4 says how many lines
  it left out; rules 1, 17 and 21 name all they check; the header names `boardmap`, rule
  22's word for `CHECK_REQUIRE`, as CONTRIBUTING now does. `scripts/check_menus.py` names
  the first row in which two lists of a menu differ, where it printed both whole, and a file
  it cannot read or no longer finds its markers in, where it stopped with a traceback.
  `scripts/trace/compare.py` says what it found nothing to compare in: no kind of cycle
  often enough with pulses the capture resolves, and no figure but `TEST*`'s.
- `scripts/check.sh` rule 26 holds the firmware's texts to the conventions' words, as rule
  20 holds its log lines to theirs: no string of `M1TestHarness/` may use a word the table
  of section 2.1 rules out - "Model 1", "M1", "motherboard", "Hi-Z", "Enabled", `TEST`
  without its `*`, and the others - matched whole and case-sensitively, so that the
  library's `Model1` and `M1Shield` pass; and no sentence ends in "!" (section 2.5). The
  words are read from the table, so a row added there is checked at once. It found Target's
  "own bus connector"; the song "Oh! Susanna" keeps its title, named in the script with
  why. `scripts/test_check_texts.py`, which rule 13 runs, plants a text for each word.
- `TEST*` is asserted and let go raw in one place, `assertTestPin()` and
  `releaseTestPin()` in `BusScope.h`, which the bus check and the signal generator call
  where each wrote the pin's two registers itself. `scripts/check.sh` rule 14 allows
  `assertTestPin()` only in those two, the raw holds constraints section 5 lists, and the
  writes that hold the line - `writeTEST(LOW)`, `configWriteTEST(OUTPUT)`, and a `drive`,
  `write` or `config` of `ControlLine::TEST`, which it could not see - only inside the
  helpers. The takeover canary's host tests now run the firmware's own reads:
  `BusCanary::check()` hands out the two readings the log names.
- The second press the harness asks for - Board Rev's Rev A, EI Writes, the keyboard
  tester's reset, a line found held - is one decision, `ConfirmWindow::press()` in
  `Timing.h`, and `test_timing` runs it: the first press asks, a button while the question
  is open answers it, the stick that asked and is still pushed does not, and a press once it
  has lapsed asks again. Signal Gen and the oscilloscope ask theirs through one function too.
- The host test programs follow one skeleton, which `test/README.md` ("Writing a test")
  shows, and include the project's headers by name. The code the ledger's replay shares with
  its test, `LedgerReplay.h`, is in `test/support/` now: `scripts/diagnosis/replay.cpp`
  builds with `-I M1TestHarness -I test/support`.
- Four rules of the binding documents that no check held now have one. `scripts/check.sh`
  rule 27: under `screens/`, which the Arduino IDE compiles as one file, a `#define` is a
  header's guard or `#undef`ed after it in its file (constraints section 11) - Screen
  Mirror's window flag is a `constexpr` now. Rule 28: every header is guarded by its file's
  name, as conventions 1.5 now spell it (`EdgePin39.h` is `EDGE_PIN39_H`, and
  `arduino_ide_includes.h` has a guard). Rule 29: only `M1TestHarness.ino`, which lets the
  bus go, writes ports A, C and F (constraints section 8). Rule 17 holds every title to its
  13 characters (conventions 2.3): each screen's name and each text `setTitleF()` sets. The
  images are the same: Screen Mirror's flag and the guards change no byte.
- `scripts/check.sh` rule 30 holds the fault tables' list of sources to what their tools
  include, as the compiler finds it: four headers were compiled into the tables and not in
  their hash - `test_types.h` and the Rev A, D and E boards - so a change to them left the
  tables passing rule 11. They are listed now, with the formatter the tables are written
  through, and the tables are the same but for the hash. `gen_dictionary.py --check` names
  `SettingsStore::TABLES_HASH` among the steps after a run.
- The board model has the Japanese board: TEC 20, from its schematic netlist (TEC 50's is
  the same board), with the ALPS keyboard on the Tandy-to-TEC adapter. `test_boardsim_japanese`
  holds it to what the reference says of the board and to what the firmware's Japanese rules
  rest on: all eight bits of video RAM stored, ROM socket D at `3000` and nothing from `3400`,
  the 4.7k pack holding the data lines high under `TEST*` and giving way to a LOW, ground on
  pin 39, and a healthy board failing only what the pack makes - none of which the ledger
  keeps on a board set to TEC. No table of parts is computed for it, and the fault tables
  are the same but for their hash. `scripts/generated_manifest.py` holds its two files,
  `BoardJap20.h` and `BoardKbAdapter.h`, with the other boards, so that rule 19 sees a hand
  edit of them.

- `test_ledger_replay` has five tests more: the firmware read from the boot's and the
  report's lines, this tree's version, another firmware's evidence with the tag or commit to
  build from, a later ledger cut off and a later clear, and the first difference first.
- `scripts/dump/test_dump2bin.py`, which rule 13 runs, writes a log as the firmware writes a
  dump and turns it back into its bytes; then garbles a digit, loses a line and a byte, and
  plants a data bit and an address line stuck, and each is named.
- `test_serial_commands` holds the serial port's answers to every byte in every state: `r`
  writes the report only from a menu with no bus held and is busy in the other three, `?`
  lists the commands in all four, and the 254 other bytes - a capital R, a line's end, NUL
  and FF among them - answer nothing.

- `test_settings_store` holds the EEPROM's blocks to their layout: every setting comes back
  as stored; a blank EEPROM is absent, not invalid, and so is a block whose first byte was
  erased; another magic, another version, any bit changed (the crc8), a value out of range
  and results of other tables are each refused with their reason; only the bytes that
  differ are written, counted by a fake EEPROM; and the tables' hash the store keeps is the
  one the generated tables carry.

- `test_run_all`: a run opens what the ledger names, stops before the Keyboard tester and
  EI Writes, at the first FAIL of the run (not one from before it), at MENU - a run MENU
  stopped, or MENU on a test's page - before a test it has had a verdict from (a ledger that
  asks round and round stops at the second time), and is done when nothing is left; a
  verdict counts only in a run; the report's words. Its block: a run going on comes back
  offered with what it had done, one that ended offers nothing, a blank EEPROM has no run,
  and a block with any bit changed, another magic or another version is no run, with its
  reason.

- `test_stored_results`: the results come back as stored, with their boards; results of
  other tables, damaged or of another version are not read; into a session that found
  nothing RIGHT puts exactly what was stored; the probes of both count; what the session
  found itself - a result, a swap, its Bus Check's pairs, its answer, its HW Detection -
  stands; keeping twice is keeping once; and the offer is made only where it adds something
  and only on the boards they were found on.

- `scripts/size_report.sh`, which CI adds to its summary, lists every symbol the start-up
  copies from flash into static RAM but the tables of virtual functions, so that a table of
  constants without `PROGMEM` shows. Three had none - the DRAM menu's sizes and two of the
  probes' patterns, 20 B - and are read from flash now.

- `test_ledger_tables` holds which table each board revision and target is judged by -
  ten revisions by six targets, the Rev D/E table only for a Model I or a target not looked
  at yet - and that only the tables of the Rev G and the interface have a map. The Rev D/E
  table hangs together and judges the Rev D's model in `test_fault_dictionary`,
  `test_diagnosis` and `test_ledger_tables`; `test_settings_store` holds the tables' hash to
  it too. `gen_dictionary.py` refuses a machine whose sheets of evidence its main board does
  not have, before it runs a fault.

### Simulated bench

- `sim/run.sh` takes `--build` anywhere among its options, and exits 2, not 1 - "could not
  start" - when simavr or the bench cannot be built; its sanitizer example adds
  `-fno-sanitize-recover=all`, as the host tests' sanitizer build has it. The bench refuses
  an unknown option instead of reading it as a scenario, and a malformed step names the
  numbers it takes (`run: <ms 1-3600000>`). A fight on a line the scenario does not exempt
  says how often, how long in all and the last log line before the first one; a refresh or
  RAM figure that fails says the limit asked. `sim/bench.cpp`'s header no longer repeats the
  steps, a list that had lost `ram used below`: it points to `docs/simulated-bench.md`, which
  no longer counts Cassette among the menus missing from the table.
- The bench's own test (`sim/selftest.sh`) has 29 more malformed scenarios, one for each
  refusal of a scenario's words that had none: a target named twice or wrongly, the
  crystal, screen, fault, reset, run, rules, fights, refresh, ram, plug, select and refuse
  steps, a trace in which nothing moved. A scenario that fails before the firmware has run says the heap and the
  stack were not measured, where it gave a figure of over 4 billion bytes, and a
  `ram used below` asked then fails for that reason.
- The bench's rule `shared-line-high` judges `TEST*` as it judges `INT*` and `WAIT*`: the
  pin an output driven high for more than 100 us breaks it (constraints, section 22). The
  fights library 1.4.0 left room for are gone: `test-held-low` allowed the harness 30 s of
  driving `TEST*` against the held line, which nearly cancelled its own check, and 22
  scenarios 100 us of `INT*`; library 2.2.1 drives neither high, and every one of them
  now asks for no fight at all.
- The bench judges the DRAM refresh by time in every hold that arms it, however short: a
  keyboard scan or a viewer page whose refresh interrupts kept off starve now fails
  `refresh below`, where only holds that had swept every row were measured. A hold that
  disarms its refresh on purpose - the song player, for the pitch of its notes - is judged
  up to there. Every scenario asks `refresh below 1750` where it asked 2000: the longest gap
  the bench measures is 1.665 ms, in a page of the memory viewers, and constraints section 2
  budgets against what that leaves below the 2 ms a row keeps its contents, not against the
  2 ms. Eight scenarios that said nothing of the refresh - EI Writes' five long holds among
  them - have the step, or the comment why not.
- A refusal no longer passes because the line it guards has not come yet. Four scenarios
  refused a text right after the line before it, before the firmware could have written it:
  EI Writes' registers while READY is held, the ledger forgotten when Target is left with
  MENU, the board revision changed by HW Detection, and the EI clock's counts from 30 to 39.
  Each is now refused after the run's verdict or the report's end, and a count of 3 is
  refused too. A new step, `never "<text>"`, refuses a text over the whole log at the end of
  the scenario; `rules` and `fights` are judged once more at the end, so that a rule broken
  or a line fought after the step that asked is not missed. The bench reads its table of
  menus when a scenario begins, so that a row moved before the first `select` is followed,
  and when the firmware starts again it forgets the rows and the revision it had kept.
- EI Writes' exemption from `latch-write` keeps state. A scenario that allows EI Writes'
  writes allows one to `37E8`, which strobes a printer, only in a run the firmware started
  with the loopback plug said fitted, and one to the floppy controller's registers only
  while the last write to `37E0` left no drive selected - what keeps a stray write harmless
  (constraints, section 14); each passed before whatever had been written. `allow ei-writes
  but <address>...` takes addresses out: `ei-writes-ready-held` takes out the registers,
  which EI Writes has to leave alone there. A new scenario, `ei-writes-no-plug`, runs EI
  Writes with the plug left at no.
- A fight the board begins is seen when it begins. The bench looked at fights only when the
  firmware wrote a port, so one that the interface's clock, its one-shots or a Z80 started
  while the Mega drove the line was counted from the next write, or not at all if the Mega
  let the line go first: 280 ms of `INT*` driven high against the clock passed `fights none`.
  It now looks again whenever the board moves a line by itself, at the lines the Mega drives.
- Scenarios for paths none walked. EI Writes on an interface whose clock does not run ends
  inconclusive and writes nothing (`long/ei-writes-clock-stopped`, which allows no write at
  `37E0`-`37FF` at all); ROM Dump sends the four ROM areas with the sums ROM Detection
  shows, and MENU held stops it (`rom-dump`); ROM Detection knows a Level I 1.0 set
  (`rom-detection-level1`); Lowercase Mod is set and set back
  (`video-mirror-and-characters`); a DRAM soak on a chip whose output is stuck fails every
  lap, and the soak with them (`long/dram-soak-fault`).
- The scenarios hold more of what a supporter reads. `about-report` expects every line of
  the report in the order it is written - the video settings, the keyboard, EI Writes and
  cassette results, the whole target line, the uptime - and the ledger's evidence lines
  that `scripts/diagnosis/replay.cpp` computes the ledger from; `marks-after-left` the
  keyboard and cassette results forgotten with the rest. The cassette suite stopped with
  MENU gives no verdict and takes back the one it had (`cassette-suite-no-cable`), and
  refused the bus it says SKIPPED (`test-stays-high`); a song played to its end says how
  long it held the bus without refresh (`cassette-relay-and-song`); with the start-up checks
  skipped by MENU, the DRAM suite has no size to test and says so (`start-up-skipped`); a
  soak says ten minutes on how far it has come (`long/dram-soak-fault`).
- A new RAM guard, `ram-ledger-report`, holds the support path with a table of parts -
  Board Rev set to Rev G, Diagnosis and the report judged against its table - to
  `HEAP_STACK_MOST`, as `ram-mirror-report` holds Screen Mirror, whose Diagnosis has no
  table: 2,186 B of heap and stack at most, and 2,600 B never touched (2,487 B on the
  Arduino IDE's image).
- Without `FIRMWARE_HEX`, `sim/run.sh` takes PlatformIO's `mega2560_ci` image - the library
  at its pinned commit - when it is the only one or the newer, and says so; it took the
  `mega2560` image, built against whatever library checkout there was, or stopped. Its first
  line names the environment that built the image, and so does its hint to rebuild a stale
  one. `sh sim/run.sh --hex` only says which image a run takes and prints its path;
  `sim/selftest.sh` takes its image that way, and now warns of a stale one too.
- CONTRIBUTING has a set-up step that installs PlatformIO and clang-format at the versions
  CI pins, with their hashes, into `.venv` (which git ignores). Its commands, the pull
  request template and `docs/simulated-bench.md` bench the image they have just built
  (`FIRMWARE_HEX=.pio/build/mega2560_ci/firmware.hex`); the bench's page says that the long
  set runs weekly, on that image.
- The cassette tests run through a cassette cable. A new step, `cassette cable`, plugs a
  behavioural model of what the board models leave out - the motor relay, the output's
  resistor ladder, the input's amplifier - into the board model's own latch, relay driver
  and flip-flop (`sim/CassetteCable.h`), and `cassette fault relay`, `ladder` or `input`
  breaks one path. Four scenarios walk what had only ever run without a cable: every loop
  answering and the run passing, its result kept in the report (`cassette-suite-cable`); the
  relay silent while the other loops answer, which fails the run where no cable at all is
  inconclusive (`cassette-suite-relay-open`); two output levels where there are three, and
  the steps that build on them not run (`cassette-suite-ladder-open`); a flip-flop that
  never clears (`cassette-suite-input-stuck`). The relay pins are never both outputs, also
  while the relay joins them. The model's levels are the circuit's, not a machine's: the
  suite's limits still wait for one. Three self-tests pin the step's refusals.
- `fault net <name> none` takes a short to a rail away again, as `fault pin ... none` takes
  back a pin's fault: for a line held from outside that lets go (`mirror-bus-refused`).
- The OLED images run on the bench. The SH1106 image stopped at its start there - "display
  SH1106 128x64 I2C did not start" - since nothing answered on the I2C bus; the bench's panel
  now acknowledges its address and every byte. `HARNESS_DISPLAY` names an image's display to
  `sim/run.sh` and the bench, which holds it to the panel the firmware's `Boot: display` line
  names: on an OLED image the steps marked `oled` are taken - the presses a 128x64 page needs
  where the other panels' pages do not wait - and `ram used below <bytes> oled <bytes>`
  judges by its second figure, which counts the 1 KB frame buffer the OLED images keep on
  the heap; `scripts/check.sh` rule 25 holds that figure to `size_check.sh`'s
  `HEAP_STACK_MOST` and its newly named `OLED_FRAME_BUFFER` together, 4,298 B. CI runs
  `sh sim/run.sh oled` - `ram-ledger-report` and `memory-viewers` - on the SSD1306 and SH1106
  images. Measured for the first time on the SH1106, and since 1.4.0 on the SSD1306: Screen
  Mirror, Diagnosis and the report held 4,281 B and 4,278 B of heap and stack, and the
  firmware's own low-water mark there was 94 B and 152 B, below the 400 B the colour panels
  keep. On a 128x64 panel the mirror now keeps what it has drawn only for the cells its view
  can draw, and the judged ledger and its map line are off the stack where they are not
  used: 3,395 B and 3,392 B, low-water mark 731 B and 861 B (1,157 B on the ST7796, 549 B
  before), and the OLED set runs `ram-mirror-report` too. Eight self-tests pin the new
  refusals.
- Two images can be compared line for line. `sh sim/run.sh -T <folder>` writes, for each
  scenario, a trace of all 36 lines of the cable - what the Mega does on each, its level,
  who changed it and at which cycle (`sim/LineTrace.h`) - and the scenario's log;
  `scripts/trace/compare.py --lines` compares two such folders record for record, and with
  `--untimed` what the firmware itself does on the lines, in order, wherever its cycles and
  the refresh interrupt fall. Two runs of one image are the same to the cycle. The bench's
  self-test pins the option's three refusals; without `-T` the bench does none of it.
- The rule `latch-write` judges `WR*` and `RAS*` as they are on the cable, not only as the
  Mega drives them: with `WR*` held low a read at `37E0-37FF` is a write, and the rule could
  not see it. A new scenario, `ei-wr-held-low`, holds `WR*` low under a Model I with its
  interface; before the fix above, Target's clock question at the start broke the rule,
  and EI Check broke it 515 times.
- A new step, `pull-up data`, puts a 4.7k pull-up on each data line of the board on the
  cable: a Japanese board's pack, for which the bench has no model yet. A new scenario,
  `bus-check-tec-pull-ups`, runs a Rev G with it through the start and then with Board Rev
  set to TEC 20; before the fix above, Bus Check failed the eight lines on TEC 20 too, and
  HW Detection failed the gap at `3400`. Two self-tests pin the step's refusals. The
  scenario then opens Diagnosis, whose ledger lists neither the data lines nor the gap at
  `3000` the start recorded; `video-mirror-and-characters` sees bit 6 dropped when
  Lowercase Mod is set.
- Two new scenarios join the oled set and the short set: `welcome-menu-small`, MENU on the
  first page, and `shield-test-small`, each button pressed once and MENU twice; both failed
  on the 128x64 images before the fixes above. `joystick-found` presses Shield Test's
  buttons with the stick fitted, which lost a press before.
- The bench holds every scenario's whole log to the conventions, whatever the scenario
  looks for: no line of the harness over 100 characters - the library's lines, the
  ledger's evidence and map lines and the oscilloscope's snapshot excepted - and one
  `RESULT` for each `START` of a tag, a `SKIPPED` standing alone only as the first of its
  tag since a screen opened (`sim/LogRules.h`, `test/test_sim_log_rules`). A value as long
  as it gets, or a verdict written twice, failed no scenario before. A new step,
  `atmost "<text>" <number>`, holds a line to a count: Screen Mirror's refusal once for each
  time `TEST*` is held (`mirror-bus-refused`), `found held, driven by` once a Bus Check
  (`held-line-driven-once`), and Diagnosis's ledger not logged again after `Ledger: kept`
  (`diagnosis-clear-asks`). Two self-tests pin the step's refusals.
- A new rule, `pin-53-input`: Mega pin 53, the SPI's `SS`, an input while the SPI is the
  master (constraints section 6) - pulled low, it would make the SPI a slave and stop the
  display. The bench hears port B's direction and `SPCR` for it, which no other rule reads.
- An RS-232 card for the Expansion Interface, `plug rs232` (`sim/Rs232Card.h`): the board
  models have none, so EI Check's "a card answers" had never run. On an IN cycle the card
  answers at `E8`, `EA` and `EB` with the lines its drawing drives, and nowhere else;
  `ei-check-with-model-i` fits it and expects EI Check's `RS-232 card` line, and
  `test_sim_rig` reads every port through it.

- A new step, `serial "<text>"`, types on the Mega's serial port: each character goes to
  the UART's receiver, which hands it to the firmware at its baud rate. It fails before the
  firmware has started the port, where the bytes would be lost; three self-tests pin its
  refusals. A new scenario, `serial-commands`, asks for the report from the ROM menu and the
  main menu - the ledger judged against the Rev G table, each report's `minFree=` holding
  the one before, at least 400 bytes - lists the commands, types letters that are none, and
  gets the busy line and no report from the keyboard tester and from Advanced with Signal
  Gen's `TEST*` left LOW.

- Two new scenarios: `testmod-wait-refused` says TESTMod Yes, shorts `WAIT*` and visits
  every screen that takes the bus - each refuses, and nothing is driven or taken;
  `settings-kept` sets Board Rev, TESTMod and the DRAM size, resets the Mega and finds them
  applied again, and not written again. simavr keeps the EEPROM across a reset; every
  scenario starts with a blank one.

- `stored-results-kept`: a Rev G with Z19 stuck, ROM Detection run, the ledger read; the
  Mega reset; Diagnosis offers, RIGHT, and the ledger's lines are the same as before the
  reset - in the OLED set too, whose heap and stack it holds to ram-ledger-report's
  figures. `stored-results-forgotten`: LEFT, the start's ledger and report, and a second
  reset offers nothing.

- `run-all-healthy-revg`: TESTMod Unknown refuses and opens nothing; with Yes ROM Detection
  runs without a press and MENU during its countdown stops the run before the DRAM tests;
  SELECT again runs DRAM and VRAM Tests, each back at Diagnosis by itself, and stops before
  the Keyboard tester; the report says `runAll=stopped-operator testMod=Yes`.
  `run-all-fail-resumed`: Z19's output open - the Mega reset during the DRAM suite; RIGHT on
  the offer, the ledger as before, the suite again, its FAIL stops the run and no VRAM test
  starts. `run-all-held-line`: A12 held - the run stops at HW Detection's question, which it
  never answers. `about-report`, `marks-after-left`, `settings-kept` and
  `testmod-wait-refused` expect `Report: runAll=idle testMod=`.

- `stored-settings-at-start`: Rev D kept on a Rev G - the start applies it and HW Detection
  says it does not fit; then a programmer's byte makes the block invalid
  (`mega eeprom 0002 02`), and the start says so and waits for a button. The bench's new
  step, `mega eeprom <address> <byte>`, writes a byte of the Mega's EEPROM from outside; a
  selftest holds its address to the 4 KB.

- `target model-i jap20` puts the model of the Japanese board on the cable. `boot-jap20`
  boots it: the start's Bus Check FAILs the data lines its pack holds and hints at Board
  Rev; set to TEC 20, they are not counted, HW Detection fails nothing, and Diagnosis has
  no table for the board. Its Bus Check reads what `bus-check-tec-pull-ups` reads of a
  Rev G with the bench's own pack.

- `ledger-revd-report`: a Rev D with the output of one DRAM stuck, Board Rev set to Rev D:
  Diagnosis and About's report judge the ledger with the Rev D/E table and name the chip,
  with no map line, within the heap and stack `ram-ledger-report` holds the Rev G's to; in
  the oled set too.

### CI and releases

- The images a release publishes are compiled by the command CI checks the nine displays
  with, `scripts/arduino_compile.sh`: the release wrote its own, without the warning flags.
  The images are the same, byte for byte. The release's bench runs as CI's does, with what
  it judged on the job's page, and keeps its logs, also when it fails
  (`release-bench-logs`, not a file of the release).
- `scripts/check.sh` rule 21 holds the list of displays together: the ones `config.h` can
  build are the ones CI compiles, the release publishes and the README's table lists, and
  its two 128x64 displays are the ones `scripts/size_check.sh` gives the smaller budget. A
  display missing from the release's list was tested and never published. Rule 13 runs its
  tests, which plant each difference.
- A pin written twice is checked where it is written again. Rule 21 also holds
  `THIRD_PARTY_NOTICES.md`'s versions and library commit, the library commit the README and
  `docs/README.md` name, the AVR core that PlatformIO's `framework-arduino-avr` is,
  simavr's tag in `docs/simulated-bench.md` and the clang-format version the documents name
  to their pins. The release's source archive takes the core's version and arduino-cli's
  from arduino-cli, where it wrote them by hand: a new core no longer fails the release after
  every image is built. The bench's simavr states the version of its checkout. Rule 7, skipped,
  says "not found or not that version".
- The weekly host tests on macOS run on `macos-15`, where they ran on whatever macOS was
  newest.
- The PlatformIO job's page lists the packages it resolved. `platformio.ini` and the build
  workflow say what arrives unpinned through the libraries' `depends=`: fifteen libraries in
  `mega2560_ci`, the drivers of the other displays among them, none of them compiled. They
  said Adafruit seesaw was the only one, and compiled.
- One set-up action, `.github/actions/python-setup`, installs Python 3.12 and CI's Python
  packages with their hashes, where six jobs wrote both out; it holds the PlatformIO cache
  the two PlatformIO builds keep, under the same key. Rule 21 holds the actions' `pip
  install` lines to the requirements too, and the Python version to the one the
  requirements are compiled for.
- The library's commit is written once for CI, in `platformio.ini`: the Arduino set-up reads
  it there, where both workflows wrote it again. Rule 9 fails a commit written into a
  workflow or an action outside a `uses:` line; rule 5 compares `platformio.ini` with the
  board models and the panels.
- Dependabot proposes an action or a Python package once its version is seven days old, not
  on the day it is published. Security updates are not held back.
- `scripts/check.sh` rule 31 (`scripts/check_workflows.py`) holds the workflows and the
  actions to their hardening, which was policy nothing checked: every action pinned to a
  commit with its version in a comment, a `permissions:` block at the top of each workflow,
  `persist-credentials: false` on every checkout, no `pull_request_target` or `workflow_run`
  trigger, and no event text, branch name or input pasted into a `run:` script. Rule 13 runs
  its tests. The build workflow says why the library's commit cannot be moved under it.
- Publishing a release checks, after the reviewer has approved it, that the tag is still on
  the commit the files were built from, and stops if it has moved; it checked only that the
  tag existed.
- The release notes give the command that checks a file's provenance with the repository,
  the workflow that signed it and the tag filled in (`--signer-workflow`, `--source-ref`):
  they gave placeholders the workflow never replaced, and a command that took an attestation
  from any workflow of the repository. `SHA256SUMS` is attested with the files, and
  `sha256sum --ignore-missing -c SHA256SUMS` checks the files that were downloaded. The
  README says to check a file before writing it to the Mega, and how.
- A release publishes each image's ELF beside it, named as the image with `.elf`, where the
  simulated bench looks for it: the bench, a size report and a crash address need the ELF of
  the very image, and a rebuild is not the same file. The release's bench runs the published
  ST7796 files. The ELFs are in `SHA256SUMS` and attested.
- The LGPL-2.1, the AVR core's licence, is a file of each release (`LICENSES/LGPL-2.1.txt`),
  as `THIRD_PARTY_NOTICES.md` said; it was not. The notices reproduce avr-libc's licence,
  which its terms ask of a binary, and the TRS-80 Model I library's 2026 copyright line.
- The source archive's `SOURCE.txt` builds the images: it names the sketch inside the
  archive, the core to install, the displays and the whole compile command with the release's
  build and library ids. Its command could not open the sketch, and an image built by it said
  `dev` and `unknown`. The release builds ST7796 from the archive, unpacked into an empty
  folder, and stops unless the image is the one it publishes, byte for byte.
- The release notes say how to install a file to someone who has not done it before: which
  file is for which display, with its pixels (a 0.96 in OLED module is usually an SSD1306, a
  1.3 in one an SH1106), where avrdude and its configuration file are on macOS, Linux and
  Windows with a command and a port for each, the power order that protects the Mega's pin
  17 (README), and that the `.elf` files are not for writing. Rule 21 holds the notes'
  table of files to the displays the release builds.
- The README names the files as they are, `M1TestHarness-v<version>-<display>.hex`, says
  where avrdude is and how to update.
- The workflows' comments say what their steps do: the bench's description is on the
  bench's step, the Level II ROM's skip on the short set (the long set has no scenario that
  needs it), ST7796 is the default display (a release publishes all nine), and all four
  places of the version are named, in CONTRIBUTING too. The Python set-up's step says it
  installs every CI package. CONTRIBUTING's table lists the weekly host tests on macOS.
- The weekly workflow holds the generated files to their sources, which CI did not: it
  computes the fault tables again (`gen_dictionary.py --full-check`), where rule 11 compares
  a hash, and runs rules 10 and 22, always skipped in CI, against the hardware reference at
  the commit `docs/README.md` names and the KiCad boards at the commits
  `M1TestHarness/BoardMaps.h` names - public repositories it clones for the run. A step that
  checks Help's link and a board map link waits, skipped, for the site's `/h` pages
  (TODO.md).
- The jobs that run the bench have time limits it can meet: 240 min for the PlatformIO job,
  each Arduino leg and the release build, 355 min for the weekly long set. They had the 45,
  40, 60 and 240 min of a short set of about 60 quick scenarios; the short set is 116 now,
  2 h 6 min of the Mega's time (`docs/simulated-bench.md`).
- The release notes are the changelog entry's introduction and "Read before installing",
  with a link to the whole entry: GitHub refuses a release body over 125,000 characters,
  and this entry alone is longer. The release fails, a dry run too, when the notes come to
  more than 120,000 bytes.
- Dependabot does not propose clang-format: the fault tables and every generated file are
  formatted with the version `scripts/check.sh` pins, so moving it is a decision that writes
  them again (CONTRIBUTING, "Updating a pin"), not an update to merge.

### Repository set-up

- TODO's "Before the first push" is "Repository set-up": what only the owner can do outside
  this repository - push library commit `7551221` and tag it 2.2.1, switch on private
  vulnerability reporting, and write the site's `/h` and `/h/?v=1` pages against the links
  the host tests of the QR code and the map link hold. On 19 December the library's commit
  had its tag, private reporting was on, the labels and what protects a release were set;
  what is left is in that list.
- CONTRIBUTING, "Releases", describes what protects a release - the environment `release`
  with its reviewer and tags, the rulesets on the release tags, immutable releases - and the
  commands that show how they are set; TODO's "Repository set-up" lists them for the owner,
  with a dry run of the release workflow before the first tag.
- README's install steps name the library's tag 2.2.1 and its archive.
- CONTRIBUTING, "Updating a pin": a library commit is on GitHub before a harness commit that
  pins it is pushed.
- SECURITY.md: where GitHub's private reporting is not offered, a report goes to
  info@retrostack.org.
- Troubleshooting: what to do while Help's QR code leads to a missing page.
- `.gitignore` leaves out `/plans/`: working plans handed to an implementing agent, not
  versioned, like `docs/audit/`.
- The issue forms: the bug form takes photos and log files in a field of its own - its
  report field, rendered as text, could take no attachment - and asks what turned out to be
  faulty, what the Model I does without the harness and which commits a build of one's own
  came from; a new form, "I ran it on a machine", takes a run on a real machine, healthy or
  not; the chooser links troubleshooting and the user guide. The forms set the labels
  `hardware`, `rom` and `field-run`, which the repository has since 19 December.

## 1.7.0 - 8 December 2026 - One firmware, with everything

There is one firmware now, with every feature in it: what is chosen is the display. The
cassette tests and the bus check's crosstalk check, which only an experimental build had,
are in every build and say on their screens that they are experimental; the harness's
debug lines are written; the shield's joystick is found at power-on and used where it is.
1.6.1 made the room - the largest image is 224,489 B of the 248,000 B budget - and the three
RAM suites made one screen class pay for the RAM.

**Read before installing:**

- **None of it has run on a machine yet**, 1.6.1 included: builds, host tests and the
  simulated bench (below). The joystick's detection in particular has not been tried on a
  shield, with the module or without it.
- **Every bus check runs the crosstalk check**, at start-up too: some 30 ms more with
  `TEST*` held, 100 ms at most. A pair of lines it finds makes the bus check INCONCLUSIVE,
  not FAIL - on a long or crushed cable that may happen where nothing is wrong.
- **Build options are gone:** `HARNESS_EXPERIMENTAL`, `HARNESS_DEBUG`,
  `HARNESS_ENABLE_JOYSTICK` and `HARNESS_BOARD_MAP`. A build that still sets one stops with
  an error that says what replaced it. `pio run -e mega2560_debug` and `-e
  mega2560_ci_options` are gone with them.
- **The report's display line** has lost `experimental=` and `debug=`; `joystick=` says
  whether one was found. `Report: cassette=` is always written.
- **Your library copy has to be on `7551221`**, as for 1.6.0 and 1.6.1 - and that commit has
  to be on GitHub for CI, which has failed at its set-up since 4 December.

### One firmware

- **The cassette tests:** Cassette > Cass. Tests opens them, with the last result beside the
  row; no more "WIP". Their limits come from the circuit and have not been confirmed on
  machines, and their screen says so.
- **The crosstalk check** runs in every bus check after the line checks, where no line is
  stuck. It pulls one line LOW at a time against the pull-ups on the others and lists the
  pairs that follow each other, as inconclusive. "Not checked" names what it cannot see, a
  bridge between `WR*` and `OUT*`.
- **The debug lines** - the DRAM menu opened, a key let go, a page of the oscilloscope
  turned - are written, beside the library's own `[DBUG]` lines.
- **The board map** follows the display: on the colour panels, not on the 128x64 ones.

### The joystick, found at power-on

The joystick is an optional module, and without one its two analog inputs float: a build
that switched it on read random movement, so it was off unless built in. Now the harness
turns on the pull-ups of A12 and A13 for a moment at power-on and reads both axes. An empty
pin reads full scale; a stick at rest holds an axis near the middle. Either axis below 224
of 255 is a stick, and the joystick is switched on (`JoystickPresence.h`). The boot log
says which: `Boot: joystick found x=127 y=127`, `Boot: joystick none x=255 y=255`. A stick
held down and to the right at power-on reads as none: start with it at rest. Without a
joystick Shield Test says "Joystick: none found at power-on", and nothing reads the stick.

### Room in RAM

On the AVR every screen class's table of virtual functions is kept in RAM, and the cassette
suite's takes 62 B. The SH1106 image had 60 B to spare. And measuring it showed that the
image a release publishes was short already: the arduino-cli build has 111 B more static
RAM than PlatformIO's - the Wire library's buffers, which the Arduino builder links in
through Adafruit BusIO although a colour panel never uses them - and
`ram-mirror-report.scn`'s rule that 400 B of RAM stay untouched read 334 B on it in 1.6.1,
300 B in 1.6.0. CI never ran it there: its set-up has failed since 4 December.

- **The DRAM, VRAM and EI RAM suites are one class**, `RAMTestSuiteConsole` with the memory
  it runs on; each memory's introduction and run is in the source file of its folder. What
  they show and log is unchanged. Static RAM 202 B less, flash 0.8 KB less.
- With every feature in: PlatformIO 3,336 B of static RAM (1.6.1: 3,478 B), arduino-cli
  3,449 B (3,589 B); the SH1106 has 200 B to spare, the SSD1306 325 B. Untouched RAM in
  `ram-mirror-report.scn`: 583 B on the PlatformIO image (1.6.1: 445 B), 462 B on the
  arduino-cli one (334 B). Heap and stack hold 3,244 B at most (3,240 B): the joystick's
  repeat guard in Screen Mirror.

### Bench

- The menu table has the Cassette menu, and the relay scenario selects its rows by label.
- New scenarios for what every image now has and the bench never ran:
  `bus-check-crosstalk-bridge` (D3 and D4 bridged: the pair found, INCONCLUSIVE),
  `cassette-suite-no-cable` (eleven steps, nothing back: INCONCLUSIVE; the relays never both
  outputs, the refresh running), `joystick-found` (found, in the report, moves the main
  menu).
- **The joystick is not fitted unless a scenario says `joystick fitted`.** An axis with
  nothing on it reads the supply while its pull-up is on and 0 V otherwise, so a firmware
  that forgot the pull-ups finds a stick held up and to the left; a build that did was
  tried once by hand, and `boot-revg` failed. A stick moved where none is fitted is refused
  (a self-test).

### Notes

- **Left out:** the board map on the 128x64 panels (13 pixels of board, and states told
  apart by colour); a crosstalk pair as a FAIL, which needs a place in the ledger (TODO);
  a joystick setting, which nothing would keep over a power cycle.
- **The bench's "stack down to" can read up to 255 bytes too deep** (1.6.1, not fixed).
- The flash budget is still 248,000 B; the largest image is 23,511 B below it.

### Verification

- **Builds:** the PlatformIO image with warnings as errors, and the nine displays with
  arduino-cli, no warning in the sketch's files; every image within its budgets, its flash
  data below 64 KB, no `CSWTCH` table in RAM. A build that sets a removed option stops at
  its `#error` (each of the four tried).
- **Host tests:** 889, all passed with clang, with GCC 15 as CI builds them, and with clang
  under AddressSanitizer and UndefinedBehaviorSanitizer; each commit's with clang.
- **`check.sh`:** every rule passes but 6 and 15, which look at the local library folder.
- **The simulated bench:** all 91 scenarios pass (61 short, 30 long), on the PlatformIO
  image and on the arduino-cli ST7796 one; the bench's own test passes.
- **Against 1.6.1, line by line and screen by screen:** every scenario run twice, once with
  every console write and ink change echoed and timed, once as built. With the RAM suites
  made one class (before any feature changed), all 88 scenarios of 1.6.1 log the same lines
  and show the same text in the same colours. With every feature in, the same holds once
  what is new on purpose is taken out: the boot joystick line, the crosstalk lines and
  results section, "Not checked", the three kinds of `[DBUG]` line, the report's display and
  cassette lines, Shield Test's joystick line. Measured values aside: the version and
  build, RAM figures, how often the interface's clock ticked in its second, how long the
  motor ran, what was counted while a Z80 runs.
- **Time** (simulated, so exact): the RAM passes, a redraw of the Screen Mirror, judging,
  telling and reading the ledger take what they took in 1.6.1; wrapped text 1.5% less. The
  longest DRAM refresh gap of any scenario is 1,649 us, under the 2,000 us the rules allow.
- **Stack:** the deepest point is where it was (0x1B05). Where nothing deeper runs, the
  bench reports 0x1F02 now - its 1.6.1 artifact, the stack pointer read between the two
  writes of `vsnprintf`'s prologue; it was at 0x1FF4.

## 1.6.1 - 7 December 2026 - A smaller image, with the same behaviour

The image is 30,743 bytes smaller - 214,289 B with PlatformIO and the ST7796, where 1.6.0 was
245,032 B - and nothing was taken out for it: the screens show the same text in the same
colours, and the serial log writes the same lines. Judging is some 20% faster, telling the
ledger 11%, wrapped text 5-12%; the RAM tests and the Screen Mirror are as fast as they were.
Static RAM is 12 bytes less, and the stack goes no deeper at its deepest; a log line takes some
35 bytes more of it than in 1.6.0 (below). A build with `HARNESS_EXPERIMENTAL=1` has the board
map again.

**Read before installing:**

- **Still none of it has run on a machine.** Everything has run on builds, host tests and the
  simulated bench, which compared every line of the log and every screen's text and colours
  with 1.6.0's (below).
- **About's memory figure** is worked out in whole tenths now. At four sizes - 1,536, 2,560,
  3,584 and 4,608 bytes used - it shows 0.1% more than 1.6.0 did: the rounding is right now,
  where 1.6.0 rounded those halves down.
- **Your library copy has to be on `7551221`**, as for 1.6.0.

### Where the bytes went

| What | Saved |
| --- | ---: |
| The fault dictionaries: a class's probes without their empty bytes, its members as a count, a part in four bytes, one list of values for the three tables, and their faster reading | 15.3 KB |
| Texts the harness prints and logs, stored packed (below) | 7.4 KB |
| The consoles: one page-wait write, one close, one footer; ink helpers; `printWrapped()` without an indent; one screen allocation | 3.1 KB |
| No floating point: the songs' timing and About's percentage in whole numbers | 1.4 KB |
| The Screen Mirror's font at five bytes a shape, its block graphics computed | 1.0 KB |
| The RAM suite: a smaller frame; March C-, March SS and Moving Inversion from one table | 0.8 KB |
| The RAM chips' names once per bank, the logo's palette with each colour once, lists of names without padding | 0.8 KB |
| The songs at one byte a note | 0.6 KB |
| Texts written in several places written once | 0.2 KB |
| The board map's drawing and the QR encoder in frames of their own | 0.1 KB |

The dictionaries' tables were written again from the committed ones, not computed again:
`gen_dictionary.py --full-check` then computed them from the board models and found them
the same.

### Packed texts

- A text that only the harness prints or logs is written `TX("...")` where it was
  `F("...")`. It is stored as byte pairs, 158 of them chosen once over every text of the
  firmware (`scripts/texts/pairs.txt`): about six tenths of its length, and once however
  often it is written. 483 texts, 19,220 bytes, take 11,700.
- `scripts/texts/gen_texts.py` writes `PackedTexts.h` and `PackedTexts.cpp` from the
  sources; a text added or reworded without running it does not compile, and rule 23 of
  `check.sh` compares the files with what it writes.
- The readers: `printText()`, `printLine()`, and packed forms of `printWrapped()`,
  `printWrappedIn()` and `printLineIn()`. One line breaker serves texts in flash, in RAM and
  packed.
- Log lines: `logInfo()`, `logWarn()`, `logErr()` and `logByOutcome()` with a packed format.
  The line is formatted into one buffer of the library's size, a conversion at a time, with no
  copy of the format beside it. A `%S` argument stays `F()`; a packed one does not compile.
  `check_log.py` reads the packed calls.
- Stays `F()`: what the library reads itself (titles, menu rows, footers, notifications),
  `%S` arguments, the ledger's own lines, what is drawn on the panel, and texts of three
  characters or fewer.

### Fixed during the release

- **The ledger's steps out of line made the stack 505 bytes deeper** on the way of the system
  report and of the ledger's reading, and `ram-mirror-report.scn`'s free-RAM rule failed
  (337 bytes, 400 required). They are inlined again; the commit that took them out had
  measured only the flash.
- **The smaller tables made judging 7% slower**: the elimination asked for each class's first
  member through a cursor, some 120,000 times a judgement. The loops that go through the
  classes in order add up the counts themselves now, and a class's probes are read in one
  copy. On `ledger-healthy-revg.scn` judging takes 1,026 ms (1.6.0: 1,256), telling the
  ledger 1,527 ms (1,746), reading it 1,730 ms (1,970).

### Notes

- **Left out, as agreed:** the build flags only PlatformIO can set (linker relaxation,
  `-mstrict-X`, one LTO partition), and what lies in the library (the SD card code, the LED's
  colour without `analogWrite`). Also left out: the keyboard's labels as a list (a key lookup
  would slow down), one zeroed result shared by the RAM algorithms (the tests expect a fresh
  one each), a two-level probe mask, working out a part's faults instead of storing them
  (0.4 s more judging), and compressing the dictionaries' members (the 1-second loop).
- **`check.sh` rules 1 and 7 look at the top folder only.** Their patterns are expanded by the
  shell before `git ls-files` sees them, so a source in a subfolder is not checked for ASCII
  or formatting. Not fixed here; every file this release touched is formatted.
- **A log line takes some 35 bytes more stack than in 1.6.0:** the packed format's reader and
  the frame that hands each conversion to `vsnprintf()` (a copy of the format would have taken
  116). The deepest paths do not log at their deepest point, so the most the stack goes down
  is unchanged; a scenario whose deepest point is a log line holds up to 28 bytes more.
- **The bench's "stack down to" can read up to 255 bytes too deep.** It samples the stack
  pointer after every instruction, also between the two writes of a function's prologue that
  set it: in `scope-generator.scn` it reports 0x1F09 where the stack was at 0x1FFB. Both
  versions are measured so; the firmware's own `minFree` is not affected. Not fixed here.
- The flash budget is still 248,000 B; the largest image, the ST7735 one at 215,391 B, is
  32,609 B below it. Lowering the budget would keep the room from being drifted into.

### Verification

- **Builds:** PlatformIO's default image and the one with every option and the map, with
  warnings as errors; the nine displays with arduino-cli, no warning in the sketch's files;
  every image within its budgets, its flash data below 64 KB, and no `CSWTCH` table in RAM.
- **Host tests:** 884, all passed with clang, with GCC 15 as CI builds them, and with clang
  under AddressSanitizer and UndefinedBehaviorSanitizer; after the last change to the tables'
  readers again with clang, and the tests of the tables and the elimination with the
  sanitizers. (Homebrew's GCC has no sanitizer runtime on macOS; CI runs that pair.)
- **`check.sh`:** every rule passes but 6 and 15, which look at the local library folder.
- **The fault tables:** `--full-check` computed them again from the board models after they
  were written in the new format and found them the same (2.4 h). The last change to how
  they are read wrote them again with the new hash of their sources; every part, value,
  probe set and member list compared equal in a round trip, and `--full-check` passed on
  that commit too (2.3 h).
- **The simulated bench against 1.6.0:** each scenario twice - once with every write to the
  console and every ink change echoed to the serial port and the judging, the ledger, the
  RAM passes, the mirror and wrapped text timed, once as built. All 88 scenarios pass (58
  short, 30 long), and in every one of them every log line, every screen's text and every
  colour is the same, apart from what is measured: the version and build, the RAM figures,
  how often the interface's clock ticked in its second (39 or 40, as 1.6.0's own two runs
  differ), how long the motor ran, the edges counted while a Z80 runs, and a snapshot of a
  bus a running Z80 drives.
- **Stack:** heap and stack hold 3,240 bytes at most, as in 1.6.0 (`ram-mirror-report.scn`),
  and the stack goes down to 0x1B05 at the deepest (1.6.0: 0x1B00). The firmware's own
  free-RAM figure there is 445 bytes (1.6.0: 411; the rule asks for 400). Of the 58 short
  scenarios, 27 hold less than in 1.6.0, 19 the same and 12 up to 28 bytes more (a log line,
  above).
- **Time** (simulated, so exact; the same scenarios in both):

  | What | 1.6.1 against 1.6.0 |
  | --- | ---: |
  | Judging the ledger (the 19 scenarios that judge, on the last commit) | -20% |
  | Telling it | -11% |
  | Reading it | -12% |
  | The board map's walk over the parts | -16% |
  | Wrapped text | -5 to -12% |
  | The RAM passes | -2% to +0.1% |
  | One redraw of the Screen Mirror | -1% |

## 1.6.0 - 6 December 2026 - Help as a QR code, the board map, and wider testing

Help is one page with a QR code to the user guide. On the colour panels Diagnosis draws each
board with its parts coloured by what the tests found, and shows the board's link to
RetroStack's site as a QR code: scanned, it opens the board beside its schematic with the same
colours. The testing reaches further: EI Writes checks the interface's floppy controller, drive
select, motor timer and printer port once you agree to the writes; a whole keyboard row or
column that does not work names its chip; and EI Check, HW Detection, ROM Detection and the
RAM suites each look at a little more.

**Read before installing:**

- **Still none of it has run on a machine.** Everything has run on builds, host tests and the
  simulated bench. The map and the QR codes have been drawn on no panel, and no phone has
  scanned them: the bench draws nothing.
- **Help has changed.** Its eight pages are gone; the page is a QR code to the user guide and
  what the LED's colours mean. Only MENU leaves it.
- **A build with `HARNESS_EXPERIMENTAL=1` has no board map.** The experimental features'
  9 KB and the map's 10 KB do not both fit in the Mega's flash (`config.h`); its log still has
  the links.
- **The site's pages behind the QR codes go live when RetroStack's site is next deployed.**
  Until then the codes lead to a page that does not exist yet.
- **The ledger's log lines have changed**: 156 probes, so the evidence lines are 40
  hexadecimal digits (32 before), and `areas=` has three digits once Keyboard or EI Writes
  has a bit. A 1.5.0 log needs the 1.5.0 replay tool.
- **Your library copy has to be on `7551221`**, as for 1.4.0.

### What could harm a machine

- **EI Writes writes to the interface's latches at `37E0-37FF`**, the one test that does. It
  runs only after you have read what it writes and pressed RIGHT twice, and writes only what
  `EiWriteList.h` lists: one drive at a time at `37E0`, `00` at `37E4`, Force Interrupt `0xD0`
  and nothing else at `37EC`, the track, sector (no higher than `0x1F`) and data registers,
  and the printer latch only with the loopback plug declared. No drive is selected while the
  controller's registers are written, and with READY standing anyway they are left alone. Take
  the disks out and unplug any printer first (constraints, section 14).
- **ROM Detection's write check** writes one byte at `0000`, `1000` and `2000`, only on
  SELECT after the result. On a Rev G a write there meets a ROM that drives the bus; the board
  models show no fight for it on any revision.

### Help

- One page: a QR code (version 2, 25 modules) to `retrostack.github.io/h`, which leads to this
  guide, the short address, and the LED's colours, each in its colour on the colour panels.
  On 128x64 the code takes the title band. It is a mode of About, which saves the RAM a screen
  of its own costs.
- `QrCode.h`: a QR encoder for byte segments, versions 1 to 6, error correction L, the mask
  chosen by penalty; checked against symbols two other encoders agree on.

### Diagnosis: the board map and its link (colour panels)

- **UP on the ledger** draws the board as it is laid out - from RetroStack's KiCad projects of
  the Rev G, the ALPS keyboard and the interface's Rev D - green on black, each part where it
  sits: suspect red framed white, undecided orange, partly tested yellow, not tested a yellow
  outline, tested good green, seen working or by eye a green outline, out of reach grey. A
  legend and a line naming the suspects run along the bottom. LEFT and RIGHT change board,
  MENU leads back. The HX8357 turns the board to portrait.
- **SELECT on the map** shows the board's link as a QR code at the largest whole pixel size:
  `https://retrostack.github.io/h/?v=1&b=<g|k|i>&p=<parts>&s=<states>`, about 120 characters,
  the parts as runs and two states to a character. The site opens it on the board with every
  part coloured (RetroStack's site, 0.3.0).
- **Every panel's log** ends each ledger with a `Ledger: map <link>` line per board: the 128x64
  panels' way to the map. `scripts/diagnosis/replay.cpp` computes those lines again too.

### EI Writes (Exp Interface)

The controller's status driven with no drive selected; its track, sector and data registers
walked and read back by half byte (`Z50`, `Z51`), three values held apart, idle after Force
Interrupt; writes there that must not select a drive; READY following each of the four drives
(`Z47`, `Z46`); `37E4` leaving the drive alone; with the plug on J4 (3-21, 5-23, 7-25, 9-28)
the printer latch read back through the status lines (`Z48`, `Z49`); and last the motor timer
(`Z33`): READY still there 1.5 s after the select and gone within 5 s, the time logged. 15
probes, a ledger area of their own, a row result, and Diagnosis offers it when nothing
automatic is left to decide.

### The keyboard

**SELECT is Done**: a page with the rows and columns no key was seen on. Tick a line you
pressed every key of, then RIGHT: a ticked line fails, a line a key went down on passes, and
the ledger names the row driver (`kb.Z1`, `kb.Z2`) or column buffer (`kb.Z3`, `kb.Z4`) and
what reaches it. 16 probes, a ledger area of their own. Leaving with nothing pressed records
nothing.

### Smaller ones

- **EI Check** reads the RS-232 card's ports `E8-EF` with IN cycles: "no card", "a card
  answers", or "answers oddly". Shown, not judged. A new probe: reads of `3FE0`, `77E0` and
  `B7E0` keep the clock's bit, so `A11`, `A14` and `A15` are decoded. The `37E1-37E3`
  aliases are shown.
- **HW Detection** reads sixteen addresses of `3000-37DF` eight times each and the region's
  edges, and says whether they are quiet and as on a stock board. Shown, not judged. The
  keyboard at rest is also read at its mirrors `39FF`, `3AFF` and `3BFF`.
- **Soak**: SELECT at a RAM suite's start runs it lap after lap until MENU; the laps that ran
  to their end give the verdict, and the log has each failing lap with its minute.

### Log

- `Ledger: map <link>`, the ledger's last lines, one per board of the table.
- `Ledger: evidence ... passed=<40 hex digits> failed=<40>`, `areas=` 2 or 3 digits.
- `EI Writes: START`, `controller statusDriven= refused=`, `registers badBits= apart= idle=
  writesApart=`, `drives= cassetteApart=`, `printer asked= seen= bits=`, `motor holds=
  releases= ms=`, `RESULT ...`; `Ledger: EI Writes, N probes, M failed`.
- `Keyboard: done asked, rows= columns= with no key seen`, `Keyboard: RESULT ...`,
  `Ledger: Keyboard, ...`.
- `EI: RS-232 <none|card|odd> E8=<value>/<driven> ... EC-EF driven=`.
- `Detect: gap 3000-37DF changing= at= edges ...`; `ROM: writes ignored A= B= C= (shown, not
  judged)`.
- `<suite>: SOAK lap N failed, minute M errors=`, `SOAK minute M laps= failing=`,
  `SOAK laps= failing= first= last= (minutes)`.

### The ledger, the tables and the model

- 156 probes (124): 15 of EI Writes, 16 of the keyboard's lines, 1 of the interface's high
  address lines. The tables are computed again; the area masks are 16 bits, with Keyboard and
  EI Writes areas of their own; the evidence lines' sizes follow the set.
- The board models gained an FD1771 with READY and BUSY, a 74LS123 one-shot timed from the
  netlist's resistor and capacitor, board time on the bench, and the printer loopback plug.
- The bench's `latch-write` rule allows exactly EI Writes' list in scenarios that say
  `allow ei-writes`, and breaks on `WR*` held low there for more than 20 us.

### The bench, the tests and the documents

- Scenarios: `help-page`, `ei-writes-declined`, `keyboard-done`, `diagnosis-map`,
  `vram-soak`, and the six EI Writes and keyboard scenarios with faults; the ledger scenarios
  count the new probes.
- Host tests: the QR encoder and Help's code, the map link (with the vectors the site shares),
  the board map's layouts on every panel, EI Writes on a fake interface, the keyboard's
  evidence, the floppy chips, the RS-232 reads, the region and edges, the soak.
- `scripts/boardmap/gen_board_map.py` writes `BoardMaps.h` from the KiCad boards; check.sh
  rule 22 compares it where `TRS80_KICAD` is set, and the manifest holds it everywhere.
- The flash budget is 248,000 B (220,000 in 1.5.0).
- The user guide, the conventions, constraints sections 14, 16 and 18, the test catalog,
  current-app, the EI test design, the bench document, troubleshooting, CONTRIBUTING and the
  README describe the result.

### Footprint

| Build | Flash | Static RAM |
| --- | --- | --- |
| PlatformIO | 245,032 | 3,490 |
| Arduino IDE / arduino-cli | 245,990 | 3,601 |

Bytes, with the ST7796 display. 1.5.0 was 216,716 and 3,533, and 217,696 and 3,642 on the
Arduino path. The map and its QR code take 9,660 of the 28,316 bytes more; the 128x64 images,
which have neither, grew by 18,674 (SSD1306). Static RAM fell by some 40 bytes: Help, a mode of
About now, keeps no table of virtual functions of its own (62 bytes), and the wider probe sets
and area masks take about 20 of them back. The largest builds are 246,132 (ST7735) of the
248,000 budget and 3,782 (SH1106) of its 3,830; every image's near flash data ends at least
19 KB below 64 KB. The every-option image, without the map, is 246,172 and 3,552.

### How it was verified

- Every commit in a worktree of its own: both PlatformIO images with `-Werror`, the nine
  displays on the Arduino path without a warning in the harness's own files, every image
  within its budget and with no switch table in RAM; the host tests; `scripts/check.sh`
  (rules 6 and 15 compare local copies and fail where they are old). Library 2.2.1
  (`7551221`) was exported from its development checkout for the builds.
- 870 host tests, under clang, under GCC 15, and with the address and undefined-behaviour
  sanitizers. Among them the QR encoder against symbols two other encoders agree on, and the
  map links against the vectors RetroStack's site decodes in its own tests.
- The fault tables computed again from the board models, once, for the new probes.
- The simulated bench on the finished firmware: all 88 scenarios, the 58 short and the 30
  long, with a Level II ROM image; no binding rule broken. On the commits before it, the new
  scenarios on the commit that added them, and the short set on Help, on the new probes and
  tables, on the map links and on the map.
- The build options each on their own and all together on PlatformIO, and the experimental
  features and every option on the Arduino path with the ST7735: each fits, the experimental
  features only without the map.
- **No machine has run it.** No panel has drawn the map or the QR codes, and no phone has
  scanned them.

## 1.5.0 - 5 December 2026 - Walking bits, Walk all, and the Signal Generator in the oscilloscope

The Signal Generator walks bits over the address and data bus, and can walk every line it
drives, one at a time, to watch each of them on the oscilloscope. The oscilloscope gets a
bar of soft keys along its bottom, as on an oscilloscope, with the generator's settings in
it, so that the generator can be set while the lines are watched.

**Read before installing:**

- **Still none of it has run on a machine.** Everything has run on builds, host tests and
  the simulated bench. The bar and its pop-ups have been drawn on no panel: the bench draws
  nothing.
- **The oscilloscope's keys have changed.** `LT`, `RT` and `SEL` no longer hold, clear and
  log at one press: `LT` and `RT` walk along the bar, `SEL` acts on the highlighted cell -
  Hold (Run), Clear, Log, or a setting of the generator. `UP/DN` still turn the pages and
  `M` still leads back. On the 128x64 panels and the 160x128 one the first `LT`, `RT` or
  `SEL` only shows the bar.
- **Your library copy has to be on `7551221`**, as for 1.4.0.

### What could harm a machine

- **Walk all never asserts `WR*` or `OUT*`**, and the data bus floats while it asserts the
  control lines, so nothing drives against the Model I when `RD*` or `IN*` makes it drive.
  Each step goes on the pins in three stages - the lines that go inactive, the bus, the line
  that becomes active - so that starting it from a read of the ROM does not drive the data
  bus against the ROM. On a Rev A (Board Rev, or what the Bus Check saw) it leaves `RAS*`,
  `CAS*` and `MUX` to the board, which drives them under `TEST*`. Stopping it, letting `TEST*`
  go or leaving Advanced floats everything; `WAIT*` cannot stay LOW once `TEST*` is let go.
- **No forbidden address on the bus even for a moment.** The address goes from one value to
  the next in two writes, the low byte first; with `WR*` held LOW the mix between them could
  select the floppy controller's registers - `37FE` on the way from `3712` to `FFFE`, a
  jump the oscilloscope's pop-ups make possible. Where the mix would lie in a forbidden
  range, the generator goes by the old high byte with `00`, and by `0000`, first.
- **A pop-up asks as the menu does.** A choice that asserts a write strobe or drives the data
  bus against the Model I takes a second press, also where a pop-up goes from HIGH to LOW at
  once, which a press on a menu row never did.
- **On an interface's outward connector** the oscilloscope's bar offers Hold, Clear and Log
  only: `WAIT*` and `INT*` need no `TEST*`, and would otherwise be driven from there, where
  the Advanced menu refuses the Signal Gen.

### The Signal Generator

- **Six walks** on the Addr and Data rows, after Count: Walk1 (one HIGH line from the lowest
  to the highest, then again), Sweep1 (up and back down, without a jump), Multi1 (one line,
  then every second line, then 2, 3, ... lines together, each group slid along the bus: 37
  steps on the data bus, 137 on the address bus), and Walk0, Sweep0, Multi0 with one LOW line
  among HIGH ones. The address rules hold for every walk: a walk leaves out a value the
  rules forbid - only Multi1's `3800`, the keyboard's first address, while `RAS*` is LOW and
  the data bus driven - instead of jumping on as the counter does.
- **Steps of 100, 250 and 500 ms** besides 1 to 60 s, so that a whole walk fits one
  oscilloscope screen. A setting still starts at 1 s. The step rows can be set as soon as
  `TEST*` is LOW, before their bus moves, and a new pattern or step counts from that moment.
- **Walk all** asserts every line in turn at the Addr Step rate: A0-A15, D0-D7, then `RAS*`,
  `CAS*`, `MUX`, `RD*`, `IN*`, `WAIT*` and `INT*` - 31 lines, about three seconds a lap at
  100 ms. It is a row under `TEST*`. Starting it sets every other setting to Float, and while
  it runs the rows it sets read "Walk".
- A row shows the moving value (`Sweep1 0x0100`, Walk all's line) while its bus steps once a
  second or slower, and the pattern's name at the shorter steps: a redraw of the menu on a
  large panel takes as long as such a step, and the bus moved only between redraws.
- Without `TEST*` the step rows read "needs TEST*" like every other row that drives the bus.

### The oscilloscope

- **A bar of soft keys** in place of the button hints: Hold (Run), Clear, Log, then a cell for
  each of the generator's settings with its value - `TEST* HIGH`, `Walk all Off`,
  `Addr Multi1`, `AStep 100ms`. It shows 6 cells on 480 pixels down to 1 on 128, the
  highlighted one inverted, `<` and `>` where there are more; a greyed cell cannot be set now.
- **Pop-ups**: every setting but `TEST*` and Walk all opens a framed list of its options above
  the bar, the current one marked `>`. `UP/DN` walk it, `SEL` chooses, `M`, `LT` or `RT` leave
  it unchanged. The plot stands still while it is open.
- **Panels without a footer** - the OLEDs and the ST7735 - show the bar on demand, in the band
  the library's notifications use, and hide it 5 s after the last key. The plot keeps its
  layout: the ST7735 its overview page.

### Log

- `SigGen: address skipped to 7000` - a skip of the counter or a walk. The counter's line was
  `SigGen: address count skipped to`.
- `SigGen: walk all started, 31 lines` (28 on a Rev A), `SigGen: walk all, lap done` once a
  lap, `SigGen: walk all stopped, all lines float`.
- `SigGen: Addr Step = 100ms` and so on; a step's value is never "Off" any more.
- `SigGen: Address = Walk1`, and the five other walks by their names.

### The bench, the tests and the documents

- **Six scenarios**: `siggen-walk` (Multi1 every 100 ms under the keyboard rule),
  `siggen-walk-all` (from a read of the ROM, two laps, traced), `siggen-walk-all-reva` (an
  unset Rev A), `scope-bar`, `scope-generator` (the generator from the bar, a walk read back
  through Log, a write strobe confirmed) and `scope-outward`. `siggen-walk` found the menu
  holding a 100 ms walk back to two steps a second.
- **Host tests**: `test_bus_walk` (every walk and lap, the rules over whole laps, the mix of
  two addresses, any move from one allowed address to another, Walk all's invariants and its
  three stages from four starting states), `test_scope_bar` (the bar's layout on every panel),
  and in `test_signal_rules`, `test_timing` and `test_held_lines` the settings as a list, the
  hazards of any choice, the "Again?" of one option, and the Rev A mark.
- The settings are one list (`SignalRules::GeneratorSetting`) that the menu and the bar
  both show; the controller answers for it.
- The user guide, the conventions (MENU closes a pop-up; the bar is the one footer that is
  not hints), constraints sections 14 and 24, current-app, the bench document and
  troubleshooting describe the result.

### Footprint

| Build | Flash | Static RAM |
| --- | --- | --- |
| PlatformIO | 216,716 | 3,533 |
| Arduino IDE / arduino-cli | 217,696 | 3,642 |

Bytes, with the ST7796 display. 1.4.0 was 211,022 and 3,528, and 211,950 and 3,641 on the
Arduino path. The walk's step takes one byte of static RAM; on the PlatformIO image link-time
optimisation keeps four more, two variables of the SD library it dropped before. The largest
builds are 219,300 (SSD1306) of the 220,000 budget and 3,823 (SH1106) of its 3,830; every
image's near flash data ends at least 19 KB below 64 KB. The every-option image is 227,300
and 3,593.

### How it was verified

- Every commit in a worktree of its own: both PlatformIO images with `-Werror`, the nine
  displays on the Arduino path without a warning in the harness's own files, every image
  within its budget and with no switch table in RAM; the host tests; `scripts/check.sh`
  (rules 6 and 15 compare local copies and fail where they are old). Library 2.2.1
  (`7551221`) was exported from its development checkout for the builds.
- 791 host tests, under clang, under GCC 15, and with the address and undefined-behaviour
  sanitizers.
- The simulated bench on the finished firmware: all 77 scenarios, the 54 short and the 23
  long, with a Level II ROM image; no binding rule broken. The short set on each commit
  that changed the generator, and the new scenarios on the commit that added them.
- On the SSD1306 image, with the bar kept 15 s instead of 5 (the bench waits 6 s before
  each press while a plot runs): the bar shown on demand, a pop-up on 128x64, and the bar
  shown again after it hid. Not a scenario: the boot's pages wait on that panel.
- **No machine has run it.**

## 1.4.0 - 3 December 2026 - Built with library 2.2.1; a Workbench bench

The firmware is built against the TRS-80 Model I Arduino library 2.2.1 (commit `7551221`)
instead of commit `a2b61ed` (library 1.4.0), and the harness opens in Arduino Workbench. The
library changed a great deal between the two; this entry says what that changes for the
harness.

**Read before installing:**

- **Still none of it has run on a machine.** Everything has run on builds, host tests, the
  simulated bench and Arduino Workbench. On a real Model I check first how `TEST*`, `INT*`
  and `WAIT*` are taken and let go, and that the refresh runs at `OCR2A = 200` after a take
  ([TODO.md](TODO.md)).
- **Your library copy has to move.** The Arduino IDE build and `pio run -e mega2560` take the
  library from your Arduino `libraries` folder: put it at commit `7551221` (README, "Building
  with the Arduino IDE"); at `a2b61ed` the sketch no longer compiles. `mega2560_ci` and the
  release workflow fetch the commit themselves, once it is on GitHub.
- **The serial log has `[DBUG]` lines,** in every build: the library logs at its debug level
  each take and release of the bus and each menu row activated. Keep them in a report. Its
  other lines are worded anew - `M1Shield: loop(): opening screen 'Main Menu'` - and it adds
  `[WARN]` lines of its own: `timer 2 runs memory refresh` at each start of the library, and,
  on a Rev G, whose edge pin 39 is ground, `DETECT_5V (pin 17) reads low` at the first take
  after it.
- **The budgets are larger.** Flash: 220,000 B (210,000 before), as the library is about
  12 KB larger. Static RAM for the two OLED images: 3,830 B (3,550 before), from what heap
  and stack hold at most on the simulated bench, 3,240 B (3,500 B in 1.3.0), held 32 B below
  the figure the budget is computed from, where 1.3.0 held 52 B. The headroom is smaller on
  purpose: the SH1106 image is the tightest, with 8 B of its budget to spare, and with 52 B
  of headroom it would be 12 B over. On the bench the SSD1306 image's heap and stack, with
  its frame buffer, came no closer than 234 B. Every other display keeps 4,096 B.
- **About on a 128x64 panel takes seven presses** before RIGHT sends the report (1.3.0 took
  up to six): each full page waits for a button, and the page has grown - the library names
  the panel `SSD1306 128x64 SPI` now, which takes two lines of its 21 columns.

### What could harm a machine

- `TEST*` is never driven HIGH. It is asserted as the library asserts it - the latch LOW, then
  the pin an output - and let go as it lets go - an input, then its pull-up - in the check
  before every take, in the bus check and in the Signal Generator. The Signal Generator
  asserted it by its latch alone, which held only because the check before left the pin an
  output.
- A take of the bus goes by what the library answers: when `TEST*` does not read LOW 5 us
  after it is asserted, nothing is held and nothing is driven.
- The library no longer drives `INT*`, `WAIT*` or `TEST*` HIGH at start: nothing fights an
  Expansion Interface that asks.
- The DRAM refresh runs at `OCR2A = 200` again after everything that sets Timer 2 up. With
  library 2.2.1 as it is, `begin()` after the Bus Check would have left no refresh at all, and
  every take would have run it at the library's 89.
- The refresh interrupt writes its period first, at every interrupt: 3 cycles, about 1.5%
  more of the processor while the bus is held. The library arms the refresh with its own
  period at the end of each take; when another interrupt delays the harness's own setting
  past the first compare match, the first refresh ran at 89 - earlier, not later, so not a
  hazard, but against the rule that the timer is as the harness set it while the bus is
  held (constraints, sections 3 and 4). Now no bus pin moves before the period is 200.

### What looks different

- About and the report name the ST7796 `ST7796S 480x320`.
- The ST7735 is the library's own provider, reported as 160 x 128 as before.
- About on 128x64: seven presses to its last page, the display's name on two lines (above).

### A Workbench bench

`workbench/M1TestHarness.wbench`: the harness on a Mega with the M1 Shield, the ST7789
320x240, the joystick, an SD card and a 16K Model I, revision E, built from the library
checkout beside this repository ([workbench/README.md](workbench/README.md)). On the
Workbench's Model I the Bus Check ends FAIL - data, address and strobes read as stuck high
under `TEST*` - as it does for 1.3.0: a gap in how the Workbench models the bus under `TEST*`,
not a fault of the harness or the library. The Workbench also reports the Model I's DRAM rows
going 2 ms without refresh during the Bus Check: its raw hold of `TEST*` runs without refresh
on purpose (constraints, section 5), on a Model I as well. An agent's `wb_build` passes only
the properties of its own call, not the bench's; the window passes the bench's.

### The bench, the models and the documents

- The board models' bus cycles are 2.2.1's, and the fault dictionaries are computed again
  from them: on the Rev G the probes see three faults of the address decoder more - one of
  the strapping block Z3, two of the 74LS156 Z21 - since a bank its decoder never selects
  now reads `00` instead of echoing the byte written; the interface alone is as before.
- The simulated bench reads the library's new lines. Where nothing answers it reads `00`
  now, not the last byte written: the library clears its data latch after a write
  (constraints, section 20). So hardware detection reads `00/00` above 16K on the bench,
  where it read `5F/5F`, and DRAM Single's Repeated Write finds a missing bank by itself; the
  check of two values after it is held by the host tests.
- A start without a reset, while the serial port is sending, can leave the firmware silent -
  with library 1.4.0 as well, at other moments. The bench's scenario now jumps half a second
  into a DRAM test, where nothing is being sent; the gap, its likely cause and a candidate
  fix are in [TODO.md](TODO.md).
- The constraints read against 2.2.1: the refresh and `begin(2)` (sections 2-5), the pin map
  (8), `readIO()`'s 1.25 us (16), `asmWait()` (17), what an undriven line reads (20), pin 39
  (21), the shared lines (22); line citations point at 2.2.1. The library's issues in
  TODO.md that 2.2.1 settles are ticked, with the version that settled each.

### Footprint

| Build | Flash | Static RAM |
| --- | --- | --- |
| PlatformIO, `mega2560_ci` | 211,022 | 3,528 |
| Arduino IDE / arduino-cli | 211,950 | 3,641 |

Bytes, with the ST7796 display. 1.3.0 was 198,792 and 3,190 (`mega2560`, library 1.4.0) and
199,758 and 3,305 on the Arduino path. The largest builds are 213,626 (SSD1306) and 3,822
(SH1106); every image's near flash data ends at least 20 KB below 64 KB, the SSD1306's at
`0xAF6A`. The every-option image is 221,556 and 3,590, held to the part's limits as before.

### How it was verified

- Both build paths: the nine displays on the Arduino path against the library checkout at
  `7551221`, every one within its budget and without a warning in the harness's own files;
  `mega2560_ci` and the every-option image with `-Werror`.
- 758 host tests, plain and with the sanitizers. The library-behaviour tests of the board
  models that described 1.4.0 - an unanswered read echoing the last write, `begin()` against
  `INT*`, `TEST*` asserted by its latch alone - describe 2.2.1; no expectation of the
  diagnosis, the probes or the fault tables changed.
- The fault tables computed again from 2.2.1's bus cycles, every fault a probe sees led back
  to its part by the generator's own check.
- The simulated bench, on the PlatformIO image and on the Arduino image of the ST7796: the 48
  short scenarios (46 passed, the 2 that need a Level II ROM image skipped, as before), the
  23 long ones and the bench's 32 self-tests; the two scenarios CI runs on the every-option
  image. No binding rule broken.
- Arduino Workbench: the bench built and walked as 1.3.0 was - boot, Bus Check, the main
  menu, the joystick, About and its report, the oscilloscope - with the boot log naming
  library 2.2.1 and the ST7789 320x240.
- `scripts/check.sh`: 19 checks pass; 6 and 15 compare local copies and were run where there
  are none, 10 needs the netlists.
- **No machine has run it.**

## 1.3.0 - 2 December 2026 - Codebase sweep: safety, correct results, usability, support and cleanup

A sweep of the whole codebase - 34 finders, a verifier per subject, an independent pass and
a critic - found 377 things to do. This release does them in eleven phases: the instruments
that test the firmware first, then what could harm a machine, results that described the
wrong machine, what misled the operator, the documents, the features that were half built,
the bench and CI, a cleanup that changes nothing visible, and the fault model. Five are not
done: four cost more than they give (log names unified, two log tags renamed, Target on
About, the lower-case modification on the board models), and one waits for a measurement on
hardware (TODO.md).

**Read before installing:**

- **Still none of it has run on a machine.** Versions up to 1.0.x ran on the author's Model
  I; everything since has run on builds, host tests and the simulated bench. What to check
  first on real hardware is in [TODO.md](TODO.md).
- **The Signal Generator no longer drives `INT*` and `WAIT*` HIGH push-pull.** HIGH on those
  two lines is the pin let go with its pull-up on: the interface's `INT*` is open
  collector, and a push-pull HIGH fought it (constraints, section 22).
- **The bus is taken only when `TEST*` reads LOW,** and a line the last Bus Check found held
  is not driven at one press: HW Detection, the RAM suites and the Keyboard tester ask
  first. A Rev A's own pattern on an unset board does not count as held.
- **Some buttons mean something new.** Target opened from the main menu: MENU leaves the
  setting as it was. LEFT on Diagnosis opens a page that asks before the ledger and a swap
  are forgotten. A test opened from Diagnosis leads back to it.
- **Seven songs are new.** The themes still under copyright are replaced with public-domain
  melodies; Tetris is the folk song Korobeiniki and keeps that name.
- **Releases carry notices and a source archive.** The source stays MIT; the `.hex` images,
  which contain GPL code, are distributed under GPL-3.0 terms.
- **The ledger suspects more.** The fault model now holds inputs that hold their whole line,
  open CMOS inputs and open pull-up resistors: with `D7` held low the DRAM and the video RAM
  of bit 7 are suspects, where they were undecided; with `INT*` held low on a Model I alone
  its pull-up R50 is a suspect beside the connector; and a CMOS chip is at best partly
  tested. Where a line is held the list is longer: up to 16 parts on the Rev G (13 before)
  and 34 with an interface (14).

### What could harm a machine

- Near flash data is kept below 64 KB on every image, measured by `size_check.sh` with a
  256-byte guard; before, the SH1106 and all-options images read texts past it as garbage.
  The fault tables moved to far flash.
- The build refuses a library commit whose pin map differs from constraints section 8.
- A restart without reset releases the buses and refresh first.
- Nothing is driven unless `TEST*` reads back LOW; a held `TEST*` is left undriven.
- The Signal Generator's HIGH on `INT*` and `WAIT*` (above).
- Power order, the interface's two connectors and what contributors must not do are in the
  documents (constraints, CONTRIBUTING, the pull request checklist).

### Results that describe this machine and this run

- Forgetting the evidence forgets the menu marks; a run without a verdict clears its mark,
  turns the LED off and ends with the MENU prompt, on every screen.
- The DRAM size follows detection until the operator sets it; "not set" instead of 0KB.
- A single RAM algorithm does not pass where no memory answers; a stopped pass says
  stopped and keeps its counts.
- Evidence is kept only for a board the target has; "nothing answers" only when nothing
  ever answered; one bad cell is a failure, not something that comes and goes.
- `INT*` held low on a Model I alone is a ledger failure; the quick probes follow the board
  family, ask the gap at 3400-37DF on a Japanese board, and keep the lower-case bit out of
  the stock table.
- "Looks right?" counts only after All Characters and Frame; port reads are settled; `INT*`
  is sampled once it has had time to rise; buttons pressed before a screen has spoken do
  nothing.
- A swap is judged when the owed test notes nothing, and a pending swap is in the report.

### The operator

- A page filled exactly no longer hangs the 128x64 boot; a full page shows that it waits;
  results wait for a button; Help and the menus page on 128x64 panels, with the page in the
  title; 21-column panels keep checksums, chip names and verdicts whole.
- A refused action says why, on the row ("No bus") and in a notification that fits.
- HW Detection stays on screen when opened on request; Diagnosis shows its conclusions
  first and the parts on DOWN; the RAM summary comes back on RIGHT.
- Every judging screen announces its verdict, LED and log first; Welcome names Target as
  the next step; the joystick has a repeat guard and its gates want a centred stick.
- EI Check shows bit 6 of `37E0` beside `INT*`, and asks whether `37E0` is decoded on each
  line its select decodes ("Kept by 37C0 to 17E0"); EI Single and EI Viewer are new.
- The cassette suite keeps a result; Target listens for a running machine's keyboard scan
  before it takes the bus.

### Diagnosis and the fault model

- The bus check's verdict on each line is one piece of code (`BusLineCheck.h`) that the
  screen runs on the Mega's pins and the fault tables on the board models.
- New faults: every input shorted inside its chip, holding its whole line; every input of a
  CMOS part open, which no probe clears; every pull resistor open, in the tables where a
  probe sees it (three on the Rev G). Faults on which the model does not settle are left
  out and named.
- The ledger's evidence is in the log as sets, and `scripts/diagnosis/replay.cpp` replays a
  log on a PC with the firmware's own code.

### Log and support

- EI Check's failures are errors with what failed; ROM Detection has its START line; Detect
  and Report have one key per value; the Report has the build path, the library commit,
  the display and the lowest free memory; an out-of-memory line has its figures; the
  failed probe, the bus check's START fields, a dropped swap and the canary's readings are
  logged.
- `check.sh` checks every log line against conventions 3.1.
- Troubleshooting has a row for every failure text; a bug form for operators without a PC;
  third-party notices, the songs' provenance and a security policy.

### The bench, CI and releases

- The bench refuses malformed scenarios, sees a restarted firmware, counts only true
  refresh cycles, bounds the fights it exempts, checks the shared lines, the ground pins and
  the refresh timer, finds menu rows by label, and every scenario closes with its rules.
- New on the bench: ROM sums and strap faults, Rev D and Rev E, a running Z80 that scans
  the keyboard, the mirror, viewers and Cassette, the all-options image.
- CI runs the bench on the images a release publishes, keeps images, ELFs and logs, runs the
  long set and cppcheck weekly, the host tests with sanitizers and on macOS; releases have a
  dry run, SHA256SUMS and provenance; Python requirements are hashed.

### Cleanup that changes nothing visible

Value-to-text lookups as flash tables, one bus adapter, one table of screen names, shared
strings, helpers for notifications, confirm windows, line drives, text and bit counts,
addresses defined once, logging at the outcome's level, each header's functions in its own
file, names per the conventions, shared test helpers, and dead code removed. Proven by
byte-identical images, symbol diffs and bench traces line by line.

### Footprint

| Build | Flash | Static RAM |
| --- | --- | --- |
| PlatformIO, `mega2560` | 198,792 | 3,190 |
| Arduino IDE / arduino-cli | 199,758 | 3,305 |

Bytes, with the ST7796 display. 1.2.1 was 191,312 and 3,367. The fault tables are in far
flash; every image's near flash data ends at least 21 KB below 64 KB, the default's at
`0xA38A`. The budgets CI holds every display's build to are 210,000 B of flash - 200,000
before this release, whose build-outs passed it - and 4,096 B of static RAM, 3,550 B for the
two OLED builds; the largest builds are 201,300 (SSD1306) and 3,493 (SH1106).

### How it was verified

- Both build paths for every commit that changes the firmware; at the end of each phase the
  nine displays on the Arduino path and the all-options image, with where their flash data
  ends.
- 757 host tests, built with clang and with GCC 15. A fix began with a reproducer - a host
  test or a scenario - that failed before it and passes after; where nothing here can see
  the defect (a hang inside the library on a panel the bench does not draw, a panel's
  orientation) the arithmetic is tested on the host.
- The four regenerations of the fault tables each passed `gen_dictionary.py --full-check`.
  The first two left the tables as they were; the other two change them on purpose, and
  every scenario that names a suspect was gone through.
- The 71 scenarios of the simulated bench on the final image: none failed or was skipped,
  and no binding rule was broken in any of them.
- **No machine has run it.**

## 1.2.1 - 25 November 2026 - Swap and confirm, a second sign of an interface, the bench against a logic analyser

The four things 1.2.0 ended with as suggestions, built: the parts ledger offers a swap and
says whether the fault went with the chip; Target knows an Expansion Interface that shows no
clock; the bench's bus cycles can be compared with a logic analyser's; and the host tests
run in a third of the time.

**Read before installing:**

- **Still none of it has run on a machine.** What to check first on real hardware is in
  [TODO.md](TODO.md); the first item there needs no Model I at all.
- **Target can now write.** Only where its reading has found nothing - no sign of a
  Model I, no interface's clock - and no data line is held: two cells at `8000`, at `C000`
  and, if one of those answered, at `4000`, each put back. A Model I that gives a sign of
  itself is never written to by it (the user guide's "What it cannot see" has the one that
  gives none).
- **Diagnosis has a use for SELECT**, when its last line offers a swap. During a swap the
  harness has to stay on: what failed before is kept in its memory and nowhere else.

### Diagnosis: swap and confirm

- **The offer.** When the ledger has its suspects and no test is left that would tell them
  apart - it asks for none, or for one that has been run and did not decide - its last
  line offers a swap: `SELECT: swap Z19 with Z18 (4116)`. The suspect, and a part of the
  same type on the same board that is tested good, the nearest in number. Never a ROM or
  the character generator, which are of one type and hold different contents; never the
  two blocks of straps.
- **Entering it.** SELECT opens a second page: which two chips, and what to do - switch
  off, swap them if both sit in sockets, switch on, leave the harness on. RIGHT says "they
  are swapped"; MENU leaves everything as it is; SELECT does nothing there, so two presses
  of one button cannot forget the record.
- **The tests again.** A swap forgets what was recorded - it was found about another
  arrangement of chips - and the top of the ledger leads through the tests that had run:
  `Run again: Bus Check (RIGHT)`. A RAM test that had found something has to run as the
  whole suite: the quick probe of HW Detection asks the same bit and passes a single bad
  cell.
- **The verdict**, when all have run:

  | The ledger says | When |
  | --- | --- |
  | Now at Z18: it went with the chip | something else fails than before, and the socket the suspect's chip went into is a suspect for it |
  | Still at Z19, with another chip | what was asked again came out as before. The next suspect is offered; this socket is not offered again |
  | Nothing fails now | what had failed has passed: a bad contact, or a fault the chip's new place does not use |
  | Something else fails now | other things fail, and that socket does not explain them |

- **Sound without knowing the pin.** The tables say which part a fault is in, not which
  pin. The verdict never guesses what the moved fault looks like: it judges what the tests
  find afterwards with the same tables, and the partner had to be tested good where it
  sat. On the model of a Rev G, every pin fault of a DRAM and of a video RAM chip that
  makes the chip a suspect with somebody to swap with ends, moved to the partner's
  socket, as "went with the chip".
- The evidence now records which test it came from, so that "the same tests again" can be
  asked for.

### What is on the cable

- **Memory as a second sign of an Expansion Interface.** Target knew an interface by the
  bit of its clock alone. One whose clock has stopped, or whose status buffer does not put
  the bit on the bus, was "nothing". Where the reading has come to nothing it now asks
  whether memory answers at `8000` or `C000` and not at `4000`: that is an interface alone,
  proposed as "EI alone?" and waiting for you as before.
- Memory that also answers at `4000` is a main board's: "Model I".
- Next to a Model I an interface that shows no clock is still not proposed. There are main
  boards with 48K on them, and memory at `8000` beside a Model I may be the board's own.

### The simulated bench

- **A trace.** `trace start <name>` and `trace stop` in a scenario write the six strobes,
  `MUX` and `TEST*` to a VCD file as a logic analyser on the cable would record them, with
  each pin's time corrected to the end of the instruction that writes it.
- **The comparison.** `scripts/trace/compare.py` puts a capture of the real harness, with
  nothing on its cable, beside that trace. It compares the shape of each kind of bus cycle
  and what a simulator is most likely to get wrong: the refresh pulse's period, how soon
  after a cycle the refresh that waited gets in, the time from one read to the next, and
  how long 128 refreshes in a row take - 1.616 ms on the bench, of the 2 ms a row of the
  DRAM may wait. That margin has been calculated until now and never measured.
  [docs/simulated-bench.md](docs/simulated-bench.md) says how to make the capture: an
  8-channel analyser, three resistors, PulseView.
- `fault pin <part> <pin> none` takes a fault back, for a chip that has changed places.
- Three scenarios more, 36 in all: the swap that follows the chip (in the short set that
  CI runs), the swap that does not, and the trace.

### Host tests

- **Built with `-O1`.** The tests that run the board models were most of the time: 651 s
  before, 190 s after, on the same machine.
- **Built with GCC here for the first time**, as CI builds them. See Fixed.

### Fixed

- **A host test did not compile with GCC.** `test_probes` used `snprintf` without including
  `stdio.h`; Apple's clang lets that through. Nothing of 1.2.0 had been pushed, so CI had
  not said so yet: its first run would have failed.
- **The bench took any word for "open".** `fault pin Z19 14 opne` was a pin left open. It
  is refused now.

### Documentation

- The user guide has the swap step by step, with what each verdict means and what a swap
  cannot do, and Target's new question with its limits. Troubleshooting, the architecture
  notes, the bench document and Help on the device follow.
- The idea catalogue ([docs/test-catalog.md](docs/test-catalog.md), section F) no longer
  lists the three that were built, and has four smaller ones that came up now.

### Size

| Build | Flash | Static RAM |
| --- | --- | --- |
| PlatformIO, `mega2560` | 191,312 | 3,367 |
| Arduino IDE / arduino-cli | 192,252 | 3,480 |

Bytes, with the ST7796 display. 1.2.0 was 185,950 and 3,306: the swap is 5.1 KB and 61
bytes of that, Target's question 0.3 KB. The budgets CI holds every display's build to are
200,000 and 4,096; the largest builds are 193,780 (SSD1306) and 3,670 (SH1106).

### How it was verified

- Both build paths for every commit that changes the firmware; all nine displays on the
  Arduino path for the final image.
- 636 host tests, built with clang and with GCC 15. The rules of the swap and of Target's
  new question were each broken on purpose, in fifteen and in four ways, and their tests
  caught every one.
- The swap from the offer to the verdict on the model of a Rev G, and through the firmware
  image on the bench in two scenarios; Target's question on the models of every main board
  revision, of the interface with and without clock and memory, and of the bare cable.
- The 36 scenarios of the simulated bench on the final image: none failed or was skipped,
  and no binding rule was broken in any of them.
- The comparison tool against a capture made up from a recording, with one thing changed
  at a time; and the bench's own trace against itself and against a copy sampled at
  24 MHz. **No logic analyser has been near it.**
- **Not on a Model I, and not on an Expansion Interface.**

## 1.2.0 - 23 November 2026 - Diagnosis by elimination, a simulated bench, an Expansion Interface tester

The harness learns to say which part is at fault, is exercised against simulated boards
before it meets a real one, and can test an Expansion Interface on its own.

**Read before installing:**

- **None of what is new has run on a machine.** It was written against models of the boards
  that are generated from their schematics, and run on a simulated bench with those models
  on the Mega's pins. Where a model is wrong about a board, what rests on it is wrong with
  it. What to check first on real hardware is in [TODO.md](TODO.md).
- The start has a new first step, **Target**: what is on the cable. It proposes, you
  decide; it moves on by itself unless what it proposes changes what the harness does to
  the bus.
- Three new rows in the main menu: **Target** and **Diagnosis** after Board Rev and HW
  Detection, **Exp Interface** before About. Video > Test Screens has a new last row,
  **Looks right?**. The other rows are where they were.
- **Diagnosis names parts on a Rev G**, with an Expansion Interface or without, and on an
  Expansion Interface alone. It goes by Board Rev and Target: set them first. On other
  boards it lists what failed and names no part.
- **An Expansion Interface has two bus connectors.** The harness goes where the Model I's
  cable goes. On the other one the interface drives the bus itself; the firmware refuses
  the bus there only if it hears a running Model I behind the interface.

### Diagnosis

- **Probes.** What a test finds is recorded as probes, one yes or no each: "data line 3 is
  not held low", "bit 3 of the DRAM keeps what is written to it". 122 of them. The bus
  check, HW Detection, ROM Detection, the RAM suites and the EI Check record them; HW
  Detection also runs a few hundred bus cycles of quick probes for it.
- **Fault dictionaries, computed.** A model of the board is given every fault it can hold -
  each pin of each chip held low, held high or open, each chip out of its socket, each
  line of the connector shorted - and the firmware's own probe code is run against each.
  The tables that come out are in the firmware, and to read in
  [docs/reference/parts-coverage.md](docs/reference/parts-coverage.md). Nobody wrote a list
  of "parts on the path".

  | Machine | Faults | Seen by a probe | Alone a suspect, of those seen |
  | --- | --- | --- | --- |
  | Rev G with its keyboard | 2,154 | 55 % | 32 % |
  | Expansion Interface alone | 1,560 | 63 % | 49 % |
  | Rev G with Expansion Interface | 3,642 | 58 % | 39 % |

  Every fault a probe sees was then taken back through the firmware's elimination, and
  names its part.

  The third table is not the first two side by side. A fault on an address or select line
  of one board makes it answer where the other's memory is; on the model, 15 of the
  interface's faults then pass a probe they fail alone, and its own table would clear the
  faulty part in 5 of them. The ledger reads one table, the one for what Target says is on
  the cable.
- **Elimination** (`Diagnosis.h`). A probe that passes clears a part of exactly the faults
  that would have made it fail. A failure keeps its suspects. A part that only failed
  along with a suspect - every chip on a data line that something holds low - is
  *undecided*, not suspect. A probe that has both passed and failed clears nothing.
- **The Diagnosis screen**: how many parts are in which state, the suspects with what each
  explains, what failed and no part explains, and the test to run next - the one that would
  split the suspects - which RIGHT opens. LEFT forgets what was recorded. The same goes to
  the serial log and into the About report.
- **Three kinds of good, kept apart.** *Tested good*: a test would have caught the fault.
  *Seen working*: the machine ran its ROM - its prompt was on the screen, or its keyboard
  scan was heard on the bus - which it cannot do without its Z80, clock and gating. *By
  eye*: you found the picture right on the test screens.
- **A clear is at the harness's speed.** A slow chip or one that fails warm passes. The
  screen and the guide say so.

### What is on the cable

- **Target** listens before it drives - do `RAS*` and `RD*` move, is pin 39 at ground - and
  then reads three places without writing: where the ROM is, the keyboard port, and the
  Expansion Interface's clock, which a bus with nothing on it cannot imitate. It proposes a
  Model I, a Model I with an Expansion Interface, an interface alone, or nothing. One sign
  of a Model I is enough: a main board with a dead ROM is not an empty cable.
- **With an interface alone** the bus check leaves out what only a main board has: no
  listening for a Z80, no RESET prompt, `INT*`, `WAIT*` and `TEST*` read with the Mega's
  own pull-ups, `INTAK*` not judged. The start then goes to the main menu.
- **The outward connector of an Expansion Interface** is recognised when `RD*` moves and
  `RAS*` never does, and nothing takes the bus while that is the target.
- **Revision hints.** HW Detection says which board revisions fit what it sees - pin 39,
  what the board holds under `TEST*`, bit 6 of video RAM - and warns when the revision that
  is set is not among them. It sets nothing. A stock Rev G and a Rev A are singled out.
- **Pin 39** of the connector, which is +5 V on some boards and ground on others, is read
  in one place and never driven; a check holds the source to that.

### Expansion Interface

- **Exp Interface > EI Check**: the clock's bit at `37E0` and its mirror, that the
  registers next to it do not answer it, `INT*` with it, forty requests in a second, and
  both banks of RAM. Nothing is written to `37E0`-`37FF`. Only what an empty cable cannot do
  is judged; the printer's and the floppy controller's status are shown.
- **Exp Interface > EI RAM**: the RAM test suite from `8000`, on the banks where memory
  answers, with the interface's chip names. It runs with no Model I on the cable.
- **The parts ledger of an interface alone**, and of a Rev G with one.

### Board models and the simulated bench

- **A model of each board from its netlist** (`scripts/boardsim/`, `test/support/boardsim/`):
  Rev A, D, E and G, the keyboard, the Expansion Interface. Each part type has a small
  behaviour; faults go onto pins and nets. The models reproduce what the reference
  documents of the machine, and the host tests run the firmware's logic on them.
- **The simulated bench** (`sim/`, [docs/simulated-bench.md](docs/simulated-bench.md)): the
  firmware image that PlatformIO builds, in an AVR simulator, with a board model on its
  pins and a script at its buttons. Monitors turn the binding rules into assertions: no
  write cycle at `37E0`-`37FF`, no driven data against the keyboard's buffers, no bus pin
  driven without `TEST*`, pin 39 never an output, how long two outputs fight, the longest
  gap in DRAM refresh. 33 scenarios; CI runs the short set of 17.
- 602 tests on the development machine, where 1.1.0 had 284.

### Safety

- **Signal Generator**: with `RAS*` low and an address in `3800`-`3BFF` the keyboard's
  buffers drive the data bus, whatever `WR*` does. Driving data there is now a hazard that
  asks first, and the address counter steps over the range.
- **Asking whether a line is driven at all** (`pull()`, new): the data bus is read against
  both states of the Mega's pull-ups. An undriven line keeps its charge, so the Mega
  discharges the lines first: it drives them for two instructions, with no strobe active,
  which is no write cycle.

### Fixed

Found by the models and the bench, each with a scenario or a test that failed first.

- **HW Detection** called one bad DRAM chip "no DRAM answered". It now says that memory
  answers and which bits come back wrong.
- **RAM tests**: the LED, the per-chip log lines and the RESULT line come before the
  summary, which pages and waits for a button. A log captured unattended used to end
  without a verdict when three banks were tested.
- **Bus Check on a Rev A**: the three lines that board holds by design were reported as
  stuck, every time, also with Board Rev set to Rev A. They are now shown as held by the
  board and not counted; with another revision set, the check says that this is the
  pattern of a Rev A.

### Documentation

- The user guide has Target, Diagnosis and Exp Interface; troubleshooting has tables for
  the three; the architecture document says where the new logic lives and what is
  generated from what.
- `docs/constraints.md`: the keyboard's select, what `TEST*` switches off and on,
  `SYS_RES*` as an output of the main board, the Expansion Interface's connector, and what
  the models added to sections 19, 20 and 22.
- `docs/test-catalog.md`, section F: the ideas that came up and were not built, ranked.

### Size

| Build | Flash | Static RAM |
| --- | --- | --- |
| PlatformIO, `mega2560` | 185,950 | 3,306 |
| Arduino IDE / arduino-cli | 186,922 | 3,419 |

Bytes, with the ST7796 display. 1.1.0 was 134,034 and 2,858. The three fault dictionaries
are 21 KB of the flash. The budgets CI holds every display's build to are 200,000 and
4,096; the largest builds are 188,450 (SSD1306) and 3,607 (SH1106).

### How it was verified

- Both build paths for every commit that changes the firmware; all nine displays on the
  Arduino path for the final image.
- 602 host tests, among them the firmware's own probe and elimination code run on the board
  models.
- For each of the three fault dictionaries: every fault a probe sees, put back onto the
  model and taken through the elimination, names its part or the group the coverage
  document lists as inseparable from it.
- The 33 scenarios of the simulated bench on the final image: none failed, no binding rule
  broken in any of them.
- **Not on a Model I, and not on an Expansion Interface.**

## 1.1.0 - 21 November 2026 - Codebase sweep: safety, correctness, cleanup and supportability

Outcome of a full audit of the firmware, its documentation and its build: 462 findings in
twelve areas, from which this release fixes what could damage a Model I or mislead whoever
repairs one, removes what was dead, and finishes what had been started.

**Read before installing:**

- Tests no longer start by themselves. The DRAM and VRAM tests wait for RIGHT.
- New rows: Bus Check, Shield Test and Help in the main menu; DRAM Single, VRAM Single and
  ROM Dump in their menus. The order of the rows that were there is unchanged.
- Two tests are experimental and off unless the firmware is built with
  `HARNESS_EXPERIMENTAL=1`: the cassette tests and the crosstalk check.
- The changes were verified by building both ways for every display, by 284 tests on the
  development machine, and against the Model I's schematics. What those cannot show is for
  the bench: the limits of the experimental tests, how the screens look on the displays,
  and the checks that depend on how a real machine behaves on its bus.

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
  and shown as "n/a (not tested)". With the modification set (Video > Lowercase Mod) it is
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

- **Memory viewers** (ROM, DRAM, video RAM).
  - With 48 KB of DRAM, paging down past the last page wrapped to address 0000, and paging
    up from there did nothing. Paging stops at the last page.
  - On displays narrower than 240 pixels every line wrapped and the dump stopped mid-page
    for a button press, with the bus held. A line now holds as many bytes as fit: 16, 8 or
    4, and on the narrowest panels the hex without the character column.
  - The first line shows where the page is: `DRAM 4000-420F of 7FFF`.
  - The ROM viewer includes socket D (`3000-33FF`), whose checksum ROM detection reports.
  - Hex is upper case.
- **Bus diagnostic** lists stuck lines by name: `A1, A2` used to be printed as `A1 2`, which
  reads as A12. Control lines carry the names of the schematic, `RAS*`, `SYS_RES*`.
- **Signal Generator** shows what is on the pin.
  - A line's row reads `Float`, `LOW` or `HIGH`. It read "Active" where the serial log said
    "off", and MUX, the one active-high line, needed a special case.
  - Rows are named for the lines: `TEST*`, `RAS*`, `RD*`, `INT*` instead of "Test Signal",
    "RAS Signal", "Read Signal", "Interrupt Signal". "Address Count" and "Data Count", which
    set the time per step, are `Addr Step` and `Data Step`.
  - The address patterns are shown as the 16 bits that are driven (`0x5555`), and a
    counting bus shows where it is (`Count 0x1234`).
  - The log is written after the pin is set, in the words of the screen:
    `Signal Generator: RD* = LOW`.
- **Oscilloscope** on the OLED panels: the plot stayed empty, because the display was never
  told to show what had been drawn.
- **Keyboard tester.**
  - A held key stays highlighted for as long as it is held; it went dark after 500 ms.
  - A key that is already closed when the screen opens - held, or stuck - is shown in
    yellow, counted under the keys and named in the log. It used to look like a key nobody
    had pressed.
  - Both SHIFT keys of the drawing go dark again after a press; the right one stayed lit.
  - After switching the view, the header shows the new view's name.
  - RESET of the progress asks first: press RT twice within three seconds.
- **Video.**
  - Mirror: the bottom row of the Model I's screen can be scrolled into view on displays that
    show fewer than 16 rows. Before the first read it says "Reading VRAM..." in the middle
    of its area; on small panels its "No Content" was drawn off-screen. OLED panels are
    updated once per pass over the screen instead of once per character.
  - "Char Gen" switches between A and B (it stuck on B) and is still shown after
    leaving and re-entering the menu.
  - "Char Mode" switches from the mode the menu set last, not from a port read that
    the library does not let settle, and logs what the port reads afterwards.
  - The "Frame" test screen has a visible right edge in 32-character mode.

- **RAM tests** say what they found.
  - The summary starts with `=== RESULT: PASS ===` or `=== RESULT: FAIL ===` and the range
    that was tested. Pass or fail used to be the colour of a digit under "--- Summary ---".
  - Every pass ends with its own result on its line: `March C- ...... FAIL (12)`.
  - A FAIL shows where the first wrong read was (`First: 4A31 exp 0xFF wrong bits 0x08`) and
    says where to look: the ICs with a count, or - when every bit of a bank has errors -
    power and connector first, then the lines all eight chips share.
  - "Total Errors" is "Wrong reads": one bad cell is counted in most of the 19 passes, and
    the old name read like a number of faults.
  - The DRAM tests warn when more memory is configured than was detected.
- **ROM detection.** A set of ROMs that is not in the table was a red "Unknown". It is "not
  recognised", yellow, with what to do next: a ROM version the table lacks reads the same
  way as a faulty set. A ROM area in which every address reads the same value is told apart
  from that: "no ROM answers", check power and connector. Checksums have four digits
  (`0x0ABC` was shown as `ABC`).
- **Menu footers** said "[M/<] Exit". LEFT does not leave a menu: it selects the marked
  row, which in the signal generator's menu is TEST*. They say `M:Back  LT/RT:Select`.
- **Prompts** ask for "any button". They asked for "any key" - the Model I's keyboard is
  not read there - and one for MENU where every button works.

### Changed

What things are called on the display. `docs/conventions.md` has the rules.

- **A screen has one name**, for its menu row and its title, short enough for the title of
  a 240-pixel panel:

  | Was | Is |
  | --- | --- |
  | Board Revision | Board Rev |
  | Bus Diagnostic (title: Diagnostic) | Bus Check |
  | Hardware Detection (title: Auto Detection) | HW Detection |
  | Memory Size | DRAM Size |
  | DRAM Test Suite, VRAM Test Suite | DRAM Tests, VRAM Tests |
  | ROM Contents (title: ROM Viewer) | ROM Viewer |
  | Test Suite (title: Cass. Tests) | Cass. Tests |
  | Remote Control: Active / Inactive | Motor Relay: On / Off |
  | Mirror (title: TRS-80 Terminal) | Screen Mirror |
  | Character Mode: 64 chars / 32 chars | Char Mode: 64 / 32 |
  | Character Gen: Gen A / Gen B | Char Gen: A / B |
  | Lower-case Mod: Enabled / Disabled | Lowercase Mod: Yes / No |
  | Signal Generator | Signal Gen |
  | Graphical Test, Matrix Test | Keyboard, Key Matrix |

- **"TRS-80 Model I" and "Test Harness"** everywhere; screens and log said "Model 1",
  "MODEL 1", "M1" and "Testharness".
- **Footers** use one form, `M:Back  RT:Reset  UP/DN:View`, and "Back" is the one word for
  leaving a screen (it was Menu, Exit, Back and "[M] Exit"). The oscilloscope's hint for
  LEFT follows what LEFT does: `LT:Hold` or `LT:Run`.
- `<` marks the current choice in every list. A row that cannot be selected says why
  (`Cass. Tests WIP`, `RD* needs TEST*`).
- The video test screens say what the Model I's monitor should show.

### New

- Main menu entry **Bus Check** runs the boot check again on request.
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

- **The keyboard test leaves a result in the serial log:** how many of the 52 keys were
  pressed, the keys that were not, by row, and - when they share one - the row or column to
  check ("check address line A3").
- **The serial log is a record** (115200 baud). Every line starts with the area it comes
  from, and the format is described in `docs/conventions.md`.
  - It begins with what a support request needs: version, build, library version, the DRAM
    refresh setting, display and free RAM.
  - Every test logs its start and one `RESULT` line with PASS, FAIL, INCONCLUSIVE, SKIPPED or
    ABORTED, so that a captured log can be searched for verdicts:
    `DRAM: RESULT FAIL errors=412 first=4A31 exp=FF bits=08 ms=184220`. The RAM tests add a
    line per pass and one per IC with errors, the bus check the stuck lines by name, ROM
    detection the four checksums.
  - A setting is logged where it is stored, when it changes:
    `Config: DRAM size 16KB -> 48KB`.
- **Build identifier.** The boot log and About show which commit the firmware was built
  from (`git describe`). PlatformIO and CI builds set it; a build from the Arduino IDE
  reads "dev".
- **About** shows the library version, the display size and the configured board and DRAM
  size.

Using it, on every display:

- **The RAM tests wait for you, and can be stopped.** The DRAM and VRAM tests say what they
  will overwrite and wait for RIGHT; they used to start by themselves after five seconds.
  Holding MENU stops a run. A stopped run has no verdict: `RESULT ABORTED`.
- **Songs** show how far they are and stop when MENU is held.
- **Start-up.** Any button skips the logo, which is drawn centred and undistorted. The
  welcome screen fits one page and says what the bus check will ask for; MENU there goes
  straight to the main menu, without the checks. The RESET step counts down its five
  seconds.
- **Menus remember.** Coming back to a menu lands on the row it was left from, and the
  board revision list opens on the revision that is set. The main menu shows what the bus
  check, hardware detection and the DRAM, ROM and VRAM tests said when they last ran:
  `PASS`, `FAIL`, or `INC.` for inconclusive.
- **Pages.** While a test runs, a full page is cleared and the run goes on; it used to wait
  there for a button, with the bus held. A result waits for a button.
- **Text fits the display.** Sentences are broken between words for the width there is:
  21 characters on the smallest panel, 79 on the largest. They were split by hand for 240
  pixels and broke inside words on anything narrower. The 128 x 64 panels have a short
  welcome text and short names for the RAM test passes.
- **The keyboard test and the oscilloscope take their sizes from the display.** Both ran
  off the edge of every panel smaller than 320 x 240. The keyboard test shows "37 of 52
  keys" and says when all have been pressed; on a monochrome panel, where "pressed" and
  "not pressed" were the same black, they are shapes.
- **The oscilloscope's title** says which page is shown and whether the plot is held:
  `Scope 2/6`, `Hold 2/6`. Lines that are active LOW have their asterisk (`RD*`).
- **Screen mirror.** SELECT holds the picture, and while it is held the Model I's bus is
  left alone; the mirror otherwise takes it twice a second. The footer says what the
  buttons do on this display, two bars show which part of the Model I's screen is in view,
  and 32-character mode is drawn as the Model I shows it: every second column, twice as
  wide. On leaving, the log says how often the bus was taken.
- **Joystick** (optional, off by default): held to one side it moves a page or a step every
  quarter of a second instead of running to the end.

Finished, from what had been started:

- **The bus check checks that it gave the bus back.** After its tests it releases TEST* and
  reads the line: HIGH is a pass; LOW in every sample is a fail, and the check then ends at
  the main menu with the pin left as an input. The check had been written and commented
  out, with a halt in it.
- **Control lines.** A line that the harness cannot pull HIGH is found with a pulse of five
  microseconds instead of by holding a possibly shorted line HIGH. INT_ACK*, which the Model
  I makes from two lines the harness holds HIGH, is read: LOW there is reported as
  inconclusive. The two empty checks are gone.
- **ROM.** ROM Detection shows the addresses each checksum covers. **ROM > ROM Dump** sends
  the four ROM areas to the serial port as text, sixteen bytes to the line, between a
  `ROM: DUMP BEGIN` and a `ROM: DUMP END` line with the checksum. HW Detection also reports
  which ROM set the machine has and its character mode.
- **RAM tests name the passes that failed** ("Failed passes: 2 of 19" and their names, or
  "all 19"), and **one algorithm can be run on its own**: DRAM > DRAM Single and Video >
  VRAM Single list the twelve; a row runs the passes of that algorithm on the configured
  range. Such a run leaves the result beside "DRAM Tests" and "VRAM Tests" alone.
- **The board revision is used.** With one of the TEC entries set, the RAM tests name the
  chips of a Japanese board (DRAM Z22 to Z15, video RAM Z10 and Z9) and test all eight bits
  of its video RAM. With no revision set they say that their names are those of a US board.
- **Experimental, in a build with `HARNESS_EXPERIMENTAL=1`** - both judge against limits that
  come from the circuit diagrams and have not been confirmed on machines:
  - **Crosstalk** in the bus check: one line at a time is pulled LOW against the pull-ups of
    the others, and a line that follows is reported with the line it followed. A pair is
    reported as inconclusive, never as a fail. The write strobes are never pulled. The old
    test, which was never run, drove lines against each other.
  - **Cassette tests**: eleven steps over the motor relay, the three levels of the output
    and the input flip-flop, through the cassette cable. Each step measures and says PASS,
    FAIL, NO ANSWER or "DONE (no check)", with what it read; the old steps printed a green
    OK whatever came back. CR2 is never an output. Holding MENU stops the run.

For support - telling what is wrong with the machine from what is wrong with the test:

- **The bus check listens first.** Before it drives anything it listens to RAS* and RD*:
  a running Model I changes them thousands of times in ten milliseconds. "Listening for
  the Model I... no activity" means off, not connected, held in reset, or a CPU that does
  not run - and the texts that follow start from that instead of listing chip faults.
  The checks run either way.
- **A takeover that cannot be trusted is not blamed on chips.** The RAM tests, ROM
  detection and hardware detection read the start of the ROM when they have the bus and
  compare it with earlier takeovers. If it reads differently, a RAM test ends
  INCONCLUSIVE with "The ROM read differently than before: the bus is not reliable right
  now."
- **Report.** RIGHT in About writes the unit's identity, settings and last results to the
  serial port, between `Report: BEGIN` and `Report: END`, to paste into a support request.
- **Dumps.** RIGHT in a memory viewer sends its whole region to the serial port as text.
- **Snapshot.** SELECT in the oscilloscope writes the bus as one line: address, data, and
  the control lines that read LOW.
- **Shield Test** (main menu): the six buttons, the LED's seven colours and, where fitted,
  the joystick - whether the harness itself works. **Help** (main menu): six pages on the
  buttons, start-up, the tests, the LED, reports and where to start when nothing passes.
- **A display that does not start** is reported in the log and by a red LED instead of
  being drawn to.

### Build and repository

- `LICENSE` (MIT), `SECURITY.md`, `CONTRIBUTING.md`, issue forms that ask for the system
  report and the serial log, and a pull request checklist.
- **Releases.** Pushing the tag `v<version>` builds the firmware for every display option
  and publishes a release with one `.hex` per display. The version in the firmware, the top
  entry of this changelog and the tag have to agree (`scripts/version.sh`).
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
- One implementation where there were copies. The three memory viewers are one screen; the
  bus diagnostic and the Signal Generator share one table of the control lines and their
  names; the Signal Generator's nine copies of every per-line function are one indexed
  table; the keyboard tester draws from flash tables instead of rebuilding its layout in
  RAM ten times a second; the songs are one table. Together with the fixes above: 6.7 KB
  less flash and 980 B less static RAM than before this phase, and several hundred bytes
  less in the screen objects.
- The bus diagnostic's 450-line run is a list of named steps, and the RAM tests' nineteen
  passes are a table (`RamTests::PASSES`) that the screen runs in a loop.
- Host tests now also cover the viewer's layout and paging, the lists of stuck lines, the
  Signal Generator's settings and guards, the keyboard tables and the key test's state, and
  the mirror's scroll range, the suite's pass table, the first wrong read of a pass and the
  checksums of a ROM area that reads one value: 161 tests.
- CI compiles the sketch for each of the nine display options, with the driver libraries
  pinned (`config.h` lists them). Until now only the default display was ever built.
- Host tests also cover what the display work computes: word wrap, the sizes of the
  keyboard test and of the oscilloscope on every supported display, the mirror's bars and
  its 32-character columns, the logo's scale, song timing and the joystick's repeat rate.
  284 tests.
- Source layout: every class has one public, one protected and one private section in that
  order, everything non-public starts with an underscore, and `screens/` has one folder per
  main-menu entry. The sources are formatted with clang-format 19.1.7, and
  `scripts/check.sh` and CI check that they stay formatted.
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

- **For whoever uses the harness:** the README says what it is, what to know before
  connecting it, how to install and build it and what each menu row leads to;
  `docs/user-guide.md` goes through every screen - what it does, what it does to the
  Model I, how to read its results - and `docs/troubleshooting.md` from what you see to
  what to do.
- **For whoever changes it:** `docs/architecture/current-app.md` describes the firmware as
  built - the screens, who takes the bus and how, where state and logic live;
  `CONTRIBUTING.md` and `.github/copilot-instructions.md` state the rules against the code
  as it is (the latter described the serial tool this firmware replaced).
- Every screen class has a comment in its header: what it is for, what it does to the
  Model I's bus and memory, and how it is left. Comments that told the history of the code
  say what holds now.
- The design documents no longer quote the code as it was before this release: twelve
  algorithms in nineteen passes, one guard for every bus takeover, the board revision set
  and not detected. Size figures are kept in one place, `docs/README.md`, with their date
  and what they are a percentage of.
- `docs/conventions.md` is new: how a screen is written (where it calls its base class, that
  it draws from `loop()`, how button input is dispatched, class layout, names, folders,
  formatting), the words and number formats of the display, and the format of the serial log.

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
- The video mirror's documentation described a passive check of TEST* and a demo pattern
  that do not exist. It now says what the screen does: it takes the bus for one read of
  video RAM when it opens and then at most twice a second, and it never writes.
- Design documents cite code by function name instead of line number, so later edits cannot
  silently break the citations.
