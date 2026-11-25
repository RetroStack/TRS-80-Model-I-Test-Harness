# The simulated bench

The firmware image, exactly as it is flashed, running in an AVR simulator with its pins on
models of the Model I's boards. It answers a question nothing else here can: **what does this
firmware do, from power-on, when that part of the machine is broken?**

It is not a Model I. What it can and cannot show is at the end of this page, and that part
matters as much as the rest.

## What runs

| | |
| --- | --- |
| The firmware | `.pio/build/mega2560/firmware.hex`, every instruction of it and of the library it is built with |
| The Mega | [simavr](https://github.com/buserror/simavr) 1.8: ports, timers, UART, SPI, interrupts |
| The boards | `test/support/boardsim`: Rev A, D, E and G main boards, the keyboard and the Expansion Interface, each generated from its KiCad netlist (see `test/README.md`) |
| The operator | a scenario: buttons of the shield, the Model I's RESET and keys, pressed for a time |
| The bench's eyes | the serial log, and the pins themselves |

simavr is fetched at a pinned commit into `sim/build/`, which git ignores, and built with the
host's compiler by `sim/build_simavr.sh`. It is GPL v3; nothing of it is copied into this
repository or linked into the firmware.

## Running it

```sh
pio run -e mega2560          # the image
sh sim/run.sh short          # the short set, about five minutes
sh sim/run.sh                # everything, a good half hour
sh sim/run.sh -v -l sim/scenarios/short/keyboard.scn
```

`-v` prints what the monitors saw, `-l` the whole serial log. CI runs the short set on the
image it has just built.

Two scenarios need a Level II ROM image, which is not in this repository; they are skipped unless
`TRS80_M1_ROM` names one (12K, the three 4K parts in order).

## A scenario

A text file, one step a line:

```
name    Rev G, the output of one DRAM stuck low: the firmware names the chip
target  model-i revg
fault   pin Z19 14 low

wait    "Opening screen 'Main Menu'" 60000
press   DOWN 3
press   SELECT
...
expect  "DRAM: Main board bit 3 (Z19) errors=16384" 10000
rules   clean
fights  none
```

| Step | Meaning |
| --- | --- |
| `target` | `nothing`, `model-i <rev>`, `model-i+ei <rev>`, `ei`, `ei-outward`; `<rev>` is `reva`, `revd`, `reve`, `revg`. `ei-outward` puts the cable on the outward connector of an Expansion Interface |
| `crystal <Hz>` | the crystal fitted in the Expansion Interface, 4000000 unless said: for a clock at the wrong rate |
| `z80 running` | with `ei` or `ei-outward`: a Model I runs behind the interface. `RAS*` and `RD*` move on its bus connector, which is all of a Z80 that the harness listens for |
| `rom level2` | the image named by `TRS80_M1_ROM` in the ROM sockets (Rev G) |
| `screen <line> "<text>"` | a line of the Model I's screen, 0 to 15, as its ROM left it: the models have no Z80 to print one. Before the firmware runs |
| `float high` / `low` | what the Mega reads on a line that nothing drives; `low` unless said |
| `fault remove <part>` | a part out of its socket |
| `fault pin <part> <pin> low` / `high` / `open` / `none` | one pin of a part; `none` takes the fault back, for a chip that has been pulled or swapped |
| `fault net <name> low` / `high` | a line shorted to a rail |
| `fault bridge <name> <name>` | two lines shorted to each other |
| `wait "<text>" <ms>`, `expect "<text>" <ms>` | run until the serial log says so, looking only after the last match |
| `refuse "<text>"` | the log so far must not say so |
| `press <button> [<times>]` | `MENU SELECT LEFT RIGHT UP DOWN`; waits until the screen is drawn, as an operator does |
| `idle` | run until the screen is drawn |
| `reset <ms>` | the Model I's RESET held |
| `key <legend> down` / `up` | a key of the Model I, by what is printed on it |
| `run <ms>` | let time pass |
| `rules clean [but <rule>...]` | no binding rule was broken |
| `fights none [but <line>...]` | the Mega never drove a line against the board |
| `refresh below <us>` | no DRAM row went longer without a cycle while the bus was held |

A part or net of the Expansion Interface is written `ei:Z13`. Menu rows are reached by counting
presses of `DOWN`: a freshly started harness stands on the first row of every menu.

## The monitors

`sim/Monitors.h` turns binding rules of [constraints.md](constraints.md) into assertions on the
Mega's pins, checked every time the firmware writes a port:

| Rule | Broken when | Section |
| --- | --- | --- |
| `latch-write` | a write cycle at `37E0-37FF` | 1 |
| `keyboard-data` | the data bus is driven while `RAS*` is low and the address is in `3800-3BFF` | 24 |
| `bus-without-test` | an address, data or strobe pin is driven without `TEST*` held low, with a Model I on the cable | 26 |
| `both-relays` | both cassette remote pins are outputs | 6 |
| `pin-17-driven` | Mega pin 17 is an output | 21 |
| `sys-res-driven` | `SYS_RES*` is an output | 25 |

and two measurements: for every line, how often and for how long the Mega drove it against the
board; and the longest any of the 128 DRAM rows went without a cycle while `TEST*` was held.

## What it has shown so far

Measured in simulation, each for the first time:

| | |
| --- | --- |
| Longest gap between two cycles of a DRAM row, bus held, over 10.4 million refresh cycles | **1.65 ms** (the limit is 2 ms; the firmware's calculated figure for `OCR2A = 200` is 1.61 ms) |
| The whole DRAM suite on 16K | 102 s with the bus held throughout, no error |
| `INT*` driven high against an Expansion Interface that is asking, between the library's `begin()` and the firmware's release | 8.0 us, twice per start |
| A Rev A main board and the harness driving `RAS*`, `CAS*` and `MUX` against each other, over `long/boot-reva`: a start, hardware detection and a second bus check | 0.28 s in all; on `RAS*` alone 59,828 times ([constraints.md](constraints.md), section 19) |
| The Expansion Interface's clock, counted on `INT*` by EI Check for one second of the Mega's | 39 or 40, by where in a period the second begins |
| Main menu drawn (480x320 ST7796) | 1.1 s |
| One row down in a menu | 0.5 s |
| The introduction of a RAM test drawn | 2.3 s |

The firmware does not look at its buttons while it draws. A press that begins and ends inside
those times is lost, on the bench and on the device.

Three defects of the firmware, each found by a scenario and fixed with it:

| Scenario | What the firmware did |
| --- | --- |
| `short/dram-z19-output-stuck` | With one bit of the first DRAM block wrong, hardware detection said "no DRAM answered - check Model I power and connector". It now says that memory answers and which bits are wrong |
| `long/ei-dram-chip-removed` | A RAM test over more than one bank logged its verdict, and set the LED, only after the operator had paged through the summary. Both now come first |
| `long/boot-reva` | On a Rev A board the bus check reported the three lines that board holds by design as stuck, also with Board Rev set to Rev A. They are now shown as held by the board and not counted |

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
  driven; two outputs against each other are counted and the line reads low.
- **What a line that nothing drives reads.** The bus check's stuck-high test assumes such a
  line reads low on the Mega. With `float high` every line it looks at is "stuck high". Which
  is true on a real Model I under `TEST*` is for the bench to say, not for this one.
- **Timing below one instruction of the Mega**, and anything a part needs time for. The
  models answer at once. A chip that is too slow passes here.
- **The Z80.** The models have none: the Model I of the model never runs a program, the bus
  check does not see it move, and the moment of taking the bus from a running CPU - the
  riskiest moment there is - does not exist here. Listening for the ROM's keyboard scan is
  therefore never reached on the bench; its rule is tested on the host, and whether the Mega
  samples a Z80's read cycle fast enough is for a real machine to say.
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
