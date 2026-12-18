# Hardware and Toolchain Constraints

**Maturity: Binding.**

Every entry here is a trap that already exists in the tree or in the hardware. They are
recorded because each one fails *silently* - the build stays green, the screen looks
right, and something else breaks. Read this before designing anything new.

Paths under `src/` are the TRS-80 Model I Arduino library's, at the commit `platformio.ini`
pins; the others are this repository's.

## Table of contents

- [1. The TEST\* bus-takeover flaw](#1-the-test-bus-takeover-flaw)
- [2. DRAM refresh margin is about 20 percent](#2-dram-refresh-margin-is-about-20-percent)
- [3. Pin 10 is OC2A and will silently reprogram refresh](#3-pin-10-is-oc2a-and-will-silently-reprogram-refresh)
- [4. Model1.begin(2) resets the refresh period](#4-model1begin2-resets-the-refresh-period)
- [5. Who refreshes DRAM, and when](#5-who-refreshes-dram-and-when)
- [6. There is no spare hardware UART](#6-there-is-no-spare-hardware-uart)
- [7. SPI is shared between the display and the SD card](#7-spi-is-shared-between-the-display-and-the-sd-card)
- [8. src/port_config.h is the pin map](#8-srcport_configh-is-the-pin-map)
- [9. -flto is load-bearing](#9--flto-is-load-bearing)
- [10. "No malloc" is already false](#10-no-malloc-is-already-false)
- [11. New screen .cpp files must be added to arduino_ide_includes.h](#11-new-screen-cpp-files-must-be-added-to-arduino_ide_includesh)
- [12. The two cassette APIs are electrically disjoint](#12-the-two-cassette-apis-are-electrically-disjoint)
- [13. Things that simply are not reachable](#13-things-that-simply-are-not-reachable)
- [13a. Expected aliasing, which is not a fault](#13a-expected-aliasing-which-is-not-a-fault)
- [14. Writing 0x37EC issues a floppy command](#14-writing-0x37ec-issues-a-floppy-command---it-is-not-a-register-write)
- [15. Reading 0x37E0 has a side effect](#15-reading-0x37e0-has-a-side-effect)
- [16. readIO() waits 1.25 us before it samples](#16-readio-waits-125-us-before-it-samples)
- [17. asmWait() took 8 bits until 2.1.0](#17-asmwait-took-8-bits-until-210)
- [18. The harness destroys the target's software state](#18-the-harness-destroys-the-targets-software-state)
- [19. Rev A main boards keep driving RAS\*, CAS\* and MUX under TEST\*](#19-rev-a-main-boards-keep-driving-ras-cas-and-mux-under-test)
- [20. A read where nothing responds reads what the lines hold](#20-a-read-where-nothing-responds-reads-what-the-lines-hold)
- [21. Edge connector pin 39 is not the same on every board](#21-edge-connector-pin-39-is-not-the-same-on-every-board)
- [22. INT\*, WAIT\* and TEST\* are shared lines with pull-ups](#22-int-wait-and-test-are-shared-lines-with-pull-ups)
- [23. The Expansion Interface is not a transparent extension of the bus](#23-the-expansion-interface-is-not-a-transparent-extension-of-the-bus)
- [24. The keyboard answers to RAS\* and the address alone](#24-the-keyboard-answers-to-ras-and-the-address-alone)
- [25. SYS_RES\* is an output of the main board](#25-sys_res-is-an-output-of-the-main-board)
- [26. What TEST\* switches off, and what it switches on](#26-what-test-switches-off-and-what-it-switches-on)
- [27. RAS\* on the connector is the Z80's MREQ\*](#27-ras-on-the-connector-is-the-z80s-mreq)
- [Where the hardware facts come from](#where-the-hardware-facts-come-from)

## 1. The TEST\* bus-takeover flaw

`TEST*` is the only bus-takeover primitive available. Asserting it floats the Z80 off
the bus and hands address, data, and control to the Arduino.

The Model I has a documented hardware design flaw here, described in the library's
`docs/TESTMod.md`: `TEST*` gates the bus buffers directly and **does not wait for
`BUSAK*`**. The CPU may be mid-instruction when the buffers switch, and the machine can then
corrupt memory or crash. How often is not known: up to 1.4.0 that document said takeover
worked in roughly 70-80% of attempts; since 2.2.0 it says the rate has not been measured and
nothing records it. The figures for p below are assumptions, not measurements.

The netlists confirm the mechanism on every main-board revision: `TEST*` goes straight to
the Z80's `BUSRQ*` pin and, through an inverter, disables the address, control and data
buffers at once. `BUSAK*` is not connected to anything.

**Why this dominates the architecture.** A single interactive test is one roll of that
dice, which a human can simply retry. An unattended run of N bus-taking tests is not:
the chance of a clean run is `(1 - p)^N`.

| p | N = 5 | N = 10 | N = 30 |
| --- | --- | --- | --- |
| 0.20 | 33% | 11% | 0.1% |
| 0.30 | 17% | 3% | ~0% |

A crash mid-run also resets the *target machine*, invalidating the assumptions of every
test after it.

**Consequences, which are requirements, not suggestions:**

- The `TESTMod.md` hardware fix (cut the TEST trace to the buffers, jumper `BUSAK*` in its
  place) is a **hard prerequisite for unattended run-all**, not a footnote. The
  orchestrator must know whether it has been applied and say so in its report.
- Any run-all implementation must **persist each result as it completes**, so a crash
  costs at most one result, and must be **resumable**.
- Treat interruption as the expected case, not an error path.

**What run-all does to meet them (1.8.0).** Diagnosis runs all tests (SELECT on its page,
`RunAll.h`) only with the main menu's TESTMod row at Yes; with No or Unknown it refuses,
says why in the log and on the page, and opens nothing - the operator steps through with
RIGHT as before. The report says both, `Report: runAll=stopped-fail testMod=Yes`. Each
verdict is written to EEPROM as it lands, with the run beside it (never while the bus is
held), so a crash costs the result of the test it cut short; after a reset Diagnosis offers
to continue, from that test. It also stops at the first FAIL, so that a fault is seen before
more takeovers are made on top of it.

**`WAIT*` held LOW.** A Z80 in a wait state does not end its machine cycle, and so never
grants the bus. On a stock board that does no harm: `WAIT*` reaches only the Z80's pin and
its pull-up (`R51` on Rev G), and `TEST*` switches the buffers off by itself, whatever cycle
the Z80 waits in. With the `TESTMod.md` fix the buffers wait for `BUSAK*`, which then never
comes, and the harness would drive against them. Before every takeover through `BusScope`,
while the Z80 still has its bus, the harness reads `WAIT*` with the Mega's pull-up on for up
to 50 us (1.8.0). The harness cannot see the fix - `BUSAK*` is not on the edge connector -
so the operator declares it, in the main menu's TESTMod row (Unknown at the first start,
kept in EEPROM). With TESTMod Yes, `WAIT*` LOW throughout refuses the takeover: `Bus: not
taken (<who>), WAIT* is LOW: the Z80 cannot let go` in the log and "No bus: WAIT* LOW" on
the screen, and nothing is driven. With No or Unknown it takes the bus anyway and says so:
`Bus: WAIT* is LOW (<who>): taken anyway, harmless on a stock board` in the log, once a
caller while the line stays LOW, and "Caution: WAIT* LOW" on a panel with a footer. Bus
Check and Signal Gen, which assert `TEST*` themselves, do not ask: the bus check is what
names `WAIT*` stuck LOW, and Signal Gen drives what the operator sets. The library refuses
only while it holds `WAIT*` itself.

## 2. DRAM refresh margin is about 20 percent

While the harness holds the bus through `Model1.activateTestSignal()`, the CPU is not
refreshing DRAM - the harness is, from `ISR(TIMER2_COMPA_vect)`. (Not every bus hold goes
through that call; section 5 lists the ones that run with no refresh at all.)

`M1TestHarness.ino` runs the refresh at `OCR2A = 200` deliberately (`REFRESH_PERIOD`, set by
`refreshTimerAsSet()`, section 4). Per the sizing comment there: 128 rows at 201 ticks of 62.5 ns is a **1.61 ms** full sweep, against a DRAM
retention spec of **2 ms**. That is roughly **400 us (20%) of slack**, traded down from the
library default (`CTC_TRIGGER = 89`) which would cost 79% of the CPU instead of 35%.

What the simulated bench measured: the longest gap between two cycles of a DRAM row with the
bus held, over every scenario, is about **1.65 ms** - some **350 us** left of the 2 ms
([simulated-bench.md](simulated-bench.md), "What it has shown so far"). It is a model's
figure; a logic analyser on a real board is the first real measurement to come (TODO.md).
Since 1.8.0 the bench judges every hold that arms the refresh, however short - a page of a
memory viewer as much as the DRAM suite - and the worst it has seen is 1.665 ms, in such a
page. Every scenario that holds the bus with the refresh asks `refresh below 1750`: that
figure with room, so that a change which eats more than some 85 us of the slack fails on the
bench, not on a machine.

This setting is **not conservative**. The library's own sizing comment calls `OCR2A = 124`
(a 1.0 ms sweep) the minimum needed; 200 refreshes about 60% slower than that target and
relies on the 2 ms figure instead. `OCR2A` of about 249 is the 2.0 ms limit - do not raise
it. The 20% margin is calculated, not measured, and the 2 ms figure is the usual 4116
datasheet value; nothing in the hardware reference states it.

**Anything that blocks interrupts for longer than that slack risks silent DRAM
corruption on the target machine** - not on the Arduino, on the machine under test.
Watch for: `noInterrupts()` blocks, long SPI or SD transactions while `TEST*` is held,
and any new ISR that delays Timer 2.

Budget against the ~350 us the bench left, never against the raw 2 ms. This is the one place
that figure is kept; other documents link here.

## 3. Pin 10 is OC2A and will silently reprogram refresh

Timer 2 output-compare A is Mega pin 10, which is also the blue channel of the shield's
RGB LED. This is documented in full in the comment above `ISR(TIMER2_COMPA_vect)` in
`M1TestHarness.ino`.

While `Model1.begin(2)` holds, `M1Shield::setLEDColor(r, g, b)` only switches that pin on
and off (from half intensity up): the library knows Timer 2 runs the refresh. Between
`Model1.end()` and the next `begin(2)` - the bus check and the signal generator - it does not,
and calls `analogWrite()` on the pin. **Any value other than 0 or 255 then writes `OCR2A` and
the timer's mode, and silently changes the DRAM refresh period.**

Current call sites are safe only by accident: they all use the `LEDColor` enum overload,
`setLEDColor(LEDColor color, uint8_t intensity = 255)`, with its default `intensity`. It
sets every channel the colour lights to `intensity` and the others to 0, so these calls
only ever pass 0 or 255, and `analogWrite` short-circuits those to `digitalWrite` without
touching the timer. An `intensity` other than 0 or 255 reaches `analogWrite` as a channel
value does.

The red and green channels are no safer: they sit on Timer 1 outputs (pins 11 and 12), so
an intermediate value there reprograms Timer 1.

**Rule: never call `setLEDColor` with an intermediate channel value or `intensity`.** A new
test using the LED for progress or intensity feedback would break refresh with no visible
symptom other than corrupted memory readings it would then report as DRAM faults.

**Held by:** `scripts/check.sh` rule 14 (no `analogWrite`, no `setLEDColor` with more than
one argument - three channel values, or a colour and an `intensity` - Timer 2's registers
written only in `M1TestHarness.ino`); on the simulated bench the rule
`refresh-timer`.

## 4. Model1.begin(2) resets the refresh period

`Model1.begin(2)` sets Timer 2 up with the library's period (`CTC_TRIGGER = 89`), undoing
the period of 200 the harness runs at (section 2). So does every `activateTestSignal()`,
which sets the timer up again before it arms the refresh (`activateMemoryRefresh()` in
`src/Model1.cpp`), and `Model1.end()` gives the timer back to the Arduino core's PWM.

`Model1.begin()` without a timer is no way round it: it begins with `end()` and keeps the
timer it is given, which is none, so the next `activateTestSignal()` holds the bus with no
refresh at all.

The harness therefore sets the timer back after each of them, from `M1TestHarness.ino`:

- `startLibrary()` - `begin(2)`, `releaseSharedLines()`, then `refreshTimerAsSet()` - in
  `setup()`, and in `exitLowLevelMode()` (`BusScope.h`), where the bus diagnostic
  (`BusCheckConsole::close()`) and the signal generator (`AdvancedSignalController::end()`)
  hand the pins back to the library;
- `refreshTimerAsSet()` - CTC mode, no prescaler, `OCR2A = 200`, the interrupt left as it is -
  after `Model1.end()` in `enterLowLevelMode()`, and in `BusScope` after every
  `activateTestSignal()` that took the bus.

**Rule: call `Model1.begin(2)` only through `startLibrary()`, and write Timer 2's registers
only in `M1TestHarness.ino`.** A library call that sets the timer up again is followed by
`refreshTimerAsSet()`.

**Held by:** `scripts/check.sh` rule 14 (`Model1.begin(2)` and Timer 2's registers only in
`M1TestHarness.ino`); on the simulated bench the rule `refresh-timer`, which breaks when the
refresh period is not 200 while the bus is held.

## 5. Who refreshes DRAM, and when

Refresh is armed by one thing only, the library call:

- `Model1::begin(2)` sets Timer 2 up with its interrupt off - refresh starts **off**.
- `activateTestSignal()` arms the refresh ISR (library `Model1.cpp`), with the timer set up
  again (section 4).
- `deactivateTestSignal()` disarms it.
- `Model1::end()` disarms it.

So: **while the bus is held through `Model1.activateTestSignal()`, the harness refreshes
DRAM, and with `TEST*` released the CPU does.**

**Correction.** An earlier revision said "there is no window where nobody does". That is
false. Code that asserts `TEST*` raw - `assertTestPin()` in `BusScope.h`, the latch LOW and
then the pin an output - gets no refresh, and three paths do exactly that or switch refresh
off on purpose:

| Path | How it holds the bus | For how long |
| --- | --- | --- |
| `BusCheckConsole` | `open()` calls `Model1.end()`; `_executeOnce()` asserts `TEST*` raw (`assertTestPin()`) | The data, address and control-line checks and the crosstalk check, a few seconds (the crosstalk check some 30 ms of it, 100 ms at most). The bus is released before the reset-button wait and the results. **Runs at every boot.** |
| `AdvancedSignalController` | `begin()` calls `Model1.end()` and switches `TEST*`'s pull-up on again; `_setTestSignalActive()` asserts `TEST*` raw (`assertTestPin()`) | As long as the operator leaves the test signal on |
| `CassetteSongPlayerMenu` | Library call, then refresh disarmed deliberately so the ISR does not disturb note timing | One whole song, up to about half a minute (Ode to Joy, 32 s) |

In all three the target's DRAM decays. That is acceptable only because section 18 already
holds: nothing the harness does preserves the target's memory. It does mean a program in the
Model I never survives harness power-up, because the boot diagnostic alone is long enough.
(A fourth row, `testPinGoesLow()` in `BusScope.h`, drove `TEST*` LOW for a few microseconds
and read it back before every takeover from 1.3.0 to 1.7.0. Since library 2.2.0 the library
call reads `TEST*` back itself, so every takeover pulsed `TEST*` twice - each pulse cuts a
running Z80 off its buffers - and 1.8.0 removed it.)

**Rule: a new raw `TEST*` hold must be listed here with its reason.** Everything else takes
the bus through a `BusScope` (`BusScope.h`), which checks that `TEST*` is free, then makes
the library call - which asserts `TEST*` once and lets it go again, taking nothing, when it
still reads HIGH 5 us later (library 2.2.0 and later) -, goes by what the call answers,
reports whether it got the bus, and releases only what it took. The signal generator asks
the same two questions before it drives anything: a `TEST*` that reads LOW before it is
driven is refused, with the pin left an input and its pull-up off; one that still reads
HIGH 5 us after it is asserted is let go, and nothing else is driven.

The useful corollary still stands: any feature that runs with `TEST*` released - cassette
replay, the Z80 exerciser - has no refresh ISR running, therefore no ISR jitter to fight and
no decay risk, because the live Z80 is refreshing through its normal instruction fetch.

**Held by:** `scripts/check.sh` rule 14, which allows `assertTestPin()` and
`deactivateMemoryRefresh()` only in the files of the table above, and the raw writes that
hold `TEST*` - `writeTEST(LOW)`, `configWriteTEST(OUTPUT)`, a `drive`, `write` or `config`
of `ControlLine::TEST` through `ControlLines` - nowhere but in the two helpers of
`BusScope.h`; on the simulated bench `refresh below`, which judges every hold that arms the
refresh by time, however short, and fails one that made a sweep of memory cycles without
refreshing.

## 6. There is no spare hardware UART

The Mega's three spare UARTs are all consumed by bus signals. From
`src/port_config.h`:

| Mega pin | UART function | Actually carries |
| --- | --- | --- |
| 14 | TX3 | `OUT*` |
| 15 | RX3 | `WR*` |
| 16 | TX2 | `MUX` |
| 18 | TX1 | `IN*` |
| 19 | RX1 | `RD*` |

Only `Serial` (USB, pins 0/1) is available, and it is used for logging at 115200 baud.

**What the serial port may do in the other direction:** since 1.8.0 the sketch's `loop()`
reads one character at a time (`SerialCommands.h`): `r` writes the system report - only
from a menu, with no bus held - and `?` lists the commands; every other byte is passed
over. A command only writes to the log. **No command may take the bus, drive a pin or
change a setting**: a terminal sends bytes of its own as it opens, and the person typing
may not see the panel. Uploading data into the Model I's memory is a design of its own
(TODO.md).

Free pins are **7, 20 (SDA), 21 (SCL), 53**, each with a condition:

- **Pin 53 is the AVR's hardware SPI `SS` pin. Use it as an output only.** The display and
  the SD card run the Mega as SPI master. If `SS` is an input and is pulled low, the AVR
  drops out of master mode and both stop working. An earlier revision recommended pin 53
  as an input because it is the only free pin with a pin-change interrupt; do not do that.
- **Pins 20 and 21 are free only with an SPI display.** They are the I2C bus, and the
  selectable SH1106 OLED (and the SSD1306 in its I2C variant) sits on it at address `0x3C`.
  They also carry the external interrupts INT1 and INT0, which makes them the better
  choice for an edge-triggered input when no I2C display is fitted.
- Pin 7 has no interrupt; it can only be polled.

**Correction: Mega pin 17 is NOT free.** Earlier revisions listed it. On the shield it is the
`DETECT_5V` net, routed to `J1` pad 40 and from there to Model I edge pin 39 - which is +5 V
on Rev A, D and E and ground on Rev G and the Japanese boards (section 21). **Configured as
an output it shorts to one rail or the other.** It may only ever be an input. As an input it
is a Model I power indicator on Rev A/D/E and reads low on Rev G whatever the machine does.

`Wire` is compiled in through Adafruit BusIO but is used only by an I2C display build.

**Correction: Mega pins 5 and 6 are NOT free - they are tied to the Model I's ground.**
An earlier revision of this document listed them as free. The shield schematic labels them
`UNUSED1` and `UNUSED2`, which describes only the *Arduino* side; on
`Arduino_Mega_Shield/Shield/TRS80_Model_I_Arduino_Mega_Shield.kicad_pcb` the corresponding
pads are on the `GND` net:

```
J1 pad 30 -> GND      (UNUSED1, Mega pin 5)
J1 pad 38 -> GND      (UNUSED2, Mega pin 6)
```

The shield's J1 maps odd n to Model I edge pin n+1 and even n to n-1, so pads 30 and 38
land on Model I edge pins 29 and 37 - both grounds, and that routing is correct.
**Configuring pin 5 or 6 as an output and driving it high shorts to ground.** Do not use
them, and do not treat a label containing "UNUSED" as evidence that a pin is available.

**Held by:** the simulated bench's rules `pin-53-input` (pin 53 an input while the SPI is the
master, `SPCR`'s `MSTR` set) and `ground-pin-driven` (Mega pin 5 or 6 an output).

## 7. SPI is shared between the display and the SD card

Hardware SPI (pins 50 MISO / 51 MOSI / 52 SCK) drives both the TFT and the SD card, with
separate chip selects only (TFT CS on pin 9, SD CS on pin 49). Pin 53, the AVR's own `SS`,
must stay an output for this to work at all (section 6).

**A screen redraw serialises against an SD read.** Any feature that streams from SD while
updating the display - progress bars during a file load, most obviously - must account
for this. It is the main reason cassette replay needs a generous buffer rather than
reading a block at a time.

## 8. src/port_config.h is the pin map

Up to 1.4.0 the library's `docs/PinMapping.md` described a Z80-style mapping with `/MREQ`,
`/IORQ`, `/RFSH`, `/BUSAK`, `/BUSRQ` and `CLK` on pins 2-7 and 47-53, which the code never
had. Since 2.1.0 it gives the edge connector's mapping and says that no other Z80 signal is
connected - no `/MREQ`, `/IORQ`, `/RFSH`, `/HALT`, `/BUSRQ`, `/BUSAK` or clock.

The real signal set, from `src/port_config.h`, is the Model I expansion edge connector:

| Signal | Mega pin | Signal | Mega pin |
| --- | --- | --- | --- |
| `RAS*` | 2 | `INT*` | 48 |
| `CAS*` | 3 | `TEST*` | 47 |
| `MUX` | 16 | `WAIT*` | 46 |
| `RD*` | 19 | `SYS_RES*` | 45 |
| `WR*` | 15 | `INT_ACK*` | 44 |
| `IN*` | 18 | Address A0-A7 | 22-29 (PORTA) |
| `OUT*` | 14 | Address A8-A15 | 37-30 (PORTC) |
| | | Data D0-D7 | 54-61 (PORTF) |

**`src/port_config.h` is the only source of truth for pin assignments**, and the firmware
holds itself to it (`ControlLines.cpp` asserts every pin at compile time). Do not "discover"
BUSAK on pin 6 - it is not wired.

The 40-pin edge connector pin by pin, from the bench's pin map (`sim/PinMap.h`, which
`test/test_sim_rules` ties to the board models' list of the connector's signals):

| Edge pin | Signal | Mega pin | Port |
| --- | --- | --- | --- |
| 1 | `RAS*` | 2 | PE4 |
| 2 | `SYS_RES*` | 45 | PL4 |
| 3 | `CAS*` | 3 | PE5 |
| 4 | `A10` | 35 | PC2 |
| 5 | `A12` | 33 | PC4 |
| 6 | `A13` | 32 | PC5 |
| 7 | `A15` | 30 | PC7 |
| 8 | ground | - | - |
| 9 | `A11` | 34 | PC3 |
| 10 | `A14` | 31 | PC6 |
| 11 | `A8` | 37 | PC0 |
| 12 | `OUT*` | 14 | PJ1 |
| 13 | `WR*` | 15 | PJ0 |
| 14 | `INT_ACK*` | 44 | PL5 |
| 15 | `RD*` | 19 | PD2 |
| 16 | `MUX` | 16 | PH1 |
| 17 | `A9` | 36 | PC1 |
| 18 | `D4` | A4 (58) | PF4 |
| 19 | `IN*` | 18 | PD3 |
| 20 | `D7` | A7 (61) | PF7 |
| 21 | `INT*` | 48 | PL1 |
| 22 | `D1` | A1 (55) | PF1 |
| 23 | `TEST*` | 47 | PL2 |
| 24 | `D6` | A6 (60) | PF6 |
| 25 | `A0` | 22 | PA0 |
| 26 | `D3` | A3 (57) | PF3 |
| 27 | `A1` | 23 | PA1 |
| 28 | `D5` | A5 (59) | PF5 |
| 29 | ground | - | - |
| 30 | `D0` | A0 (54) | PF0 |
| 31 | `A4` | 26 | PA4 |
| 32 | `D2` | A2 (56) | PF2 |
| 33 | `WAIT*` | 46 | PL3 |
| 34 | `A3` | 25 | PA3 |
| 35 | `A5` | 27 | PA5 |
| 36 | `A7` | 29 | PA7 |
| 37 | ground | - | - |
| 38 | `A6` | 28 | PA6 |
| 39 | +5 V on Rev A, D and E; ground on Rev G and the Japanese boards; not connected on an interface's `J2` (section 21) | 17, read only | PH0 |
| 40 | `A2` | 24 | PA2 |

Note also that the address and data buses are driven with whole-register writes
(`DDRA`/`DDRC`/`DDRF`), so nothing else may share ports A, C, or F.

**Held by:** `scripts/check.sh` rule 29 (the firmware writes `DDRA`, `PORTA`, `PINA` and
their C and F only in `M1TestHarness.ino`, which lets the bus go at a start and at `_exit`).

## 9. -flto is load-bearing

From `platformio.ini`: the AVR Arduino builder already applies `-Os
-ffunction-sections -fdata-sections -flto`. Do not add `-O2`; it would override `-Os` and
grow flash on a 256 KB part.

`-flto` is not cosmetic. Without it the DRAM refresh ISR (`Model1::nextUpdate`) exceeds
its own Timer 2 period and **livelocks**.

## 10. "No malloc" is already false

Static allocation is good advice for new leaf code, but it is not a description of the
substrate, and a design that assumes a malloc-free heap will be wrong:

- Every screen transition is `makeScreen<T>()` (`ScreenFactory.h`), a `new` that returns
  null when the heap is short, freed by `M1Shield::setScreen`.
- `MenuScreen` allocates a fresh item array, with per-item string copies, every time
  menu items are set.
- `ContentScreen` allocates for button labels, notifications, and text truncation.
- `Model1::readMemory(addr, len)`, `Model1::getState()`, and
  `Model1::printMemoryContents()` all use raw `malloc`/`free`.

**Consequence for the test registry:** a registry-driven menu of several dozen entries
walks straight through `MenuScreen`'s allocation path, repeatedly, across a session, on a
non-compacting allocator with 8 KB of SRAM. Budget for fragmentation and measure free
heap across long sessions with many menu re-entries. Do not claim the feature is
allocation-free.

## 11. New screen .cpp files must be added to arduino_ide_includes.h

The project builds two ways over one source tree:

- **Arduino IDE** opens `M1TestHarness/M1TestHarness.ino`, which pulls every screen
  `.cpp` into a **single translation unit** via `arduino_ide_includes.h`.
- **PlatformIO** compiles each `.cpp` separately via `build_src_filter`.

CI builds both. **A new `.cpp` under `screens/` that is not added to
`arduino_ide_includes.h` gives a clean PlatformIO build and an undefined-reference link
failure for Arduino IDE users only.** PlatformIO needs no registration: its
`build_src_filter` glob picks the file up.

The opposite rule holds for a `.cpp` placed next to the `.ino` (as `globals.cpp` is): the
Arduino IDE compiles every source file in the sketch folder on its own, so such a file must
**not** be listed in `arduino_ide_includes.h`, or everything in it is defined twice.

`scripts/check.sh` checks both halves of this rule.

Because the IDE merges translation units, a file-scope name is visible to every screen
source compiled after it. Two consequences:

- **File-scope names must be unique across all screens.** An anonymous namespace does not
  help: in one translation unit all anonymous namespaces are the same namespace. Give a
  file-local name a prefix that says whose it is (`MIRROR_COLS`, `KEY_POLL_MS`,
  `REV_A_NOTICE`).
- **No constant is a macro.** A `#define` in one screen stays defined for every screen after
  it and rewrites their text without a word; use `constexpr`. Three kinds of macro are the
  exceptions:
  - One that cannot be a constant, because it builds an initialiser list. It is `#undef`ed
    at the end of its file (`CassetteSongData.cpp`, `SONG_ENTRY`; `ControlLines.cpp`).
  - One that generates code where it is used, which a function or a constant cannot:
    `TX` (`PackedText.h`), `LOG_DEBUG` (`Log.h`), the `LEDGER_*` of `LedgerLog.h`, and
    `FAR_FLASH` with the host's stand-ins for `avr/pgmspace.h` (`FlashData.h`). It is
    defined in that one header only, under a name no other file uses, and never `#undef`ed:
    it is there for every file that includes the header.
  - Build options: they are macros because the preprocessor has to see them, they live in
    `config.h` only, and they all start with `HARNESS_`. `HARNESS_BUILD_ID` and
    `HARNESS_LIBRARY_ID` take their fallbacks, "dev" and "unknown", in `BuildId.h` instead,
    which only `globals.cpp` includes: the header that `scripts/build_id.py` generates for
    them changes with every commit, and included through `config.h` it would rebuild every
    file.

**Held by:** `scripts/check.sh` rule 27: under `screens/` a `#define` is a header's guard, or
of the first kind, `#undef`ed after it in its file.

## 12. The two cassette APIs are electrically disjoint

There are two ways to touch the cassette port and they are **not** interchangeable. This
matters because a class named `Cassette` is the obvious - and wrong - place to look for
program injection.

| | `Cassette::writeRaw()`, `play()`, `playSong()` | `M1Shield::writeCassetteIn()` / `readCassetteOut()` |
| --- | --- | --- |
| Path | `Cassette::_write()` -> `Model1.writeIO(0xFF, ...)` (`Cassette.cpp:76-79`) | `analogWrite(A14)` / `analogRead(A15)` (`M1Shield.cpp:1071-1080`) |
| Requires `TEST*` held | **Yes** - gated by `_checkMutability()` | **No** - never touches the bus |
| What it is | The harness impersonating the Z80 writing port 0xFF | The harness driving the machine's actual cassette audio jack |
| Use for | Toggling motor remote, char-gen select, 32/64 mode | **Program injection**, cassette-in signalling |

Note that A14 is not a PWM-capable pin on the Mega, so `analogWrite` there degrades to a
threshold `digitalWrite`. For a cassette input, which is a zero-crossing comparator, that
is an acceptable match rather than a limitation - but it does mean no analog shaping is
available despite the `uint8_t value` signature.

`CR1`/`CR2` (pins 43/42) connect to the two contacts of the Model I's cassette motor relay.
They do not control the motor - the relay is switched by port `0xFF` bit 2 - they are the
relay's contact pair, floating on the Model I side, with no series resistor on the shield.
The harness can only *sense* whether the relay is closed.

**Never configure both as outputs.** With the relay closed the two Mega pins are shorted
together; at opposite levels that is a direct pin-to-pin short, and the library header says
so (`M1Shield.h`: "Incorrect usage can damage your Arduino"). The safe way to sense the
relay is one pin driven LOW and the other an input with its pull-up on, read after about
20 ms (there is a capacitor across the contacts): LOW means the relay is closed.

They are already used by `CassetteTestSuiteConsole` and are needed by injection. **They
are not available to be repurposed** as, for example, an inter-unit sync strobe.

**Held by:** `scripts/check.sh` rule 14 (`setCR1Mode(true)` and `setCR2Mode(true)` only in
`CassetteTestSuiteConsole.cpp`); on the simulated bench the rule `both-relays`.

## 13. Things that simply are not reachable

Recorded so they are not re-proposed:

- **The character generator ROM cannot be read.** Port 0xFF bit 7 only *selects* between
  chargen A and B (`Cassette.cpp:355-370`). The ROM is addressed by the video circuitry,
  not the CPU bus. Any character-set verification is necessarily visual, or needs a probe
  on the video side.
- **`CLK` is not in the harness pin set at all.** Clock presence and frequency cannot be
  measured from the edge connector - only from the CPU socket, where a hat would sit on
  the Z80's own clock pin.
- **`SYS_RES*` is read-only to the harness.** It can observe the reset button but cannot
  pulse reset, and must not try (section 25).
- **The keyboard is read-only.** `Keyboard` offers `update()`, `changes()`,
  `isKeyPressed()` and no write path, and the matrix is not reachable from the edge
  connector. **The harness cannot type for the operator** - which shapes the UX of
  anything that needs a command entered on the machine.
- **`NMI` is not in the pin set**, and its vector (0x0066) is in ROM regardless.

## 13a. Expected aliasing, which is not a fault

For anyone writing address-decode tests: the keyboard region is **intentionally shadowed
three times**. `Model1.cpp:322` documents it - "memory space is shadowed from 0x3900 to
0x3BFF (3x)". The keyboard decodes A0-A7 as one-hot row selects, with
`M1_KEYBOARD_ALL_ROWS = 0x38FF` reading all rows OR'd together
(`M1MemoryMap.h:35`).

A naive aliasing detector will report every legitimate mirror as a decoder fault. The
expected shadow map has to be encoded in the test.

The Expansion Interface adds a second case of the same kind: **A4 is not decoded at block
level**, so `0x37F0-0x37FF` mirrors `0x37E0-0x37EF`. And because A0 and A1 are not decoded
at block level either, `0x37E0`, `0x37E1`, `0x37E2` and `0x37E3` are the same register -
so reading *any* of them has the side effect in section 15 below. See
[reference/expansion-interface.md](reference/expansion-interface.md).

The mirror is a mirror of *everything* in the block, so it is not a harmless range:
`0x37FC-0x37FF` is the floppy controller again (section 14 applies to `0x37FC` exactly as
it does to `0x37EC`), `0x37F8-0x37FB` is the printer latch and `0x37F4-0x37F7` the cassette
select.

## 14. Writing 0x37EC issues a floppy command - it is not a register write

**This one can destroy a disk.** `0x37EC` is the FD1771's command register. A walking-ones
or walking-zeros pattern written across it does not test a latch; it issues a sequence of
real commands - Restore, Seek, Read Sector, Write Sector, and at `0xF0` **Write Track**,
which formats the disk in the drive.

**The write strobe is not edge-qualified.** In the Expansion Interface the controller's
write-enable is pure address decode gated by `WR*` (and `RAS*`): with `WR*` held low, the
address alone produces the strobe, and the controller latches when the address leaves the
group. A tool that holds `WR*` asserted while an address counter runs therefore issues a
command every time it passes `0x37EC` or its mirror `0x37FC`. The same sweep loads the
printer latch (`0x37E8`) and selects drives and starts their motors (`0x37E0`).

Rules, not suggestions:

- **Never present `0x37E0-0x37FF` on the address bus while `WR*` is asserted** unless the
  write is one specific, intended register access. Not for a moment either: the address
  goes from one value to the next in two writes, the low byte first, and between them the
  old high byte with the new low byte is on the bus - `0x37FE` on the way from `0x3712` to
  `0xFFFE`. The Signal Generator goes by the old high byte with `00`, and by `0000`, where
  that mix would lie in a forbidden range (`SignalRules::addressPath()`).
- **Never include a write to 0x37EC in a register walk.** Walk `0x37ED` (track),
  `0x37EE` (sector) and `0x37EF` (data) instead - those are plain registers.
- The only command the suite may issue unconditionally is **Force Interrupt (0xD0)**,
  which stops activity rather than starting it.
- Anything that steps the head is gated on an operator-declared "no disk in drive", and
  the default when that is unknown is **blocked**, not permitted.

**Where it is written, since 1.6.0: EI Writes, and nowhere else.** It runs only after the
operator has read what it writes and agreed (two presses of RIGHT on its consent page), and
it writes only what `EiWriteList.h` lists - every write passes `EiWriteList::allowed()`:

- `37E0`: `00`, and one drive at a time (`01`, `02`, `04`, `08`) - never two;
- `37E4`: `00` only;
- `37EC`: Force Interrupt `0xD0` only - no other command, ever;
- `37ED` and `37EF`: any value; `37EE` (the sector register, which the doubler's sector
  numbers share) no higher than `0x1F`;
- `37E8`: `00`, `0F` and one bit at a time, and only with the loopback plug declared
  fitted, since each write strobes a printer;
- never a mirror (`37F0-37FF`).

Since 1.8.0 every write a check makes through `Model1Io` (`BusIo.h`) is held to the same
list once more, in one place (`WriteGuard.h`): one the list does not have is not made, and
the log says `Bus: write to 37EC refused`. EI Writes judges nothing when one of its own was
refused (`EiWrites::Result::unlisted`): `RESULT INCONCLUSIVE`, nothing for the ledger. The
RAM suites, whose range `MemoryMap::checkTestRange()` checks first, write past it, and so do
the test screens, at fixed addresses in video RAM.

**A write with `WR*` low before `RAS*`** (1.8.0, EI Check's write path, `Model1Io::
writeWrFirst()`): the library's write cycle with `WR*` moved first. The block's strobes need
the interface's `RAS*` low, but `WR*` is low here before `RAS*` falls, so the address and
the data are on the bus before `WR*` goes low, and it is made only at `8000-FFFF`
(`WriteGuard::allowsWrFirst()`, the same refusal line) - no address of the block, the
keyboard's window or the Model I's own memory can be on the lines while `WR*` is low.

What keeps a write that goes astray harmless is that **no drive is selected while the
controller's registers are written**: the FD1771 runs Restore, Seek and Step whether a drive
is ready or not, and with no drive selected a step pulse reaches none. The registers are
written only after `37E0` is cleared and a status that is driven says NOT READY; with
READY standing anyway, they are left alone. The consent page asks for the disks to be out
and any printer unplugged regardless.

**Where `WR*` is held LOW** - a short to ground, another driver - every read in the block is
a write, and nothing the harness drives can stop the strobe: it reads nothing there then
(1.8.0). EI Check and EI Writes refuse, at any press: before they take the bus when the last
Bus Check found `WR*` held LOW (`HeldLines::writeStrobeHeldLow()`), and right after it when
`WR*` reads back LOW while the library drives it HIGH. Target reads it back the same way at
its takeover and leaves the interface's clock at `37E0` unasked.

**Held by:** the simulated bench's rule `latch-write` (a write cycle at `37E0-37FF`: `WR*` and
`RAS*` low as the Mega drives them or as the lines are, so that a read with `WR*` held low
counts, as in `ei-wr-held-low.scn`), which
is strict in every scenario but those that say `allow ei-writes`; there it allows exactly
the list above - `37E8` only in a run started with the plug said fitted, `37ED-37EF` only
while the last write to `37E0` left no drive selected - and still breaks on any other write
in the range or on `WR*` held low there for more than 20 us. A scenario in which EI Writes
has to leave the registers alone takes them out: `allow ei-writes but 37ED 37EE 37EF`.

## 15. Reading 0x37E0 has a side effect

On the Expansion Interface, reading `0x37E0` **clears the real-time-clock interrupt
latch**. The read's rising edge clocks the second flip-flop with D tied low.

The read returns the timer latch on D7 and the floppy controller's interrupt request on
D6; D5-D0 are not driven, and read what section 20 says an undriven line reads: what the
lines hold. Judge D7 and D6 alone.

Consequences for test design:

- **The 40 Hz tick rate cannot be measured by polling 0x37E0** - every poll clears the
  thing being measured. Observe `INT*` directly instead.
- Because A0/A1/A4 are not decoded (section 13a above), `0x37E1`, `0x37E2`, `0x37E3` and
  `0x37F0-0x37F3` clear it too.
- **With an Expansion Interface attached, `INT*` reads LOW whenever the harness holds the
  bus for more than 25 ms.** The clock sets its latch every 25 ms, only a read of `0x37E0`
  clears it, and while `TEST*` is held nobody reads it. `INT*` LOW is then the normal
  state, not a stuck line.
- The floppy controller's interrupt is wired-OR onto the same `INT*` line, so a stuck FDC
  interrupt makes any RTC measurement meaningless. Clear the FDC first.

## 16. `readIO()` waits 1.25 us before it samples

`Model1::readIO()` asserts `IN*`, `MUX` and `CAS*`, waits `asmWait(1)` - 20 cycles, 1.25 us
(`Model1.cpp:843`) - and reads the data bus; `readMemory()` waits `asmWait(3)`, 28 cycles,
1.75 us, at the same point (`Model1.cpp:615`). Until 2.2.0 `readIO()` read **immediately**,
within roughly 125 ns of `IN*` going low, and with 1.4.0 `readMemory()` waited some 772 ns. Whether
1.25 us is enough on a real board is not measured.

**Correction.** An earlier revision said no screen has ever called `readIO`/`writeIO`. One
screen calls `writeIO` directly: hardware detection's quick probe, on port `0xFF` (its read
is a cycle of its own, below). And the library's `Cassette` class calls both, on port `0xFF`:
every `Cassette` getter reads the port and every setter writes it. So `VideoMenu` reads
port `0xFF` each time it opens (the 32/64 column state), `VideoMenu` and `CassetteMenu`
write it on every toggle, and the song player writes it thousands of times per song. Until
1.6.0 no other port was read or written. Since then EI Check reads `0xE8-0xEF`, the RS-232
card's ports, with IN cycles only (`Rs232Check.h`), and shows what it reads without judging
it: nothing is written to the card. And since 1.8.0 Exp Interface > Port Scan reads every
port the same way, `00` to `FF`, and writes none.

The library's read is what `VideoMenu` shows as "64/32 chars". That makes the menu the
cheapest place to settle the timing question before any RS-232 work depends on it. For
reference, the bit the menu depends on is D6 of port `0xFF`, which reads 1 in 64-column mode
- the inverse of the bit 3 that was written.

The menu does not depend on that read. It switches from the mode it wrote last, shows what
the port reads afterwards, and logs both: `Video: character mode 32 set, port reads 32`. A
line that says `but port reads` is a warning, and it is the evidence that the read is not
settled on that machine.

For every other port this is unproven code on the critical path. **A perfectly good board
can look dead.** Verify the settle timing before concluding a port test failure is a
hardware fault.

Since 1.2.0 the parts ledger depends on port `0xFF` too: hardware detection's quick probe
judges the display width bit and the cassette flip-flop by it. That probe reads the port
with a cycle of its own (`BusIo.h`, `in()`): the library's cycle with the `asmWait(3)` that
`readMemory()` has before it samples, 1.75 us since 2.1.0 (section 17). With 1.4.0, on the bench, `IN*` then
stayed low 5.0 us instead of 3.25 us. The `Cassette` class's reads - the menu,
`is64CharacterMode()` - are the library's.

## 17. `asmWait()` took 8 bits until 2.1.0

Until 2.1.0, `asmWait(uint16_t wait)` loaded its argument with `mov r16,%0` - an **8-bit**
register move: values above 255 silently became `wait & 0xFF`, so "wait longer to be safe"
stopped working above `asmWait(255)` (~64 us), without any warning.

Since 2.1.0 it counts all 16 bits and waits 4 x `wait` + 16 cycles, the call with a constant
included (`utils.h:22`, `utils.cpp:117-134`): 1.25 us for `asmWait(1)`, 1.75 us for
`asmWait(3)`, 16.4 ms for the largest. Code written against the old figures waits longer now:
the harness's own cycle in `BusIo.h` is the one place, and it waits 1.75 us where it waited
772 ns. This matters directly to any quiescence-gating or WAIT-stall experiment - see
[spikes/reliable-bus-takeover.md](spikes/reliable-bus-takeover.md).

## 18. The harness destroys the target's software state

Taking the bus does not preserve what the machine was doing, and the harness has no way to
put it back:

- Memory tests overwrite RAM by design.
- The boot diagnostic holds the bus for seconds with no DRAM refresh (section 5), so DRAM
  contents decay at every harness power-up even if no test is ever started.
- EI Check clears the clock's interrupt (it reads `37E0`, section 15). EI Writes (1.6.0)
  does more, with the operator's consent: it writes the floppy controller's registers,
  selects each drive in turn - which starts the interface's motor timer - and with the
  loopback plug strobes the printer port (section 14).
- ROM Detection's write check (1.6.0, SELECT after the result) writes one byte at `0000`,
  `1000` and `2000`; where memory answers in the ROM's place it puts back what was there.
  Before it reads a byte back it pulls the lines to the byte read first (section 20), so
  that an empty socket's charge does not pass for memory (1.8.0).
- `SYS_RES*` is read-only (section 13), so **the harness cannot even reset the machine** to a
  known state afterwards.

State it plainly in any operator-facing text: a test run leaves the Model I in an undefined
state and the operator should power-cycle afterwards. No test may claim to be
non-destructive to running software. The corollary for validity checking is that the useful
canary is a **takeover-validity** check against unchanging ROM, not an attempt to preserve
target RAM.

## 19. Rev A main boards keep driving RAS\*, CAS\* and MUX under TEST\*

On Rev D, E and G main boards, `TEST*` also disables the buffer (`Z72`) that drives `RAS*`,
`CAS*` and `MUX` onto the expansion connector, so those three lines float and the harness can
drive them. That is what every harness memory access relies on.

**On Rev A that buffer's enable pin is tied to ground.** `RAS*`, `CAS*`, `MUX` and the CPU
clock keep being driven by the main board while `TEST*` is held. A harness that drives the
same lines fights the main board's buffer on every memory access.

This is read from the Rev A netlist, not measured. Until it has been checked on a real Rev A
board, treat harness memory access on Rev A as unverified and potentially harmful to the
buffer and to the Mega's pins. The firmware cannot detect the board revision; the operator's
revision setting is the only place to act on this.

What the model of the Rev A board, generated from that netlist, adds (1.2.0):

- With `TEST*` held the board holds `RAS*` and `CAS*` high and `MUX` low: the idle levels
  of a Z80 that is off its bus. The bus check reads exactly that as three stuck lines. With
  Board Rev set to Rev A it does not count them; with anything else set it says that this
  is the pattern of a Rev A (`RevisionHints.h`). The pattern is also the one thing on the
  connector that tells a Rev A from a Rev D or E.
- On the simulated bench the harness and the board drive those three lines against each
  other for as long as the bus is held: tens of thousands of fights in one start. That is
  the hazard above, counted. Nothing in the firmware avoids it; the caution on the Board
  Rev screen is still all there is.
- With `MUX` held low by the board, the address multiplexers never switch: a 4116 is given
  the same address bits as its row and as its column. The model predicts memory that
  repeats - hardware detection finds 4 KB on its 16 KB board and says `5000 repeats 4000`
  (`long/boot-reva`). A DRAM result from a Rev A is not to be trusted until this has been
  seen on a board.
- The Signal Generator knows such a board by Board Rev or by the Bus Check's pattern
  (`HeldLines::revASeen()`): Walk all leaves the three lines to it, and a choice that drives
  one of them to the other level - `RAS*` or `CAS*` LOW, `MUX` HIGH - takes a second press
  (`SignalRules::choiceHazard()`, 1.8.0).

## 20. A read where nothing responds reads what the lines hold

US main boards have **no pull-ups on the data bus** (the Japanese boards have a 4.7k pack).
With `TEST*` asserted, a read from an address where no device responds leaves D0-D7 undriven.

What the harness then reads is not random and not `0xFF`. Since 2.2.0 the library clears the
Mega's data latch each time it switches the data port back to input after a write
(`DataBus.cpp`, `_configurePort()`), so no pull-up is left on: an undriven line reads its
charge - the last level driven onto it, usually the byte just written - for as long as the
charge holds, which has not been measured. The simulated bench and the board model keep no
charge: there such a line reads as the scenario floats it, low unless it says `float high`,
and hardware detection reads `00` above a 16K board's memory. With 1.4.0 the latch kept the
last byte written, and its pull-ups made an unmapped read return that byte (`5F` on the bench
at the same place).

**Rule: never test for the presence of memory by writing a value and reading the same value
back from the same address.** An empty socket can pass. Write to two addresses with
different values and read the *first* one back (as `Detection::dramSize()` does with a
signature and its complement), or write a second, different value elsewhere before reading,
or put another value on the lines before reading (`pull()`, below), as ROM Detection's write
check does with the byte it read first (`Detection::romWritesKept()`). For the same reason
the checksum of an unpopulated ROM range is not a fixed value.

**The pull-ups are how the harness asks whether a line is driven at all** (`pull()` in
`Probes.h`, 1.2.0): read once with the pull-ups on and once with them off. The harness sets
them itself, through `Model1LowLevel`, which does not clear the latch. A bit that reads
the same both times is driven; one that follows the pull-ups is not. Two things have to
hold for that:

- Switching the pull-ups off is not enough to read a 0. A line with nothing on it keeps its
  charge and goes on reading 1. The Mega drives the value onto the lines for two
  instructions, with interrupts off, and then lets go - a write to the data port with no
  strobe active, which is no write cycle.
- It assumes that a line nobody drives follows the Mega's pull-up and its last level. If
  an open wire reads high whatever the pull-ups do, eight undriven lines look like a board
  that drives `FF`: an empty ROM socket and a bare cable cannot be told apart then. Not
  measured yet.

**A register that reads "the right value" therefore proves nothing.** What can be judged on
such a bus is a bit that changes with time, two cells that return two different bytes, and
a line that reads the same against both pull-up states. The Expansion Interface checks are
built on that (`EiChecks.h`).

All of this is a fact of the US boards. A Japanese board's 4.7k pack (`RP1` in the TEC 20
and 50 netlists) holds D0-D7 high while `TEST*` is held, and pulls an undriven line to 1
against both pull-up states: every line reads as driven there, the ROM's place and the gap
alike. Its ROM socket D sits at `3000`, which the quick probe `GAP_3000` expects to be
silent. So, with Board Rev set to a TEC board (1.8.0):

- The bus check finds all eight data lines held high. It drives each line it finds held
  high LOW, alone, for `DRIVE_PULSE_US`, and does not count those that give way: the pack's
  (`RevisionHints::forgivePullUpPack`). A line that does not give way is held by more than
  a resistor, and stays a FAIL. A LOW drive also overcomes a TTL output that drives the line
  HIGH, so giving way proves no resistor: on any other setting the lines stay stuck, and all
  eight giving way adds a line that says to set Board Rev if this is a Japanese board. Those
  lines stay recorded as held (`HeldLines.h`).
- The ledger keeps neither `DATA_NOT_HIGH` nor `ROM_DRIVEN` nor the gap, `GAP_3000` or
  `GAP_3400`, there (`ProbeEvidence::keepForBoard`), and hardware detection shows the gap's
  edges as not judged. Board Rev is Unknown at every start, which counts as a US board, so
  the start records all of them; setting a TEC board drops them from what the ledger has
  kept (`ProbeEvidence::forgetForBoard`, from `setBoardRevision()` on a change of family).
  Running hardware detection again would not: it records only what holds for the board as
  set, and takes nothing back.

How a Japanese board reads on a machine, healthy or dead, has not been measured.

## 21. Edge connector pin 39 is not the same on every board

Expansion edge connector pin 39 is **+5 V on Rev A, D and E** and **ground on Rev G and the
Japanese boards**. Never use it as a supply or as a reference without knowing the revision.

The shield wires it to Mega pin 17 (`DETECT_5V`, `J1` pad 40), with nothing in between. The
library only reads it: `Model1.isPowered()`, a warning at the first `activateTestSignal()`
after each `begin()` when it reads LOW - on a Rev G it always does - and bit 32 of
`getStateData()`. It must stay an input (section 6); the Mega's pull-up may be on. What it then reads, from the netlists and not yet from a bench:

| Pin 17 reads | What is on the cable |
| --- | --- |
| LOW | A main board: the ground of a Rev G or Japanese board, powered or not, or the +5 V rail of a Rev A, D or E board that is switched off |
| HIGH | A powered Rev A, D or E board; or an Expansion Interface alone (its pin 39 is not connected); or an Expansion Interface's outward connector (`J3`), which carries the interface's own +5 V there; or nothing |

So LOW says "a main board is there" and HIGH says nothing by itself. It tells Rev G and the
Japanese boards from Rev A, D and E only while a Model I is known to be powered and answering.

**Power order.** With nothing in between, a Rev A, D or E board that is on puts its +5 V on
pin 17 also when the harness has no power - the USB cable pulled, or the Model I switched on
first. The Mega's 5 V net (the controller, the display, the USB chip) is then fed through the
pin's clamp diode, which is rated for static discharge, not for a board's load. **The harness
has power whenever its cable is on a Model I that is on:** USB in before the Model I is
switched on, the Model I off before USB comes out. The other way round, a powered harness on a
Model I that is off - as during a swap - drives `TEST*` HIGH through `R58` (4.7k) into the
board's unpowered +5 V rail, about a milliampere, and every other connector pin is an input
while the bus is not taken. Both are read from the netlists and not measured (TODO, "To check
on real hardware"). A series resistor on `DETECT_5V` on the shield, sized against the Mega's
20-50k pull-up, would remove the first; that is for the shield's design.

**Held by:** `scripts/check.sh` rule 12 (only `EdgePin39.h` names the pin, and only reads it);
on the simulated bench the rule `pin-17-driven`.

## 22. INT\*, WAIT\* and TEST\* are shared lines with pull-ups

On every main-board revision `INT*`, `WAIT*` and `TEST*` each have a 4.7k pull-up to +5 V
(`R50`, `R51`, `R58` on the US boards). The main board only *receives* them. The Expansion
Interface drives `INT*` low through open-collector outputs, for its clock and for the floppy
controller, and passes `WAIT*` and `TEST*` straight through.

They are therefore open-drain lines: a device asserts by pulling low and releases by letting
go. Until 2.2.0 the library did not treat them that way: it drove all three push-pull HIGH
when idle, which on `INT*` fought the Expansion Interface whenever it had an interrupt
pending - with `TEST*` held almost always (section 15). Since 2.2.0 it asserts each one with its
latch LOW and then the pin an output, and releases it to an input with the Mega's pull-up on:
none is ever driven HIGH.

**Rule: the harness releases `INT*` and `WAIT*` to input whenever it is not asserting them,
and asserts them only by driving LOW.** `Model1::begin()` leaves both inputs with the Mega's
pull-ups on; `releaseSharedLines()` in `BusScope.h` takes the pull-ups off after every
`begin()` (`startLibrary()`), and what reads the lines chooses its own (the bus check by
`Target::busCheckPlan`, EI Check). `TEST*` is asserted and released the same way by the
library and by the harness's own holds - the bus check, the signal generator: the latch LOW
then the pin an output, the pin an input then its pull-up, written once in `BusScope.h`
(`assertTestPin()`, `releaseTestPin()`) - so the harness never drives it HIGH either, and
asserts it once a takeover (1.8.0). Once the bus check has found that line
held - `TEST*` low before the harness drove it, or still low after it let go - the pin stays
an input with its pull-up off when the bus check closes, and every takeover is refused until
a bus check finds the line free (1.3.0); the signal generator, which reads the line before
it asserts it, takes the pull-up off again when it finds it LOW. From power-on to that check
the library leaves it an input with its pull-up on, which loads a line held LOW with 100 to
250 uA - as does the signal generator's `begin()`, which switches the pull-up on so that the
line has settled HIGH by the time it is read, also on an Expansion Interface alone.

The control strobes `RD*`, `WR*`, `IN*` and `OUT*` are the opposite case: with `TEST*`
asserted they are not driven and have no pull-up, so the harness must hold them HIGH itself
whenever they are idle.

**Without a main board the pull-ups are gone** (1.2.0). An Expansion Interface alone on
the harness's cable has no resistor on `INT*`, `WAIT*` or `TEST*`: the lines read whatever
they like when nobody holds them. The harness then reads all three with the Mega's own
pull-ups on (`Target::busCheckPlan`), which next to a main board's 4.7k would do no harm
either. `INT*` is low there most of the time: the interface's clock asks every 25 ms and
nobody answers while the bus is held, so a low `INT*` is its normal state and is not kept
as a finding.

`INT_ACK*` is the one control line on the connector that the main board keeps driving
whatever `TEST*` says. It is `IORQ*` OR `M1*`, from a gate without an enable (`Z73` pin 3
on the US boards, `Z64` pin 8 on the Japanese ones, straight to pin 14 of the connector).
With the Z80 off its bus `M1*` is HIGH, and so is the line. The harness only reads it, and
the bus check reports an `INT_ACK*` that reads LOW on every sample while the bus is held.

**Held by:** the simulated bench's rule `shared-line-high`: `INT*`, `WAIT*` or `TEST*` an output
driven high for longer than 100 us at a stretch.

## 23. The Expansion Interface is not a transparent extension of the bus

- **Its decode works only while `RAS*` is low**, like the main board's. It ignores the bus
  `CAS*` and `MUX` lines.
- **The harness cannot work from the Expansion Interface's outward connector (`J3`) on
  Rev D.** `RAS*` is not connected there and its address pins are buffer *outputs*, so a
  harness plugged into `J3` cannot address anything in the Expansion Interface.
- **Reads have side effects there too.** A read of `0x37E0` acknowledges the clock interrupt
  (section 15); a read of `0x37EC` or `0x37FC` clears the floppy controller's interrupt
  request. A read sweep across the block changes what `INT*` shows afterwards.

**What its bus connector (`J2`) carries**, pin for pin the same as the main board's connector
(Rev D netlist):

- Of the three DRAM timing lines it uses **only `RAS*`** (pin 1). From it a delay line makes
  the interface's own `RAS`, `MUX` and `CAS`. Pins 3 (`CAS*`) and 16 (`MUX`) are not connected.
- The address lines and `RD*`/`WR*` go into buffers whose enables are tied on. `D0-D7` are
  **not buffered**: they are the same wires as the main board's.
- `TEST*`, `WAIT*` and `INT_ACK*` only pass through to `J3`. The interface neither reads nor
  drives them.
- **There is no pull-up on `INT*`.** The interface pulls it low through open-collector
  outputs; the pull-up is the main board's `R50`. With no main board on the cable the line
  floats when released, and whoever reads it has to pull it up.
- `SYS_RES*` reaches only the floppy controller's reset input and the socket of the RS-232
  card, with a 10k pull-up. Nothing resets the clock, the drive-select latch, the printer
  latch or the cassette latch.
- Pin 39 is not connected, and nothing of the interface's power supply reaches `J2`.
- The 40 Hz clock runs from the interface's own 4 MHz crystal, whatever the Model I does.

It follows that the library's memory cycles can drive an Expansion Interface that is **not**
connected to a Model I: they drive `RAS*`, the address, the strobes and the data, which is
all it uses, and asserting `TEST*` reaches nothing there. That has not been tried on a
powered interface. `SYS_RES*` and `INT*` need the care described above, and the interface
needs its own power.

## 24. The keyboard answers to RAS\* and the address alone

The keyboard's select is decoded from `A10`-`A15` and `RAS*`, and from nothing else: on Rev G
it is `Z36` pin 11, an OR of `A10` with the decoder's `3000` block and `A11`, and the decoder
(`Z21`) is enabled by `A15` OR `RAS*`. Neither `RD*` nor `WR*` takes part, and on the keyboard
board that select alone enables the two buffers (74LS368) that drive `D0-D7`. Rev A is wired
the same way.

**So whenever `RAS*` is low and the address is in `0x3800-0x3BFF`, the keyboard drives the
data bus** - with no key down, all eight lines LOW. For a read that is what the address is
for. In every other case it is a second driver:

- **A memory write to `0x3800-0x3BFF` puts the harness's data against the keyboard's
  buffers.** No test may write there, and `MemoryMap::checkTestRange()` refuses a range that
  touches it; `Model1Io` refuses any write there (`WriteGuard.h`, 1.8.0).
- **In the Signal Generator, `RAS*` low with the data bus driven and an address in that range
  is the same contention, whatever `WR*` and `RD*` are.** `SignalRules.h` keeps the address
  out of the range while the two hold: the counter steps over it, a walk leaves out the
  one value of its that lies there (Multi1's `0x3800`), and an address that is inside it
  when they begin to hold moves to `0x3C00`.

ROM, DRAM and video RAM are different: their data buffers are enabled only together with
`RD*`, so a write cycle to their addresses turns no driver on.

**Held by:** the simulated bench's rule `keyboard-data`.

## 25. SYS_RES\* is an output of the main board

On Rev A, D, E and G, pin 2 of the connector is driven by a gate with a totem-pole output
(`Z37` pin 1, a 74LS02) and connects to nothing else; on the Japanese boards it also goes to
the daughter-board connector. It is LOW while the RESET button is held or the power-on delay
runs, and for a moment when the Z80 halts: on Rev A, D, E and G `Z53` (a 74LS132) NANDs the
RESET button's RC node with `HALT*` (pins 1 and 2), and its output (pin 3) drives both
`SYS_RES*`'s gate and, inverted (`Z37` pin 13), the Z80's `NMI*` - which ends the halt at
once. A Z80 that has crashed without halting leaves `SYS_RES*` HIGH: the line cannot tell a
running Model I from one that has gone astray.

- **The harness must never drive `SYS_RES*` while a main board is on the cable.** It would
  fight that gate.
- **Driving it would not reset the Z80 anyway**: nothing leads from the connector pin back to
  the CPU's reset. The RESET button reaches the Z80 as a non-maskable interrupt.
- On an Expansion Interface alone the line has only a pull-up and the floppy controller's
  reset input on it (section 23). Driving it there is electrically possible and is not done
  by the firmware.

**Held by:** the simulated bench's rule `sys-res-driven`.

## 26. What TEST\* switches off, and what it switches on

Read from the Rev G netlist; `TEST*` goes to the Z80's bus request and to two gates.

**Switched off** (through the inverter `Z52` pin 4, which is the enable of these buffers):
the drivers of `A0-A15` (`Z38`, `Z39`, parts of `Z22` and `Z55`), of `RD*`, `WR*`, `IN*`,
`OUT*` (`Z22`) and of `RAS*`, `CAS*`, `MUX` (`Z72`; on Rev A that enable is tied on, section
19). **Also off:** the drivers of `D0-D7` towards the connector (`Z75` and half of `Z76`),
whose enable is `TEST*` AND the Z80 not reading.

**Switched on:** the eight channels that carry `D0-D7` *into* the Z80 (half of `Z55`, half of
`Z76`). Their enable is the opposite of the one above, so while `TEST*` is low whatever is on
the data bus is driven onto the Z80's own data pins. This is also the path on which the
harness and a Z80 that has not yet let go meet (section 1).

**Always on:** the Z80's clock (a channel of `Z72` with its enable tied on).

Two consequences for any test:

- **A cycle the harness runs passes through none of the connector-side drivers.** Whether the
  Z80, its clock or those buffers work cannot be learned from a harness-run test, only from
  what a running machine does.
- **That the lines are released is the one thing a harness-run test does show about them.** A
  line that is still driven under `TEST*` reads as stuck in the bus check.

**Held by:** the simulated bench's rule `bus-without-test`, with a Model I on the cable.

## 27. RAS\* on the connector is the Z80's MREQ\*

`RAS*` (pin 1) is the Z80's `MREQ*` through a buffer. The Z80's `RFSH` and `BUSAK` pins are
not connected to anything.

- **Every memory cycle of the Z80 pulses `RAS*`, refresh cycles included**, and during a
  refresh cycle the refresh address is on `A0-A6`.
- **`RD*` and `WR*` on the connector are memory strobes only** (`MREQ*` OR-ed with the Z80's
  `RD` and `WR`); port accesses show on `IN*` and `OUT*`.
- A machine without an Expansion Interface never pulls `INT*` or `WAIT*` low: nothing on the
  main board drives them.
- Not on the connector at all: the clock, `M1*` and `IORQ*` by themselves, `HALT*`, `NMI*`,
  the CPU's reset, the chip selects, and everything of the video and cassette circuits.

## Where the hardware facts come from

Sections 1, 13a, 14, 15 and 19 to 27 state facts about the Model I and the Expansion
Interface that were read from RetroStack's `TRS80_M1_Info` reference: its netlists of the
Rev A, D, E, G and Japanese main boards and of the Expansion Interface Rev D
(`netlists/*.md`), and its `docs/video.md`, `docs/cassette.md` and
`docs/schematics-model-1-ei-rev-d.md`. Several were also run on the RetroStack Model I
emulator, which is built from the same schematics and so corroborates them rather than
proving them. Where a statement has not been observed on real hardware, the section says so.
