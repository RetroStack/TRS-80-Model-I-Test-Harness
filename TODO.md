# Backlog

Engineering backlog for the firmware in `M1TestHarness/`: what works, what is unfinished, and
what the serial tool this firmware replaced could do that it cannot yet.

- Test *ideas* are in [docs/test-catalog.md](docs/test-catalog.md); designs for the larger
  subsystems are in [docs/architecture/](docs/architecture/).
- What changed and when is in [CHANGELOG.md](CHANGELOG.md).
- `- [x]` is done, `- [ ]` is open.

## Works today

As of 1.8.0. Nothing since 1.1.0 has run on a machine: see "To check on real hardware".

- [x] Bus diagnostic at boot: data, address and control lines, reset button; from a menu,
      RIGHT waits for RESET again where nobody pressed it in time (1.8.0)
- [x] Hardware detection: DRAM size, lower-case modification, the ROM set and character
      mode, the gap `3000-37DF` and its edges, and the quick probes the parts ledger takes;
      which board revisions fit what it saw (Board Rev marks them, 1.8.0); SELECT soaks the
      quick probes, lap after lap until MENU is held (1.8.0)
- [x] DRAM and video RAM test suites (19 passes over 12 algorithms) with failing bit mapped to
      the IC; the DRAM range follows the selected memory size. One algorithm alone (DRAM
      Single, VRAM Single), and SELECT at the start soaks the suite lap after lap (1.6.0)
- [x] ROM checksums and identification, each ROM's range beside its checksum, and on SELECT
      after the result whether the ROM ignores writes - shown, not judged (1.6.0)
- [x] ROM, DRAM, video RAM and EI RAM content viewers; RIGHT sends the range to the serial
      port, and `scripts/dump/dump2bin.py` turns such a block back into bytes and compares a
      ROM dump with a reference (1.8.0)
- [x] Keyboard matrix tester: keys pressed while it is open, keys held, and keys that are
      already closed when it opens (held, or stuck); the keys never pressed go to the serial
      log. Its Done page records each row and column for the parts ledger (1.6.0), only
      where the takeover agrees with the ROM (1.8.0); LEFT watches 60 s, hands off, for keys
      that close by themselves (1.8.0)
- [x] Video: 64x16 mirror of the Model I screen, 32/64 column toggle with read-back,
      character generator select, test screens including the full character set, and your
      answer on them for the parts ledger: Looks right or Looks wrong (two rows since 1.8.0;
      a picture judged wrong names the parts to look at)
- [x] Cassette: motor relay toggle, song player (eight songs); the cassette tests are under
      "Unfinished features"
- [x] Signal generator (drive any bus signal) and oscilloscope (watch them); the
      oscilloscope's Log writes the levels and, since 1.8.0, the pins' directions
- [x] Buttons, status LED and display through the library; no separate LCD code. Shield
      Test shows each button and the LED's colours, and with a joystick tallies its eight
      directions and its button and logs those not seen (1.8.0)
- [x] About and its report: the firmware, the display, the settings and free RAM with the
      least since the start; RIGHT - or `r` typed on the serial port, from a menu (1.8.0) -
      writes the report to the log: every test's last result (`skipped` and `aborted` too,
      1.8.0), the ledger, and what the session found out - held and bridged lines, the ROM
      set, the boards that fit, the answer on Test Screens, the takeovers counted (1.8.0)
- [x] Takeovers checked against the ROM (the canary) by the tests that judge what they read,
      and taken again up to twice where it does not agree (1.8.0); every takeover, refusal
      and retry counted for the report (1.8.0)
- [x] Settings and findings kept across a reset (1.8.0): Board Rev, the DRAM size chosen
      and TESTMod applied at every start; the results, the parts ledger and a swap being
      judged offered back by Diagnosis (`SettingsStore.h`, `StoredResults.h`)
- [x] What is on the cable (Target): a Model I, one with an Expansion Interface, an
      interface alone, nothing - proposed at the start, changed by the operator
- [x] The parts ledger (Diagnosis): every test leaves what it found, and a table computed
      from the board's netlist says which parts that clears and which it suspects. Rev G,
      with an Expansion Interface or without, Rev D and E without one (one table: the same
      board to the model, 1.8.0), and an Expansion Interface alone. Where no
      test tells the suspects apart it offers a swap with a part that is tested good, and
      says after the tests have run again whether the fault went with the chip - and, since
      1.8.0, which suspects that swap has cleared. On the colour panels the board map, each
      part coloured by its state, and its link to RetroStack's site as a QR code (1.6.0).
      Since 1.8.0 it also says the lines Bus Check found following each other (said, not
      judged), the parts to look at for a picture judged wrong, and that memory above 16K
      was judged by a main board's table alone
- [x] Run all (1.8.0): SELECT on Diagnosis, with TESTMod Yes, runs the tests the ledger
      names one after the other until the first FAIL, MENU, a test that needs the operator,
      a held line or a test asked for twice; kept in EEPROM and offered again after a reset
      (`RunAll.h`)
- [x] Expansion Interface: its clock, its interrupt line and its RAM (EI Check, EI RAM,
      EI Single), with no write to `37E0`-`37FF`; the RS-232 card's ports read
      and shown (EI Check, 1.6.0; decoded, and Port Scan, 1.8.0); the write path in both
      orders of `WR*` and `RAS*` (EI Check, 1.8.0)
- [x] EI Writes (1.6.0): once the operator agrees, the floppy controller's registers, the
      drive select and its motor timer, and with a loopback plug the printer latch - only
      what `EiWriteList.h` lists (docs/constraints.md, section 14)
- [x] A simulated bench: the firmware image against models of the boards, with the rules of
      [docs/constraints.md](docs/constraints.md) as assertions
      ([docs/simulated-bench.md](docs/simulated-bench.md)), and a tool that compares its
      bus cycles with a logic analyser's capture of the real harness
- [x] TEST\* release check after the bus check. Once the harness has let go of the
      line it is read 200 times: LOW every time is a FAIL, both levels - a line nothing
      pulls up - INCONCLUSIVE.
- [x] SYS_RES\* and INT_ACK\* idle checks in the control-bus test. INT_ACK\* held LOW
      while the bus is taken is reported, as inconclusive until it has been seen on a real
      fault. SYS_RES\* stuck LOW is the reset-button test's finding, which can tell it from
      a button that is held.
- [x] Help. Main menu > Help: one page, a QR code that opens the user guide on a phone,
      the link written out, and what the LED's colours say (1.6.0).
- [x] Tools on a PC: `scripts/diagnosis/replay.cpp` computes a serial log's ledger again
      with this tree's tables, and since 1.8.0 names the firmware the log came from;
      `scripts/dump/dump2bin.py` (1.8.0), above

## Unfinished features

Started in the code and not complete. These are to be finished, not removed.

- [ ] **Cassette test suite.** Its steps close three loops through the cassette cable - the
      motor relay, the output's three levels, the input flip-flop - and judge what comes
      back (`CassetteChecks.h`); CR2 is never an output. In every build since 1.7.0, and its
      screen says it is experimental; the bench runs it without a cable
      (`cassette-suite-no-cable`) and, since 1.8.0, through a behavioural model of the cable
      that passes (`cassette-suite-cable`) and fails on each loop (`cassette-suite-relay-open`,
      `-ladder-open`, `-input-stuck`). The model's levels are the circuit's, not a machine's.
      Open: run it on a known-good Model I, from the Model I's own socket, and correct the
      limits and the input stimulus if needed.
- [ ] **Crosstalk test** (`Crosstalk.h`, run by the bus check). Rewritten: it pulls one
      line LOW at a time against pull-ups on all the others, never a write strobe, and
      reports the pairs of lines that follow each other. Every bus check runs it since
      1.7.0, and reports what it finds as inconclusive. On the board models it finds nothing
      on a healthy Rev A, D, E or G, with an interface or on one alone, and finds D3-D4 and
      A5-WR* bridged (`test/test_crosstalk`, `bus-check-crosstalk-bridge`). Since 1.8.0 the
      pairs the last bus check found reach Diagnosis, the ledger's log and the report - the
      count and the first two (`BridgedLines.h`, `ledger-crosstalk-bridge`) - said, not
      judged. Open: confirm on a known-good Model I that it finds nothing there, then let a
      pair be a FAIL. A FAIL needs a place in the ledger: no part of the fault model is a
      bridge on the connector, so either the bus check marks its run "failed, no part
      explains it", which the ledger shows as such, or Diagnosis suspects nothing for the
      failures a pair explains. And decide whether a bridge gates the screens that drive its
      lines, as a held line does (`HeldLineGate.h`): today it gates nothing.
- [ ] **The held-line question and screens that draw while they hold the bus.** Since 1.8.0
      every screen that holds the bus for more than about a second asks before it drives a
      line Bus Check found held (`HeldLineGate.h`) - HW Detection's soak too, at SELECT
      (1.8.0). ROM Detection and a viewer's page read
      little, and do not ask, but keep the bus while they draw what they read: on the bench
      about 2 s for ROM Detection and 8 s for a viewer's page on the ST7796, with a line held
      against a short at its short-circuit current all that time. Open: read first and draw
      once the bus is let go, or have them ask as well.
- [ ] **Board revision.** The revision is selected by hand. The RAM suites use it: a Japanese
      board (TEC) gets its own IC names and has all eight bits of video RAM tested. HW
      Detection says which revisions fit what it sees - pin 39, what the board holds under
      `TEST*`, bit 6 of video RAM - and warns when the setting is not among them; the Board
      Rev menu marks the rows that fit (`fits`, 1.8.0); it sets nothing. A stock Rev G and a Rev A are singled out; Rev D and E look the same from the
      connector. Open: a parts table for the boards other than Rev G, D and E (Diagnosis
      names parts on those only, 1.8.0) - Rev A's waits for the next regeneration of the
      fault tables (a 'reva' machine in `gen_dictionary.py`, with the three lines a healthy
      Rev A holds - `RAS*`, `CAS*`, `MUX` - as its baseline); the Japanese boards' too: the
      board model has the TEC 20 since 1.8.0 (`test_boardsim_japanese`, the bench's
      `boot-jap20`), without a table. A Rev D or E with an Expansion Interface has no table
      either (a 'revde+ei' machine would be one), nor a board map.
- [ ] **Target and an interface's outward connector with the Model I off.** Target tells the
      outward connector (`J3`) only while the Model I behind it runs: `RD*` moves and `RAS*`
      does not (`Target.h`). With that Model I off it hears nothing, asks, and the bus check
      drives against the interface's buffers (user guide, Target). Open: a sign that needs
      no takeover - waits for the measurement under "To check on real hardware".
- [ ] **Joystick input.** Found at power-on since 1.7.0: with the pull-ups of its two axes on,
      an empty pin reads full scale and a stick holds one near the middle
      (`JoystickPresence.h`); the bench models both (`joystick-found`). A screen that steps
      on a direction steps once per 250 ms while the stick is held; a run, a second press
      and a swap take a button (1.3.0). Shield Test tallies its eight directions and its
      button and logs what it did not see (`Shield: joystick seen=`, 1.8.0). Open: try the
      detection and the stick on a shield with the module and on one without - the line
      Shield Test writes is the record of that trial.
- [x] **Room in RAM for the OLED images.** Screen Mirror is where the heap and the stack hold
      the most (3,240 B in 1.4.0, 3,500 B in 1.3.0). `scripts/size_check.sh` budgets static
      RAM by its `HEAP_STACK_MOST`, 3,272 B, and the OLED images by that and their 1 KB
      frame buffer, 4,298 B. Since 1.8.0 both OLED images run on the bench - the SH1106's
      panel answers on the bench's I2C bus. They held 4,278 B (SSD1306) and 4,281 B (SH1106)
      there at first (4,261 B on the SSD1306 in 1.4.0, 4,525 B in 1.3.0), and the firmware's
      own low-water mark, `minFree`, was 152 B and 94 B, below the 400 B
      `ram-mirror-report.scn` asks. On a 128x64 panel the mirror now keeps what it has drawn
      only for the cells its view can draw, 138 B where it kept 1 KB, and the judged ledger,
      some 400 B, is no longer on the stack where there is no table of parts to judge by,
      nor its map line while a page is drawn; the scenario is in the bench's OLED set (`sh
      sim/run.sh oled`). What each image holds, its `minFree` and the static RAM it has to
      spare in 1.8.0 are in [docs/README.md](docs/README.md#build-footprint) (133 B and 8 B
      of static RAM to spare in 1.4.0, 325 B and 200 B in 1.7.0). A new screen class costs
      about 62 B of static RAM (its table of virtual functions; 54 B with library 1.4.0).
- [x] **The memory viewers lose the first press after a page.** Found on the bench (1.3.0,
      library 1.4.0): in the ROM, VRAM, DRAM and EI viewers the first button after a page
      did nothing, put down to a page one line too long for the console. Not seen with
      library 2.2.1, whose console waits only once a character needs room on a full page
      (1.8.0): each viewer logs the page it shows at the debug level (`ROM: viewer page
      01D0`), and one press of DOWN turns a page and is seen to, with no press added:
      `memory-viewers.scn` on the ST7796, SSD1306 and SH1106 images, `long/ei-single-viewer`
      on the ST7796. `test_memory_viewer` holds the page to the console's on every panel.
- [x] **A start without a reset is survived while the serial port sends.** Found on the bench
      (1.4.0), with library 1.4.0 already: a jump to address 0 while the serial port was
      sending, and the firmware was not heard again. The cause, read from the Arduino core's
      `HardwareSerial`: the transmit interrupt stays on across the jump while `Serial`'s
      constructor sets both ends of its buffer to 0; after `init()`'s `sei()` one interrupt
      sends a byte and moves the buffer's tail, `init()` switches the port off, and the first
      write finds the buffer full and waits for an interrupt that does not come. Since 1.8.0
      `releaseBusAtStart()` switches the port off as a reset does (`UCSR0B = 0`), and the
      I2C port too (`TWCR = 0`). `restart-while-sending.scn` jumps in the middle of a line,
      just after a line's text and inside ROM Dump's stream - each hung before - and
      `restart-without-reset.scn` where nothing is sent. The bench's serial port is simavr's;
      a real Mega has not been tried. Since 1.8.0 such a start says so - `Boot: started
      without a reset`, and `startedWithoutReset=Yes` in the report - from Timer 0 running
      (`init()` starts it; a reset stops it, and the stk500v2 bootloader of AVR core 1.8.8
      writes none of its registers), noted in GPIOR0 before the bus is let go. Not tried: a
      bootloader that starts Timer 0 would make every start read so.

## Not ported from the serial tool

The serial-driven tool this firmware replaced lived in `include/` and was removed in 1.1.0
(last present at commit `6fbd97b`; read it with `git show 6fbd97b:include/<file>`). It could
do the following, and the screen-based application cannot yet. Each line names the library
API a port would build on. Building any of them is a separate decision.

- [x] **Stuck-key watch** - a timed, hands-off scan that reports keys which close by
      themselves (`keyboard_th.cpp` `stuckKeyTest`): LEFT in the keyboard tester watches for
      60 s, logs each key that goes down (`Keyboard: WATCH`) and lists them at the end; they
      are not counted as pressed (1.8.0).
- [ ] **Memory tools** - read and write single bytes, fill a range, copy a range, dump a range
      to serial, run one test algorithm on an arbitrary range (`ram_th.cpp`;
      `Model1::readMemory`, `writeMemory`, `fillMemory`, `copyMemory`, `printMemoryContents`).
      All of them need a way to enter an address, which the application does not have. Two
      are there for the ranges the application knows: one algorithm on the configured range
      (DRAM > DRAM Single, Video > VRAM Single, Exp Interface > EI Single), and RIGHT in a
      viewer sends its region to the serial port.
- [ ] **Port tools** - read a port and write a port (`ports_th.cpp`; `Model1::readIO`,
      `writeIO`), which need a way to enter a port number. Built, reads only: EI Check reads
      the RS-232 card's ports `E8-EF` (1.6.0) and decodes its `E8` and `EA` (1.8.0), and Exp
      Interface > Port Scan reads every port and lists those where a line is driven (1.8.0);
      neither writes a port. The RS-232 register tables are preserved in
      [docs/reference/expansion-interface.md](docs/reference/expansion-interface.md#rs-232-registers).
      Those reads wait 1.75 us before they sample, `readIO` 1.25 us (docs/constraints.md,
      section 16), times no board has confirmed; verify them first.
- [x] **ROM tools** - each ROM's range beside its checksum in ROM Detection, and ROM > ROM
      Dump, which sends the four ROM areas to the serial port as text. Still open: a dump
      to SD (`ROM::dumpROMToSD`), which waits for SD card support.
- [x] **System summary** - the bus pin directions (`model1_th.cpp`): the oscilloscope's Log
      writes them as a second line, `Scope: snapshot out` (1.8.0). The other half, ROM
      identity and video mode in the detection summary, is in HW Detection.
- [x] **Serial console** - commands typed over the serial port (`menu_th.cpp`,
      `utils_th.cpp`), read-only since 1.8.0 (`SerialCommands.h`): `r` writes the system
      report - from a menu, with no bus held, else one line says it is busy - and `?` lists
      the commands; every other byte is passed over. No command takes the bus, drives a pin
      or changes a setting (docs/constraints.md, section 6). Nothing more is planned for it;
      what writes memory is the entry below.
- [ ] **Upload data from the serial port** into the Model I's memory. It writes memory and
      holds the bus for as long as the data takes, which the serial commands may not do: a
      design of its own, with the same need as the memory tools above for an address.

Not to be ported: the embedded game image (`ram_th.h`, about 9.5 KB, no recorded licence) and
its upload routine, which never worked.

## Larger designs

Designed in `docs/`, with little or no code yet.

- [ ] Test framework: a registry of tests, one result type, single-test and run-all
      ([docs/architecture/test-framework.md](docs/architecture/test-framework.md)). Built
      (1.8.0): run-all in its smallest form, a mode of Diagnosis (`RunAll.h`) - SELECT runs
      the tests in the ledger's order with TESTMod Yes, stops at the first FAIL, MENU, a test
      that needs the operator, a held line and a test asked for twice, and is kept in EEPROM
      and offered again after a reset. Open: the registry, test bodies apart from their
      screens, a run of a chosen set or of tests the ledger does not ask for, "test N of M"
      and a time estimate, a report of the run apart from the log
- [ ] Bus ownership as a scoped, verified, counted resource
      ([docs/architecture/bus-acquisition.md](docs/architecture/bus-acquisition.md)). Built:
      one guard for every takeover (`BusScope`), a first slice of the takeover check
      (`BusCanary.h`) and the session's takeovers counted in the report (`Report:
      takeovers=`), with up to two retries before a test writes. Open: nesting, a liveness
      check - the ROM's keyboard scan heard after the bus is given back, since `SYS_RES*`
      cannot show a crash (docs/constraints.md, section 25) - counting by run
- [ ] Harness roles, settings kept in EEPROM, multi-unit coordination
      ([docs/architecture/roles-and-modes.md](docs/architecture/roles-and-modes.md)). Built:
      the Model I and the Expansion Interface alone as targets, and the outward connector,
      where nothing takes the bus (`busMustNotBeTaken()`); since 1.8.0 the TESTMod flag (the
      main menu's TESTMod row, operator-declared; with Yes a takeover is refused while `WAIT*`
      reads LOW) and the EEPROM's settings block (`SettingsStore.h`: Board Rev, the DRAM size
      chosen, TESTMod, applied at every start and shown on the Welcome page, an invalid
      block stopping its countdown), the tests' findings beside it (`StoredResults.h`),
      offered on Diagnosis after a reset, and a run of all tests at `0040` (`RunAll.h`),
      offered there to continue. Open: a role, the EI revision and the lower-case
      flag in EEPROM, which need fields of the design; Bus Check and Signal Gen
      asking about `WAIT*` with TESTMod Yes as `BusScope` does; several units
- [ ] Expansion Interface tests
      ([docs/architecture/ei-test-design.md](docs/architecture/ei-test-design.md)). Built
      (Exp Interface in the main menu): the clock and the RAM banks; since 1.6.0 EI Writes -
      the floppy controller's registers, the drive select and its motor timer, the printer
      latch with a loopback plug - and the RS-232 card's ports read; since 1.8.0 the
      design's step 5 in EI Check: one cell of each bank written in both orders of `WR*` and
      `RAS*`, shown and not judged, with "Reads answer, writes do not." where a write path
      that does not reach the chips reads "nothing answers"; and the overlap marker at
      `4000`/`8000` and `37E8` read a hundred times. Open: making step 5 a probe of the
      ledger (a regeneration of the tables), the bank-independence step, the printer
      strobe's timing, the floppy controller's interrupt path (Force Interrupt `0xD8`, which
      docs/constraints.md section 14 does not allow yet), the RS-232 registers judged and
      the loopback, and floppy work that needs a disk. The RTC fallback is not needed:
      since library 2.2.0 nothing drives `INT*` HIGH
- [ ] SD card: dumps, result files, logging without a PC
- [ ] Program injection from SD ([docs/spikes/program-injection.md](docs/spikes/program-injection.md))
- [ ] Whether the TEST\* takeover flaw can be worked around in software
      ([docs/spikes/reliable-bus-takeover.md](docs/spikes/reliable-bus-takeover.md))

## To check on real hardware

Everything since 1.1.0, to 1.8.0, has run against models of the boards only, not on a
machine (README, its status). A run on a machine comes in through the
[field-run form](https://github.com/RetroStack/TRS-80-Model-I-Test-Harness/issues/new?template=field_run.yml),
which also asks what anyone with a machine can answer: whether opening the serial port
restarts the Mega, Char Mode's read-back, Target on the bare cable, and the joystick (under
"Unfinished features"). Before any of it is relied on:

- [ ] Whether opening the serial port resets the Mega (DTR, the board's design), on the
      owner's Mega and on a clone with a CH340: the documents and the bug form say it
      "normally" does (1.3.0).
- [ ] Pin 39 on an Expansion Interface's outward connector (`J3`): +5 V by the netlist. Once
      measured, `RD*` moving without `RAS*` while pin 39 is at ground is a Model I whose
      `RAS*` contact is open, not the outward connector (Target::isPassThrough, a hashed
      source: with a regeneration).
- [ ] Port `0xFF` read with the two settle times (constraints section 16): the quick probe
      waits 1.75 us before it samples, the `Cassette` class 1.25 us. Both on a healthy board,
      at 32 and 64 characters.
- [ ] On a Japanese board, healthy and dead: what the bus check and the quick probes read
      (constraints section 20). From the netlists its 4.7k data pull-up pack holds D0-D7 high
      and makes every line read as driven; since 1.8.0 the bus check drives each line held
      high LOW for a moment and, with Board Rev set to TEC, does not count the lines that
      give way, and the ledger keeps neither `DATA_NOT_HIGH` nor the ROM's place nor the gap
      at `3400` there. Whether the lines give way on a machine, what a dead TEC board reads,
      and whether "driven" can be told from a line the pack holds at all - so that the gap
      at `3400` could be asked - wait for one.
- [ ] A logic analyser on the harness with nothing on the cable, compared with the bench's
      trace: [docs/simulated-bench.md](docs/simulated-bench.md#the-bench-against-a-logic-analyser).
      It needs no Model I and risks none, and it is the first measurement of anything here -
      of the DRAM refresh margin above all.
- [ ] Before the cable goes onto an Expansion Interface for the first time: with a meter,
      that each signal arrives at the pin the netlist gives (1 `RAS*`, 23 `TEST*`, ground
      on 8, 29 and 37, nothing on 39), and that the interface has its own power. Never its
      outward connector.
- [ ] Target on the four things it can find: a Model I, one with an interface, an interface
      alone, the bare cable - and what an open wire reads on the harness, which decides
      whether the bare cable is called "nothing" or a Model I.
- [ ] Target on an Expansion Interface that is switched on with a chip of its clock pulled
      (`Z24`): "EI alone?", from its memory. And on the bare cable, where the same question
      is asked: that two cells written into nothing do not read back as memory there.
- [ ] A swap through Diagnosis on a real fault: two DRAMs in sockets, one known bad - "it
      went with the chip" - and with a contact that is bad, not a chip: "still at".
- [ ] Pin 39 (Mega pin 17) on a Rev G and on an older board, powered and off; and on a Rev A,
      D or E that is on with the harness unpowered: the current through pin 17's clamp
      diode, which the power order in README avoids.
- [ ] A powered harness on a Model I that is off, as during a swap: what flows from `TEST*`,
      driven HIGH, into the board's unpowered rail.
- [ ] Where the bus connector (`J2`) and the outward connector (`J3`) sit on an Expansion
      Interface's case, so that the guide can say how to tell them apart.
- [ ] Whether the Mega samples a Z80 read cycle fast enough to hear the ROM's keyboard scan
      (Bus Check), and whether the ROM's prompt is still in video RAM when HW Detection
      looks for it, after the bus check has driven every line. On the bench, whose Z80 holds
      `RD*` low for the data sheet's two T-states (18 cycles of the Mega), the inline reads of
      1.3.0 (`BusListener.h`) hear some 540 of 20000 samples and none elsewhere; the library's
      out-of-line reads before them heard none.
- [ ] EI Check on a powered interface: the count of 40, `INT*` with the Mega's pull-up, and
      the two banks of RAM.
- [ ] An interface known to have 32K: that EI Check shows 8000 and C000 answering. "Nothing
      answers" there would be the write path of the design's step 5, not missing memory:
      since 1.8.0 the line under each bank says which order of `WR*` and `RAS*` the chips
      keep - "Writes kept: WR* first only" is the Rev D risk the design flags (the
      library's own writes lost), "Reads answer, writes do not." neither - and the log's
      `EI: write path` lines say it for both banks. A real Rev D's answer, and whether the
      bench's "both orders" holds on a board with its delay line
- [ ] On an interface's outward connector (`J3`), the interface on and the Model I behind it
      off: what the address lines and `RD*` read, against a Model I that is switched off.
      If they differ, Target can ask instead of taking the bus (the item under "Unfinished").
- [ ] A Rev A board: that it holds `RAS*` and `CAS*` high and `MUX` low under `TEST*`, as
      its netlist says, and what its memory does while the harness drives against that.
- [ ] One part with a known fault, to see the ledger name it.

- [ ] The earlier tool showed the bottom of the first column blank after going from the main
      menu to the ROM menu. Not seen since the move to the library's menu screens; re-test
      on the current firmware before closing.
- [ ] BUSAK\* is not wired to the shield (docs/constraints.md, section 8). Observing it needs
      a clip lead; see the bus-takeover spike.

## Repository set-up

What only the owner can do, outside this repository. Each one blocks something here.

- [x] Push library commit `7551221` (2.2.1) to RetroStack/TRS-80-Model-I-Arduino-Library and
      tag it `2.2.1`: CI's set-up, README's install steps and `pio run -e mega2560_ci` take
      it from there (1.7.0). Done; the tag since 19 December 2026.
- [x] Enable private vulnerability reporting (repository Settings > Code security): SECURITY.md
      and the issue form's contact link send damage reports there. Done 19 December 2026.
- [x] Create the labels `hardware`, `rom` and `field-run` (Issues > Labels): the forms for a
      board variant, an unknown ROM set and a run on a machine set them, and a form does not
      create a label that is missing. Done 19 December 2026.
- [x] Before the first tag, set what protects a release (CONTRIBUTING.md, "Releases", with
      the commands that show it): the environment `release` with a required reviewer and
      the tags `v*.*.*` only; a ruleset on `refs/tags/v*` that restricts creations to the
      maintainer and admin roles, and a second that restricts updates and deletions with no
      bypass; immutable releases. Done 19 December 2026.
- [ ] Before the first tag, run the release workflow by hand once (Actions > Release > Run
      workflow): a dry run, whose artefact `release-files` holds what a release would
      publish.
- [ ] Write and deploy the `/h` and `/h/?v=1` pages of RetroStack's site: `/h/` leads to the
      user guide (Help's QR code, `QrPicture.h`), `/h/?v=1&b=<board>&p=<parts>&s=<states>`
      opens the board with its parts coloured (the board map's links, `MapLink.h`). The
      links in `test/test_qr_code` and `test/test_map_link` are what they have to answer.
      Written: the site's `main` has them since 19 December 2026, and its tests open both
      links. Not deployed: that first deploy stopped at its set-up, where `ubuntu-latest`
      is now Ubuntu 26.04 and Playwright 1.57 installs no Chromium on it. The site's
      workflows need `ubuntu-24.04` (or a newer Playwright), then a deploy.
      Until then both lead to a page that does not exist. Once they answer, set the
      repository variable `SITE_HELP_PAGES` to `live` (Settings > Secrets and variables >
      Actions > Variables): the weekly workflow's step that checks Help's link and a map
      link runs from then on; it is skipped until then.

## For the library

These belong to the TRS-80 Model I Arduino library, not to this repository. Listed so they
are not lost.

- [ ] `Model1.activateWaitSignal()` and `Model1.activateInterruptRequestSignal()` were noted
      as not working. No symptom was recorded: reproduce first.
- [ ] `Model1.activateTestSignal()` refuses while this board holds `WAIT*` (2.2.0): right
      for a board with the TESTMod fix, and in the way of rung 5 of the bus-takeover spike,
      which stalls the Z80 with `WAIT*` and takes the bus before letting go of it
      ([docs/spikes/reliable-bus-takeover.md](docs/spikes/reliable-bus-takeover.md#rung-5-wait-stall-then-take)).
      An explicit opt-in would serve it; without one, rung 5 needs a raw hold of `TEST*`.
- [ ] `Model1.getState()` returns a `malloc`ed string the caller must `free()`; easy to leak.
- [ ] `Model1.cpp` and `Video.cpp` include `SD.h` for `dumpMemoryToSD()` and `captureToSD()`.
      That links the SD library's global object into every sketch, and its constructor keeps
      the library's write path with a 512 B block cache: some 600 B of static RAM and 4 KB of
      flash in a sketch that has no SD card. The OLED images do not have that RAM to spare.
- [ ] `fillMemory` with a pattern was noted as buggy. No symptom was recorded: reproduce first.
- [x] `ILogger`'s `String` overloads - `info(const String& fmt, ...)` and the others - pass a
      reference parameter to `va_start`, which is undefined behaviour in C++ (cppcheck,
      `va_start_referencePassed`). The sketch calls only the `F()` overloads. In 2.2.1 they
      take one `String` and no arguments.
- [ ] `video.print()` / `println()` in 32-column mode.
- [x] `readIO()` has no settle delay. Since 2.2.0 it waits 1.25 us (docs/constraints.md,
      section 16); whether that is enough is to be checked on hardware (above).
- [x] `ROM::identifyROM()` requires area B to sum to `romB`, which is 0000 for a 4K set. On a
      4K machine area B sums to what an empty area reads (F000 on the bench), so Level I 1.0
      and the diagnostic ROM are not recognised. 0000 could mean "do not care", as it does
      for C and D. Since 2.2.0 a 0 for ROM B stands for any checksum.
- [x] `ConsoleScreen` on a panel 128 pixels high or lower: the footer is 0 pixels high, so
      the paging prompt's `top + (height - textHeight) / 2` wraps in 16 bits and lands off the
      screen. A full page waits with nothing said. The sketch drew three dots in the rows
      under the last line (PageWaitCue.h, 1.3.0). Since 2.1.0 the library draws the prompt
      in a band at the bottom of the content area, and in 2.2.1 a page that can wait ends
      above it: five lines on a 128x64 panel. The dots never drew there; gone in 1.8.0.
- [x] `ConsoleScreen`: the newline that fills a page notes the wait, and the next character
      waits. In `PAGING_AUTO_CLEAR` that wait has no way out, so a page filled exactly and
      then auto-clear hangs the screen; `cls()` leaves the note set, so a new page waits for
      a button first. The sketch went through `continuePaging()` (Paging.h, 1.3.0). Since
      2.1.0 a full page waits once a character needs room, inside that print, and `cls()`
      and auto-clear end the wait; `Paging.h` stays the one spelling (1.8.0).
- [ ] The buttons' `wasXPressed()` reports every sample that goes from released to pressed,
      also one a screen sees before it has drawn anything: the sketch's screens now ignore
      buttons until they have spoken (1.3.0). A press could instead belong to the screen it
      was made on.
- [x] `Display_ST7735` turns the panel to landscape (`setRotation(3)`) and reports 128 x 160:
      every layout then runs below its last row. The sketch reported 160 x 128 (1.3.0); in
      2.2.1 the library does, and the sketch uses it as it is (1.4.0).
- [ ] A direction that is held - LEFT, RIGHT, UP, DOWN, or the stick - is sent again in 2.2.1
      after 400 ms, then every 120 ms (`InputKernel.cpp`), as a new press, and `MenuScreen`
      selects the marked row again on each LEFT or RIGHT: one long press answers its own
      "again?", toggles a setting row and repeats a write. The sketch drops the held press
      after every such action and question (`oneActionPerPress()`, `dropHeldInput()` of
      2.2.0; 1.8.0), and runs and second presses take a button (`pressIsDeliberate()`,
      1.3.0). Repeating only what steps - UP and DOWN in a list - would make the calls
      unnecessary.
- [x] `Model1::begin()` drives `INT*`, `WAIT*` and `TEST*` push-pull HIGH when idle; they are
      open-drain lines with pull-ups (docs/constraints.md, section 22). On `INT*` that fights
      an Expansion Interface that asks. The sketch lets them go after `begin()`. A `TEST*`
      held LOW after the bus check is fought until a reset. Since 2.2.0 none of the three is
      driven HIGH.
- [x] `Model1::deactivateTestSignal()` returns without letting go when `TEST*` reads HIGH.
      Since 2.2.0 it releases the bus pins on every call.
- [x] `ConsoleScreen::setAutoForward()` forwarded from a screen that `M1Shield.setScreen()`
      had already deleted. Since 2.1.0 a switch asked for from inside a screen is made once
      M1Shield's call into it has returned. The sketch keeps its own timer all the same
      (`AutoForward.h`): the library's always goes where MENU goes.
- [ ] `library.properties`' `depends=` names the drivers of every display the library
      supports (HX8357, ILI9341, SSD1306, SH110X, each `>=` a version). PlatformIO installs
      them and what they name in turn - fifteen libraries at the registry's newest, for a
      sketch that compiles none of them (platformio.ini, 1.8.0). A lighter `depends=` - GFX,
      the ST7735 and ST7789 library and SD - would leave a display's driver to the sketch
      that uses it.
- [ ] `DisplayProviderBase.h` deletes an `Adafruit_ST7796S` through a pointer to a class without
      a virtual destructor (a warning in every build; `Display_ST7796.h` until 1.4.0).
- [x] `asmWait()` loads its argument into an 8-bit register: above 255 it waits `wait & 0xFF`
      (docs/constraints.md, section 17). Since 2.1.0 it counts 16 bits.
- [x] `docs/PinMapping.md` describes a Z80 mapping the code does not have
      (docs/constraints.md, section 8). Since 2.1.0 it describes the edge connector.
