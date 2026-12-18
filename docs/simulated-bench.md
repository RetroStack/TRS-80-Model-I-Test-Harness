# The simulated bench

The firmware image, exactly as it is flashed, running in an AVR simulator with its pins on
models of the Model I's boards. It answers a question nothing else here can: **what does this
firmware do, from power-on, when that part of the machine is broken?**

It is not a Model I. What it can and cannot show is at the end of this page, and that part
matters as much as the rest.

## What runs

| | |
| --- | --- |
| The firmware | the image `FIRMWARE_HEX` names, or PlatformIO's (`.pio/build/mega2560_ci/firmware.hex`, or `mega2560`'s where that is newer): every instruction of it and of the library it is built with |
| The Mega | [simavr](https://github.com/buserror/simavr) 1.8: ports, timers, UART, SPI, I2C, interrupts |
| The display | nowhere: what the firmware draws is not kept, only that it is sending, so that a press waits for the screen to be drawn. A panel on I2C, the SH1106's, acknowledges its address `0x3C` and every byte written to it (`sim/Bench.h`) |
| The boards | `test/support/boardsim`: Rev A, D, E and G main boards, the keyboard and the Expansion Interface, each generated from its KiCad netlist (see `test/README.md`) |
| The operator | a scenario: buttons of the shield, the Model I's RESET and keys, pressed for a time |
| The bench's eyes | the serial log, and the pins themselves |

simavr is fetched at a pinned commit into `sim/build/`, which git ignores, and built with the
host's compiler by `sim/build_simavr.sh`. It is GPL v3; nothing of it is copied into this
repository or linked into the firmware. A built bench links it, so the bench binary is GPL v3
too and must not be published under this repository's MIT License
([THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md)).

## Running it

```sh
pio run -e mega2560_ci       # the image, the library at its pinned commit
export FIRMWARE_HEX=.pio/build/mega2560_ci/firmware.hex   # the image the bench runs
sh sim/run.sh short          # the short set, 116 scenarios
sh sim/run.sh long           # the long set, 35 scenarios
sh sim/run.sh                # both
sh sim/run.sh -v -l sim/scenarios/short/keyboard.scn
sh sim/selftest.sh           # the bench's own test
```

The scenarios run one after the other, and a set takes hours, not minutes. In 1.8.0 the
short set is 2 h 6 min of the Mega's time and the long set 49 min. On the development
computer (16 threads), with other work running beside it, the short set took 1 h 42 min to
4 h and the long set 2 h 47 min to 7 h; one scenario takes from 3 s to 6 min in the short
set and up to 35 min in the long one. `-v` prints each scenario's time and its simulated
time. Run the scenarios a change touches while you work,
and a set in the background.

`FIRMWARE_HEX=<image> sh sim/run.sh short` benches another image, such as the Arduino IDE's;
measure the RAM rules on both images (CONTRIBUTING, "What CI runs"). Without `FIRMWARE_HEX`
the bench takes PlatformIO's image: `mega2560_ci`'s when it is the only one or the newer, else
`mega2560`'s, which is built against your library checkout, not the pinned commit.
`sh sim/run.sh --hex` only says which, and prints its path.

The two OLED images, SSD1306 and SH1106, run the scenarios written for both kinds of panel,
the oled set, with `HARNESS_DISPLAY` naming the image's display as `config.h` names it:

```sh
HARNESS_DISPLAY=SH1106 FIRMWARE_HEX=build/arduino/M1TestHarness.ino.hex sh sim/run.sh oled
```

A 128x64 page holds five lines and then waits to be turned, by a button or after its time:
the steps such a page needs are marked `oled` and taken on those images only, and `ram used
below` judges them by its oled figure, which counts the 1 KB frame buffer they keep on the
heap. The bench holds `HARNESS_DISPLAY` to the panel the firmware's `Boot: display` line
names, and `run.sh` to a display `config.h` has. Without it an image is taken for a colour
panel's. The ELF goes beside the image under the same name (`M1TestHarness.ino.elf`). The set
is `ram-mirror-report`, `ram-ledger-report`, `ledger-revd-report`, `stored-results-kept`,
`memory-viewers`, `welcome-menu-small`, `shield-test-small`, `keyboard`,
`verdicts-before-pages` and `menu-notices`. Two of them, `welcome-menu-small` and
`menu-notices`, have no step marked `oled`: they hold a 128x64 panel's own form - the first
page's, the notification band over a menu's last row - to what every panel does, with the
same steps.

`-v` prints what the monitors saw, and at the end what the run judged and the worst it saw: the
image, its `Boot:` lines, the longest refresh gap and the fights over all scenarios. `-l` prints
the whole serial log, `-L` writes each scenario's to `sim/build/logs/<scenario>.log`, `-T
<folder>` each scenario's trace of every line of the cable and its log to the folder
([two images compared](#two-images-compared)). They may stand anywhere on the line. `run.sh` says which image it runs, the PlatformIO environment that
built it and when, and warns when a source under `M1TestHarness/` or `src/` is newer. The bench
reads the image itself and refuses one it cannot read in full: a bad line, a gap, no
end-of-file record (`sim/IntelHex.h`, which `test/test_sim_rig` holds to each refusal). Its
exit status is 0 when every scenario passed or was skipped, 1 when one failed and 2 when it
could not start. CI runs the short set and the self-test on the image
PlatformIO has just built, and the short set again on the ST7796 image of the Arduino path,
which is the one a release publishes, and the oled set on its SSD1306 and SH1106 images; the
release workflow runs the short set on the very ST7796 image it publishes. The long set runs weekly and on demand (`.github/workflows/weekly.yml`), on the
`mega2560_ci` image. CI runs the bench with `-v -L`: the summary goes to the job's page, and
the images, their ELFs, their sizes and the scenarios' logs are kept as artefacts of the run -
the logs also when it failed. They are the nearest there is to a reference log of a healthy
machine.

A failure is the verdict line first, with the file and line of the step that failed, then the
step, why, and the log since the last match - its last 12 lines, 400 with `-v`:

```
FAIL  sim/scenarios/short/boot-revg.scn:43  A healthy Rev G: boot, bus check, hardware detection  (40.9 s)
    at: expect  "Boot: TRS-80 Model I Test Harness" 5000
    "Boot: TRS-80 Model I Test Harness" was logged earlier, before the last match
    the log since the last match:
      [INFO] M1Shield: loop(): opening screen 'Test Harness'
```

A text that never came says so with its time; one that came before the last match says that; a
Mega that crashed or stopped is "the simulated Mega stopped after <ms> ms". A broken rule names
its section and the last log line before it broke - a few milliseconds behind the firmware,
whose serial line is buffered.

`sim/selftest.sh` runs the scenarios in `sim/selftest/`, each malformed on purpose and each
naming on a line `# must fail: <text>` what the bench has to say about it, and then an image
cut short. A new check of a step's words gets a scenario there.

Two scenarios need a Level II ROM image, which is not in this repository; they are skipped unless
`TRS80_M1_ROM` names one (12K, the three 4K parts in order). Their twins, which CI runs, set the
sums of Level II 1.3 instead (`rom sums`): what ROM Detection reads of a set is its sums.

## A scenario

A text file, one step a line - `short/dram-z19-output-stuck`, shortened where it says `...`:

```
name    Rev G, the output of one DRAM stuck low: the firmware names the chip
target  model-i revg
fault   pin Z19 14 low

expect  "Detect: DRAM scan ended at 4000 (wrote A0/5F, read A0/57)" 60000
...
wait    "opening screen 'Main Menu'" 60000
select  "DRAM"
wait    "opening screen 'DRAM'" 5000
select  "DRAM Single"
wait    "opening screen 'DRAM Single'" 5000
select  "Checkerboard"
press   RIGHT
...
expect  "DRAM: Main board bit 3 (Z19) errors=16384" 10000
expect  "[ERR ] DRAM: RESULT FAIL errors=16384" 10000

rules   clean
fights  none
refresh below 1750
```

| Step | Meaning |
| --- | --- |
| `name <text>` | what the scenario shows, as its verdict line names it; not a step, it may stand anywhere |
| `target` | `nothing`, `model-i <rev>`, `model-i+ei <rev>`, `ei`, `ei-outward`; `<rev>` is `reva`, `revd`, `reve`, `revg`, or `jap20`, the Japanese board (TEC 20 and 50), whose keyboard is the ALPS keyboard on the Tandy-to-TEC adapter. `ei-outward` puts the cable on the outward connector of an Expansion Interface |
| `crystal <Hz>` | the crystal fitted in the Expansion Interface, 4000000 unless said: for a clock at the wrong rate |
| `z80 running` | with `ei` or `ei-outward`: a Model I runs behind the interface. `RAS*` and `RD*` move on its bus connector, which is all of a Z80 that the harness listens for. With `model-i` or `model-i+ei`: the Model I's Z80 waits at the ROM's prompt and scans the keyboard, one row after the other, driving its own side of the board's buffers - the address lines, `MREQ*` and `RD*` (`sim/Rig.h`; `test/test_sim_rig` holds it to a read of a row every 55 T-states). Both let go while `TEST*` is held, as the Model I's buffers do; a Rev A's `RAS*` goes on (`docs/constraints.md`, section 19) |
| `rom level2` | the image named by `TRS80_M1_ROM` in the ROM sockets (Rev G, `jap20`) |
| `rom sums <A> <B> <C>` | the made-up contents changed in a few bytes at the end of each 4K, so that the three areas sum to these: `rom sums B078 DA45 4006` is Level II 1.3 (Rev G, `jap20`) |
| `screen <line> "<text>"` | a line of the Model I's screen, 0 to 15, as its ROM left it: the models have no Z80 to print one. Before the firmware runs |
| `float high` / `low` | what the Mega reads on a line that nothing drives; `low` unless said |
| `pull-up data` | a 4.7k resistor from each of `D0`-`D7` to +5 V on the board the cable is on: the pack a Japanese (TEC) main board has there (`RP1`), without the rest of that board. A weak pull: whatever drives a line wins over it, the Mega's pin included, and it fights nothing. With Board Rev set to a TEC board in the scenario, a Rev G stands in for the part of such a board that the bus check and the quick probes meet (`bus-check-tec-pull-ups`): the cross-check of the model's own pack (`target model-i jap20`, `boot-jap20`), which the bus check reads the same. Refused on a target without a Model I |
| `fault remove <part>` | a part out of its socket |
| `fault pin <part> <pin> low` / `high` / `open` / `none` | one pin of a part; `none` takes the fault back, for a chip that has been pulled or swapped |
| `fault net <name> low` / `high` / `none` | a line shorted to a rail; `none` takes the short away again, as a line held from outside that lets go |
| `fault bridge <name> <name>` | two lines shorted to each other |
| `fault link <part> <pair> open` / `closed` | a pair of a strapping block, named by its lower pin, or a switch (pair 0): `fault link Z3 5 open` |
| `allow ei-writes [but <address>...]` | from here on `latch-write` keeps the writes of EI Writes, exactly those `M1TestHarness/EiWriteList.h` lists, with the data driven and each over within 20 us, and with what keeps each harmless: `37E8` only in a run that the firmware started with the plug said fitted (`EI Writes: START plug=1`), `37ED-37EF` only while the last write to `37E0` left no drive selected. Any other write at `37E0-37FF` still breaks it, and so does one at an address after `but`, four hex digits from `37E0` to `37FF`: `allow ei-writes but 37ED 37EE 37EF` where the registers have to be left alone. For the EI Writes scenarios only |
| `plug printer` | the loopback plug on the Expansion Interface's printer port, as EI Writes asks for it: `J4` 3-21, 5-23, 7-25 and 9-28, each data line to a status line. It stays through `fault ... none` |
| `plug rs232` | an RS-232 card in the Expansion Interface's `J10` (`sim/Rs232Card.h`), which the board models do not have: on an IN cycle where the interface's `~{E8}` select, `A2` and `IN*` are low, `E8` drives `D7-D4` and `D0` (`A1`: CTS and CD on, DSR and RI off, RXD at mark), `EA` drives `D7-D3` (`40`: the transmitter empty, nothing received, no error, by the published programming model), `EB` all eight (`55`); `E9` and `EC-EF` nothing. Behavioural: an IN cycle's data, told after each pin the Mega sets, no timing, no OUT side, and a read of `EB` takes nothing |
| `cassette cable` | the cassette cable from the Model I's own socket to the shield, with what the board models leave out of the cassette circuit (`sim/CassetteCable.h`): the motor relay joins `CR1` and `CR2` while port `FF` bit 2 is set and its driver pulls the coil, bits 0 and 1 put 0, 0.46 or 0.85 V on `A15`, and a rising edge on `A14` sets the flip-flop that bit 7 reads. The latch, the relay's driver and the flip-flop are the board model's, so a fault on one of them reaches the cassette tests. Behavioural: the levels are the circuit's, not a measurement. Refused on a target without a Model I |
| `cassette fault relay` / `ladder` / `input` | a fault on one path of the cable model: the relay's contacts never close; the resistor of bit 0 open, so 01 gives the 0.46 V of 00; the input's amplifier stuck, so the flip-flop is always set. Refused before `cassette cable` |
| `wait "<text>" <ms>`, `expect "<text>" <ms>` | run until the serial log says so, looking only after the last match. A verdict is expected with its level: `"[ERR ] DRAM: RESULT FAIL"`; and the text is one a format of the firmware can print, as `refuse`'s is, or one put together at run time that `scripts/check_log.py` names (`scripts/check.sh`, rule 20): a line reworded fails there, not only when its scenario runs |
| `refuse "<text>"` | the log so far must not say so. The text has to be one that a format of the firmware can print, after its level if it gives one, or the refusal would pass for ever once the line is reworded (rule 20). A level alone (`"[ERR"`) refuses every line written at it; `"opening screen '<title>'"` has to name a title of the firmware. It is judged where it stands, so it stands after the line that closes what it guards - the run's verdict, `Report: END`: a line that comes later, or is still being sent, is not in the log yet |
| `never "<text>"` | the log must not say so by the end of the scenario, wherever the step stands: what must not happen at all, start to end (`never "[ERR"`). Its text is held to the firmware's formats as `refuse`'s is |
| `atleast "<text>" <number>` | the number right after the text, where the log last says it, is at least that: `atleast "minFree=" 400` |
| `atmost "<text>" <number>` | the log so far says it no more often than that, 1 or more (none is `refuse`): `atmost "Ledger: BEGIN" 1` where a ledger must not be logged again. Its text is held to the firmware's formats as `refuse`'s is |
| `press <button> [<times>]` | `MENU SELECT LEFT RIGHT UP DOWN`; waits until the screen is drawn and the firmware reads its buttons, as an operator waits for a screen to be finished |
| `hold <button> <ms>` | a button held that long, once the screen is drawn: for what looks at a button only now and then, as a RAM run looks at MENU between its phases |
| `select "<row>"` | a row of the menu that is open, by its label: `UP` or `DOWN` the shorter way to it, `SELECT`, and the log has to say that row was selected. The menus and their rows are in `sim/scenarios/menus.txt` |
| `idle` | run until the screen is drawn |
| `reset <ms>` | the Model I's RESET held |
| `key <legend> down` / `up` | a key of the Model I, by what is printed on it |
| `run <ms>` | let time pass |
| `rules clean [but <rule>...]` | no binding rule was broken. Judged where it stands and once more at the end of the scenario, the last `rules` step with its exceptions, so that a rule broken after it is not missed |
| `fights none [but <line> <time>...]` | the Mega never drove a line against the board - but each line named, for less than its time in all, a fight still going on included: `fights none but INT* 40us`, `fights none but RAS* 300ms`. Judged again at the end, as `rules` is |
| `ram used below <bytes> [oled <bytes>]` | the heap and the stack have held less than that together at every instruction: what static data leaves them less the closest they came. The second figure is the OLED images', whose frame buffer is on the heap; on one of them (`HARNESS_DISPLAY`) a step without it fails. The bench follows the stack pointer at every instruction and reads the heap's top (`__brkval`, `__heap_start`) from the ELF beside the image, which it needs. Static data growing does not change the figure; `scripts/size_check.sh` budgets static data by it, and `scripts/check.sh` (rule 25) holds every such step to that script's `HEAP_STACK_MOST`, or on the board map, which only the colour panels have, to its `COLOUR_FLOOR` less `INTERRUPT_FRAME`, and the oled figure to `HEAP_STACK_MOST` and `OLED_FRAME_BUFFER` together. `-v` prints it. Before the firmware has run, nothing is measured, and before its `Boot: display` line the figure to judge by is not known: the step fails |
| `refresh below <us>` | no DRAM row went longer without a cycle while the bus was held with the refresh armed, however short the hold, the hold going on now included; and no hold made 128 memory cycles and not 128 refresh cycles with the refresh not armed, which means its refresh stopped |
| `trace start <name>`, `trace stop` | from here to there the six strobes, `MUX` and `TEST*` are written to `sim/build/traces/<name>.vcd`, as a logic analyser on the cable would record them: for [the comparison below](#the-bench-against-a-logic-analyser). `stop` fails when no line moved |
| `joystick fitted` | the shield's joystick, an optional module, fitted: centred and released. Without it, nothing drives its axes: each reads the supply while the firmware has its pull-up on, and otherwise what an undriven line reads (`float`), so the firmware finds no joystick at power-on (`Boot: joystick none`) |
| `joystick <position>` / `press` / `release` | the fitted joystick: `centre`, `up`, `down`, `left`, `right`, `up-left`, `up-right`, `down-left`, `down-right`; its button pressed or released. Refused before `joystick fitted` |
| `mega reset` | the Mega reset, as by its reset button or by a terminal opening the serial port. Its EEPROM keeps what was written, as the part does (simavr leaves it alone at a reset): the settings come back (`settings-kept`). Each scenario starts with a blank EEPROM |
| `mega jump 0` | the Mega jumps to address 0 without a reset, as a program that runs away wraps around to it |
| `mega eeprom <address> <byte>` | a byte of the Mega's EEPROM (`0000`-`0FFF`, two hex digits) written from outside, as a programmer would: what the firmware reads at its next start. A block made invalid so, and the start says so (`stored-settings-at-start`) |
| `restart allowed` | the firmware may start again once more without failing the scenario |
| `serial "<text>"` | typed into a terminal on the Mega's serial port: each character handed to the UART's receiver, which passes them to the firmware at its baud rate, 63 at most. Fails while the firmware has not started its serial port, where they would be lost: `serial "r"` asks for the report from a menu (`serial-commands`) |
| `oled <step>` | the step - `wait`, `expect`, `refuse`, `atleast`, `atmost`, `press`, `hold`, `select`, `idle` or `run` - taken only on an OLED image (`HARNESS_DISPLAY` `SSD1306` or `SH1106`), skipped on the others: for a 128x64 page that waits to be turned where the other panels' do not. What a scenario judges - `rules`, `fights`, `never`, the refresh and the RAM - is the same on every panel and cannot be marked. A step marked so is checked by rule 20 as the step it marks |

A part or net of the Expansion Interface is written `ei:Z13`, one of the keyboard `kb:Z1`; on a
target without that board it fails the scenario.

**Menu rows** are selected by their label: `select "Diagnosis"`. The bench follows which menu is
open and which row it stands on from the log - a freshly started harness stands on the first row
of every menu, a menu opened again on the row it was left from with SELECT, Board Rev on the
revision that is set - and the library logs every row that is activated, with its number and
label, at its debug level (`MenuScreen[Main Menu]: actionTaken(): item 12 'About' activated`),
which the step checks. The bench reads the table when the scenario begins, so a `press UP` or
`DOWN` before the first `select` is followed too; and when the firmware starts again - `mega
reset`, `mega jump 0`, or a crash that wraps around, its first log line coming again - its
menus stand on their first rows and the revision is Unknown, as after a power-on, until the
settings kept in EEPROM set it again (`Config: board revision Unknown -> Rev G`, 1.8.0). A row added
to a menu then changes `sim/scenarios/menus.txt`, which `scripts/check.sh` compares with the
firmware's sources, and no scenario. The menu that greys out rows (Signal
Gen) is not in the table: its rows are counted with `press DOWN`, and greyed-out rows are
skipped.

**How a scenario closes.** Every scenario has a `rules` and a `fights` step - the bench
fails one without - so that none passes whatever the firmware did to the bus. Every scenario
that holds the bus with the refresh running says `refresh below 1750`: the longest gap the
bench has measured, 1.668 ms while 1.8.0 was written (below), with room.
[constraints.md](constraints.md), section 2, budgets against what that leaves below the 2 ms
a row keeps its contents, never against the 2 ms itself. One that does not hold the bus that
way says why in a comment (`# No refresh line: ...`), since `refresh` fails where no refresh
cycle ran; `scripts/check.sh` (rule 25) wants one or the other in every scenario. A line
exempted from `fights` takes the bound its scenario's `-v` run shows, with room. A text the
scenario must not see is a `refuse` after the line that closes what could write it, or a
`never` for the whole run; a count that has to be right is an `expect` of the right one, not
a `refuse` of one wrong one, and a line that must come once is an `atmost` of it.

The firmware runs only while a step waits for it - `rules`, `fights`, `refresh`, `ram`,
`refuse` and `never` take no time - so a scenario's log can stop in the middle of a line,
where its last wait found its text: the log `-L` keeps of `dram-z19-output-stuck` ends
`[ERR ] DRAM: RESULT FAIL errors=16384`, what its last `expect` waited for, without the
rest of that line. A line that has to be whole in the log is followed by a step that waits
for what comes after it.

**The log's own rules.** Whatever a scenario looks for, once its steps have passed its whole
log is held to what [conventions.md](conventions.md) asks of every line (`sim/LogRules.h`,
`test/test_sim_log_rules`): no line of the harness over 100 characters, its level not
counted - the library's lines, which name the function that writes them, the ledger's
`evidence` and `map` lines and the oscilloscope's snapshot of levels excepted (section 3.3;
its line of outputs is held to 100); and one `RESULT` for each `START` of a tag, a `SKIPPED`
standing alone only as the first `RESULT` of its tag since a screen opened (section 3.1).
`scripts/check_log.py` holds the formats to the same in the source; the bench sees what only
a run shows - a value as long as it gets, a line written twice. A start again begins both again.

Every word is checked. A level or a direction that is neither of its two words, a number that is
not one (`5s`, `x`), a pin the model does not connect, a key that is not on the keyboard, a rule
or a line after `but` that does not exist, an empty text, a trace name that is not letters,
digits, `-` and `_`: each fails with the step's grammar. A scenario without a `target` step
fails. The firmware starting again fails it too: its first log line coming a second time means
it was reset or ran away and wrapped around, unless a `restart allowed` came first. So does a
board model that gave up settling - gates in a loop that never come to rest - since what the
firmware read from it means nothing. A fault, a
key or RESET reaches the Mega's input pins from the next instruction on. A pin the Mega drives
reads its line, as on the chip, so a line a fault holds wins over the Mega's own output: `fault
net ~{TEST} high` keeps `TEST*` high however the firmware drives it.

Inside a quoted text `\"` is a double quote and `\\` a backslash, so a whole ledger line can be
expected: `expect "Ledger: suspect Z19 4116 explains \"DRAM 4000 bit 3\" alone=1" 5000`.

## From a field report to a scenario

A report from a machine - About's lines from `Report: BEGIN` to `Report: END`, and the log
of the run before them - holds most of what a scenario of that machine needs. Written as
one, it shows what the firmware does there as often as needed, and keeps a defect the
report showed from coming back.

| What the report or the log says | The step |
| --- | --- |
| `Report: target=Model I board=Rev G` | `target model-i revg`. `Model I + EI` is `model-i+ei <rev>`, `EI alone` is `ei`, `EI outward` is `ei-outward`, `nothing` is `nothing`; `Rev A`, `Rev D`, `Rev E` and `Rev G` are `reva` to `revg`, a TEC 20 or 50 board is `jap20`. Where the board is `Unknown`, the owner says which it is - `Detect: revision hint:` is a start |
| `Target: ras=1` or `rd=1`, `Diag: Model I running` | `z80 running` |
| `Report: display=... joystick=1` | `joystick fitted` |
| `ROM: RESULT ... A=<A> B=<B> C=<C>` | `rom sums <A> <B> <C>`, or `rom level2` with the image of the machine's ROM |
| `EI: RESULT PASS ticks=40` | `crystal 4000000`: a tick a second is 100,000 Hz of the crystal |
| what the owner found faulty, and the ledger's suspects | a `fault` step for each |
| `MenuScreen[Main Menu]: actionTaken(): item 13 'About' activated`, `opening screen 'About'` | `select "About"`, `wait "opening screen 'About'" 5000`: the run's path, row by row |
| each `RESULT` line, and each line the defect is about | an `expect` of it, with its level |

`short/about-report` reads like one: a Rev G (`target model-i revg`) whose DRAM `Z19` has
its output stuck low (`fault pin Z19 14 low`), where HW Detection logs `[WARN] Ledger:
hardware detection, 28 probes, 1 failed: DRAM 4000 bit 3`, About's report says `Report:
target=Model I board=Unknown`, and Diagnosis, once Board Rev is set, `[ERR ] Ledger: suspect
Z19 4116 explains "DRAM 4000 bit 3" alone=1` (1.8.0, captured from that scenario). The
ledger of a report can also be computed again without the bench: `scripts/diagnosis/replay.cpp`
reads it from the log ([test/README.md](../test/README.md#the-fault-dictionary)), and
`test/test_ledger_replay` holds it to ledgers the bench logged.

What the models cannot be. They are Rev A, D, E and G main boards, the Japanese board (TEC
20, and 50 as the same), the ALPS keyboard - on the Japanese board through the Tandy-to-TEC
adapter, as the reference has no netlist of the TEC keyboard - and one Expansion Interface,
each as its netlist has it. A lower-case modification on a Tandy board, a printer or a disk
drive are not there; an RS-232 card, the cassette cable and a Z80 are stand-ins
(`plug rs232`, `cassette cable`, `z80 running`); and a fault that is not a level - a slow
chip, a supply that sags, noise - cannot be put on a model at all (below, "What it cannot
show"). Such a report is answered from the log and the replay, not from a scenario.

## The monitors

`sim/Monitors.h` turns binding rules of [constraints.md](constraints.md) into assertions on the
Mega's pins, checked every time the firmware writes a port - `pin-53-input` also when it writes
port B's direction or `SPCR` - once more at each `rules` step, and at the end of the scenario:

| Rule | Broken when | Section |
| --- | --- | --- |
| `latch-write` | a write cycle at `37E0-37FF`: `WR*` and `RAS*` low as the Mega drives them or as the lines are, since the interface decodes its strobes from the lines - with `WR*` held low on the cable a read there is a write. After `allow ei-writes`: one that `EiWriteList.h` does not list, without its data driven, held longer than 20 us, at `37E8` in a run started with `plug=0`, at `37ED-37EF` with a drive selected, or at an address the step takes out | 14 |
| `keyboard-data` | the data bus is driven while `RAS*` is low and the address is in `3800-3BFF` | 24 |
| `bus-without-test` | an address, data or strobe pin is driven without `TEST*` low - as the Mega drives it and as the line is, which a fault can hold high - with a Model I on the cable | 26 |
| `both-relays` | both cassette remote pins are outputs | 12 |
| `pin-17-driven` | Mega pin 17 is an output | 21 |
| `sys-res-driven` | `SYS_RES*` is an output | 25 |
| `shared-line-high` | `INT*`, `WAIT*` or `TEST*` is an output driven high for more than 100 us at a stretch. Library 2.2.1 drives none of them high; up to 1.4.0 its `begin()` drove `INT*` and `WAIT*` high, for 8 us before the firmware let go, within the rule | 22 |
| `ground-pin-driven` | Mega pin 5 or 6 is an output | 6 |
| `refresh-timer` | while the bus is held, Timer 2 is not as `setup()` left it: `OCR2A` not 200, or its mode, prescaler or output pin changed | 3 and 4 |
| `pin-53-input` | Mega pin 53, the SPI's `SS`, is an input while the SPI is the master (`SPCR`'s `MSTR` set): pulled low it would make the SPI a slave, and the display stop | 6 |

A broken rule names its section, in the step's failure and in the report.

A rule can only break where a scenario runs the code that could break it:

| Rule | The code that could break it | Scenarios that run it |
| --- | --- | --- |
| `latch-write` | every write to memory: the RAM suites and single algorithms, HW Detection's DRAM scan, EI Check, the Signal Generator's write strobe, from its menu or the oscilloscope's bar; EI Writes' writes to the latches; with `WR*` held low, every read at `37E0-37FF` - Target's clock question, EI Check, EI Writes | every boot (HW Detection); `dram-suite-revg`, `vram-suite-revg`, `ei-ram-*`, `dram-single-*`, `ei-check-*`, `signal-generator`, `scope-generator`, `ei-writes-*`, `ei-wr-held-low` |
| `keyboard-data` | the data bus driven while a read of `3800-3BFF` is on: the Keyboard tester, HW Detection, the RAM suites' address tests, the Signal Generator's address with `RAS*` low, Walk all's `RAS*` step | every boot; `keyboard`, the suites, `siggen-walk`, `siggen-walk-all` |
| `bus-without-test` | every takeover and release of the bus | every scenario that takes it; `restart-without-reset`, `test-held-low`, `test-stays-high` at its edges |
| `both-relays` | the motor relay, and the cassette suite | `cassette-relay-and-song`, `cassette-suite-no-cable`, and `cassette-suite-cable` and its faults, where the relay joins the two pins |
| `pin-17-driven` | the reading of edge pin 39 by Target and HW Detection | every boot; `boot-nothing` |
| `sys-res-driven` | the bus check's reset test | `bus-check-reset` |
| `shared-line-high` | every takeover and release of the bus (`TEST*`), the Signal Generator and its Walk all, EI Check and EI Writes, which let go of `INT*` with the Mega's pull-up on, and the library's `begin()` (which drove `INT*` and `WAIT*` up to 1.4.0) | every boot; `signal-generator`, `siggen-walk-all`, `ei-check-*`, `ei-writes-*`, `test-held-low`, `test-stays-high` |
| `ground-pin-driven` | nothing drives pins 5 and 6; a change to how pins are set up | every boot |
| `refresh-timer` | every hold with refresh, and the two that stop it: the song player and the Signal Generator | every scenario that takes the bus; `cassette-relay-and-song`, `signal-generator`, `siggen-walk-all` |
| `pin-53-input` | the display's driver, which begins the SPI, and every write of port B's direction | every boot of a colour panel's image |

and two measurements: for every line, how often and for how long the Mega drove it against the
board - looked at whenever the firmware writes a port, and whenever the board moves a line by
itself while the Mega's pin is an output (the interface's clock and one-shots, a Z80), so that
a fight the board begins counts from its start; and the longest any of the 128 DRAM rows went
without a cycle while `TEST*` was held (`sim/RefreshWatch.h`). Every cycle with `RAS*` refreshes its row; a cycle counts as a refresh
cycle only when `RAS*` rises with `RD*`, `WR*` and `CAS*` left high, since the library lowers
`RAS*` first. A hold in which the refresh was armed - Timer 2's compare interrupt on, which
every port write reads from `TIMSK2` - is judged by time however short it is, up to the last
port write that saw the refresh armed: a keyboard scan whose refresh interrupts kept off starve
shows as a RAM test's would, and the song player, which takes the bus and then disarms the
refresh on purpose for the tune, is judged up to there. The raw holds of
[constraints.md](constraints.md), section 5, which never arm it, are judged only once they have
made a sweep of refresh cycles; a hold, or the part of one after its refresh was disarmed, that
made 128 memory cycles and not 128 refresh cycles has lost its refresh. The rules are functions
of the ports, and for two of them of time and of Timer 2 (`sim/Rules.h`); `test/test_sim_rules`
breaks and keeps each of them once.

A line exempted from `fights` takes a bound: what the firmware is meant to do there - the
bus check's pulse on a shorted line, `TEST*` driven low against a line held high, a Rev A's
three lines - has a length, and a firmware that drives the line for longer fails. Bounds are
read from a run with `-v`, which prints each line's fights, and given room for a few
instructions more.

## Two images compared

A change that must not change what the harness does - code moved, a helper written once,
dead code taken out - is shown so on the bench: the scenarios its code runs in, run on the
image before it and on the image after it, every line of the cable and the serial log the
same. `-T <folder>` writes both for each scenario: `<folder>/<scenario>.trace`, all 36 lines
from the `target` step to the end, and `<folder>/<scenario>.log`, the log as `-L` writes it.
Then one command compares the traces and one the logs:

```sh
FIRMWARE_HEX=before.hex sh sim/run.sh -T /tmp/before sim/scenarios/short/boot-revg.scn
FIRMWARE_HEX=after.hex  sh sim/run.sh -T /tmp/after  sim/scenarios/short/boot-revg.scn
python3 -B scripts/trace/compare.py --lines /tmp/before /tmp/after   # or --lines --untimed
python3 -B scripts/log_normalise.py /tmp/before /tmp/after
```

Each takes two folders, every trace or log compared with the one of the same name, or two
files; exit status 0 the same, 1 different, 2 what it cannot read.

**The trace** (`sim/LineTrace.h`) has a record for every change of a line: the Mega cycles
since the record before; who made it - the firmware, by the register it wrote (`PORTA`,
`DDRA`), the refresh interrupt (`porta`), the board by itself (`board`: the interface's
clock, a Z80), a step of the scenario (`step`); and every line that changed, with what the
Mega does on it and its level: drives it high or low (`H`, `L`), drives it and something
holds it the other way (`h`, `l`), pulls it up (`u`, or `d` where the board holds it low),
lets it go (`1` and `0` the board's level, `z` nothing drives it). The serial log's lines
stand between the records, where they ended. Two runs of one image write the same trace and
log, byte for byte: simavr, the board models and the scenario's steps all go by the Mega's
cycles.

**The same** (`--lines`) is every record the same - the lines, their levels and directions,
who changed them and at which cycle. A moved edge, a level, a cycle more or less is a
difference; the first is named with its time and the last log line before it, and nothing
after it is judged, since from there on everything may be shifted. An image changed without
moving a cycle passes. Two build ids of different lengths move every cycle after the boot
line that sends them: build both images from commits, or both from a changed tree.

**The same in order** (`--lines --untimed`) is what the firmware itself does on every line -
drives it high or low, pulls it up, lets it go - the same, change for change, whenever it
happens. A change that moves a cycle anywhere moves everything after it, and the refresh
interrupt then falls between other cycles than before; this is what has to stay the same
then. The interrupt's own writes are left out (the `refresh` step judges them), and so are
the levels the board answers with: the log shows what the firmware made of them. It says
where the times part, which shows a pulse made longer or a takeover that takes longer.

**The log**: `scripts/log_normalise.py` masks what two images of one behaviour say
differently whatever they do - the build id and the library's commit, free RAM and
`minFree`, the uptime, `ms=` and `bus held ... ms` - and prints the differences of the rest;
with one log it prints it masked. A count that depends on how fast the firmware runs, EI
Check's `ticks=` or the mirror's loads, is compared as it is: whether its difference is one
is the reader's to judge.

A trace can be large: `boot-revg` 6.5 MB, `rom-detection` 21 MB, `ei-writes-declined` 0.14
MB, and with a Z80 running on the cable (`z80 running`) its every cycle: `target-outward-moved`
620 MB. Without `-T` none of it is done, and the bench runs as fast as before.

## The bench against a logic analyser

The bench runs the firmware in a simulator of the Mega. Whether that simulator keeps the
Mega's time - how long an instruction takes, when an interrupt gets in - only a Mega can
say. So far none has: every figure above is the simulator's, and one of them is the margin
of the DRAM refresh ([constraints.md](constraints.md), section 2), which is "calculated,
not measured".

A logic analyser on the harness's own cable can say it, **with nothing on the cable**: no
Model I is at risk. The bench writes what it believes the bus lines do as a trace, you
capture what they do, and `scripts/trace/compare.py` puts the two side by side.

**What you need.** An analyser with 8 channels that samples at 24 MHz and whose inputs
stand 5 V (the usual small USB ones do), PulseView or sigrok-cli, and three resistors of
about 10 kOhm.

**The resistors.** From `TEST*`, `RAS*` and `RD*` to +5 V (the Mega's 5V pin). A Model I
has such a resistor on `TEST*`; without one the line floats, and the harness does not take
a bus whose `TEST*` reads low. `RAS*` and `RD*` float as well until the harness has held
the bus once, and Target listens to them before that: if they pick up noise it hears a
running machine, or the outward connector of an interface, where nothing takes the bus.

**The clips.** On the 40-pin end of the cable, so that the shield and the cable are in the
picture too; ground on pin 8, 29 or 37.

| Line | Connector pin | Mega pin |
| --- | --- | --- |
| `RAS*` | 1 | 2 |
| `CAS*` | 3 | 3 |
| `MUX` | 16 | 16 |
| `RD*` | 15 | 19 |
| `WR*` | 13 | 15 |
| `IN*` | 19 | 18 |
| `OUT*` | 12 | 14 |
| `TEST*` | 23 | 47 |

Name the channels in PulseView as in the first column, with or without the asterisk. If
they stay `D0` to `D7`, tell the tool: `--map D0=RAS,D1=CAS,...`. With fewer channels, what
is there is compared; `RAS*` has to be.

**The capture.**

1. Flash the image the bench runs (`pio run -e mega2560_ci -t upload`), so that both are the
   same build.
2. Start the harness with nothing on the cable. If Target proposes anything but "nothing",
   say "nothing" with UP and DOWN. The bus check fails - there is nothing there - and any
   button leads to the main menu.
3. Open ROM. In PulseView: 24 MHz, three seconds' worth of samples. Start the capture, then
   press SELECT on ROM Detection. It reads the ROM's place for about a second, with nothing
   to read: the same read cycle some 27,000 times, the DRAM refresh between them.
4. Export the capture as VCD ("Value Change Dump").

**The comparison.**

```sh
sh sim/run.sh sim/scenarios/long/bus-cycles.scn     # writes sim/build/traces/bus-cycles.vcd
python3 scripts/trace/compare.py sim/build/traces/bus-cycles.vcd capture.vcd
```

It does not lay the two recordings over each other: they start at different moments, and
one runs on a simulated clock. It cuts each into bus cycles - from the first strobe going
low until all are high again and `MUX` has fallen - and compares, kind by kind (a read, a
refresh), where each edge falls from the cycle's start. Then what a simulator is most
likely to get wrong, which the inside of a cycle cannot show because a cycle runs with
interrupts off:

| Figure | The bench says | What it is |
| --- | --- | --- |
| refresh period | 12.56 us | the timer |
| cycle to refresh | 5.5 us | how soon after a read the refresh that waited gets in: the interrupt's way in |
| read to the next | 36.3 us | the loop around a read, and what the refresh costs it |
| 128 refreshes, the longest | 1.630 ms | every row of the DRAM once. This is the figure the 2 ms of [constraints.md](constraints.md), section 2, is about |
| TEST* held, the longest | 2.25 s | how long the harness holds the bus at one stretch, from `TEST*`'s own edges; not judged when the capture has no `TEST*` |
| TEST* held, the median | 1.12 s | the same for the median hold |

An edge may be off by two sample periods and a hundredth - the two clocks are not the same
crystal. The tool takes the sample rate from the file where sigrok has written it, else
from the times in it; `--rate-hz 24000000` says it outright. It prints both tables and ends
with "The capture agrees with the bench" (exit status 0) or with one `DIFFERENT` line for
each figure that is off (1), saying by how much the two may differ. What it cannot read it
says, with status 2 - and so it does when nothing could be compared: no kind of cycle the
bench made twenty of, and no figure of the cycles. `--tolerance-ns` replaces the two sample
periods.

**What a difference means.** Inside a cycle: the bench stamps a pin at the wrong moment,
or the two are not the same build. Between cycles: the simulator's timer or its interrupts
are not the Mega's - then the figures of the bench are to be corrected, the refresh margin
first, and not the tool. A few cycles "of kinds the bench does not make" are lines that
nobody drives; many are the harness doing something the bench does not.

**What it cannot show.** Levels and edges: an analyser sees 0 and 1. Anything shorter than
two samples, which it says it has not judged. The address and data lines, which eight
channels do not hold. And nothing about a bus with a Model I on it.

The tool's own tests (`scripts/trace/test_compare.py`, run by `scripts/check.sh`) make a
capture from a recording - sampled at another moment, by a clock that is off, under other
names, with noise on the open lines - and change one thing at a time in it. **No real
capture has been read by it yet.** The reader keeps to the VCD format as it is specified
and to how sigrok lays its files out as far as that is known here; the first capture is
its test.

## What it has shown so far

Measured in simulation, each for the first time:

| | |
| --- | --- |
| Longest gap between two cycles of a DRAM row, bus held, over every scenario (1.2.1, which counted every cycle with `RAS*` as a refresh) | **1.65 ms** (the limit is 2 ms; the firmware's calculated figure for `OCR2A = 200` is 1.61 ms) |
| The same with every hold that arms the refresh judged, however short (1.8.0) | **1.668 ms** at most over the short and long sets while 1.8.0 was written, in `short/dram-size-past-a-fault` and `long/boot-model-i-with-ei`; 1.665 ms in a page of the memory viewers (`short/memory-viewers`) when the rule came; 1.659 ms over the short set of the finished 1.8.0, in `short/dram-z19-output-stuck` |
| The whole DRAM suite on 16K | 102 s with the bus held throughout, no error |
| `INT*` driven high against an Expansion Interface that is asking, between the library's `begin()` and the firmware's release | 8.0 us, twice per start, with library 1.4.0; 2.2.1 does not drive it high |
| A Rev A main board and the harness driving `RAS*`, `CAS*` and `MUX` against each other, over `long/boot-reva`: a start, hardware detection and a second bus check | 0.28 s in all; on `RAS*` alone 59,828 times ([constraints.md](constraints.md), section 19) |
| The Expansion Interface's clock, counted on `INT*` by EI Check for one second of the Mega's | 39 or 40, by where in a period the second begins |
| Heap and stack on the OLED images, Screen Mirror, Diagnosis and the report (`short/ram-mirror-report`, 1.8.0, Arduino IDE build) | **4,278 B** on the SSD1306, **4,281 B** on the SH1106, of the 4,298 B their budget leaves, and the firmware's `minFree` 152 B and 94 B, below the 400 B the colour panels keep; some 870 B less, and a `minFree` of 689 B at the least, once the mirror kept only what a 128x64 view draws and the judged ledger left the stack of a ledger without a table (each image's figures: [README.md](README.md#build-footprint)) |
| Main menu drawn (480x320 ST7796) | 1.1 s |
| One row down in a menu | 0.5 s |
| The introduction of a RAM test drawn | 2.3 s |

The firmware does not look at its buttons while it draws, nor while it computes what to
draw - Diagnosis judges the ledger for most of a second before a line of it shows. A press
that begins and ends inside those times is lost, on the bench and on the device.

Four defects of the firmware, each found by a scenario and fixed with it:

| Scenario | What the firmware did |
| --- | --- |
| `short/dram-z19-output-stuck` | With one bit of the first DRAM block wrong, hardware detection said "no DRAM answered - check Model I power and connector". It now says that memory answers and which bits are wrong |
| `long/ei-dram-chip-removed` | A RAM test over more than one bank logged its verdict, and set the LED, only after the operator had paged through the summary. Both now come first |
| `long/boot-reva` | On a Rev A board the bus check reported the three lines that board holds by design as stuck, also with Board Rev set to Rev A. They are now shown as held by the board and not counted |
| `short/siggen-walk` | A walk every 100 ms in the Signal Gen menu took two steps a second: the menu redrew its row at every step, a redraw on the 480x320 panel takes about as long as the step, and the bus moved only between redraws. A row now shows the moving value only at a step of a second or longer |

And what the bench found out about the models' and the harness's own assumptions:

- **An undriven line keeps its charge.** Asking "is this line driven" with the pull-ups off
  read 1 on a bare cable where an open wire reads high. The firmware now discharges the
  lines first (`pull()`), and the bench has the step `float high` to ask the question.
- **The monitors were one write late.** The simulator announces a port write before it
  stores it; a fight that lasted exactly one write was missed until the monitors took the
  value in flight. The figures in the table above are from after that.
- **Target could not know an Expansion Interface whose clock's bit is dead.** Two of the
  four fault scenarios of the interface started with "nothing" proposed and the operator
  saying what is there. Since 1.2.1 Target asks such a cable for memory, and both start
  with "EI alone?".

## What it cannot show

- **Anything electrical.** Levels, currents, edges, noise, margins. A line is high, low or not
  driven; two outputs against each other are counted and the line reads low. The cassette
  cable's voltages are the circuit's nominal ones, and its input answers every rising edge:
  whether the cassette tests' limits hold on a machine is for a machine to say.
- **What a line that nothing drives reads.** The bus check's stuck-high test assumes such a
  line reads low on the Mega. With `float high` every line it looks at is "stuck high". Which
  is true on a real Model I under `TEST*` is for the bench to say, not for this one.
- **Timing below one instruction of the Mega**, and anything a part needs time for. The
  models answer at once. A chip that is too slow passes here.
- **The Z80.** The models have none. `z80 running` stands in for one that waits at the ROM's
  prompt, the pattern the harness listens for and not a program. On a Model I it is a loop
  shaped like the ROM's keyboard routine at 1.774 MHz, each machine cycle timed in T-states
  as the Z80's data sheet draws it: fetches with their refresh cycles, and a read of a row
  every 55 T-states, with `RD*` low for two of them (`sim/Rig.h`). Behind an Expansion
  Interface alone it is reads of two microseconds on `RAS*` and `RD*`. It only reads, and
  where the harness takes the bus it lets go and waits (on a Rev A, whose `RAS*` goes on,
  it runs on behind the buffers): a write cut short, or a program that loses its place -
  the riskiest moment there is - does not exist here. Whether the Mega samples a real Z80's
  read cycle fast enough is for a real machine to say.
- **A board that is switched off.** The models are logic with their power on. A Model I
  that is off while its Expansion Interface is on would load the bus through the protection
  diodes of every chip on it and pull `TEST*`, `INT*` and `WAIT*` down through their
  resistors to a dead rail. None of that is logic, and there is no scenario for it; what the
  Target step makes of the one sign such a board still gives - its ground on pin 39 - is a
  host test of the rule.
- **The display.** What the firmware draws goes nowhere. Only what it writes to the serial
  port is checked.
- **Any path no scenario walks.**

The models and the firmware also share their sources: the same netlists, the same reading of
the library. Where that reading is wrong, both are wrong together, and the bench agrees with
itself. Only a Model I settles that.
