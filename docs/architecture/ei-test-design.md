# Expansion Interface Test Design

**Maturity: Schematic-derived, unconfirmed.** Written against
[../reference/expansion-interface.md](../reference/expansion-interface.md), which describes
boards that have never been powered on. Nothing here has been observed working.

Prerequisites: [../constraints.md](../constraints.md) sections 14-18, 20, 22 and 23, and
[bus-acquisition.md](bus-acquisition.md).

## Read this first: the order matters more than the tests

You are bringing up a board that has never run. Running the memory suite (19 passes of 12
algorithms) as the first act will produce roughly 300,000 errors and tell you nothing.

**Each step is a gate. Stop on failure; do not proceed to the next.**

| # | Step | Why it comes first |
| --- | --- | --- |
| 1 | **Power rails, measured off the bus** | The 4116s and the FD1771 need +12 V and -5 V, not just +5 V. A detached EI needs its own supply and a common ground |
| 2 | **Harness self-check** (AVR Vcc) | Rule out the harness before blaming the board |
| 3 | **EI presence probe** | Nothing below means anything if the board is not answering |
| 4 | **Decode, aliasing, quadrant isolation** | A broken decoder makes every subsystem result meaningless |
| 5 | **RAM write-path probe** - one cell, both write orders | Turns the most likely Rev D failure into a ten-minute answer |
| 6 | **Single cell per bank** - 4 addresses, not 32,768 | Confirms the path before measuring it |
| 7 | **Bank independence** | Catches both banks CAS-ing together, which per-cell algorithms miss |
| 8 | **Full RAM suite, per bank** | Only now |
| 9 | **FDC**: polarity calibration, status, drive-select loopback | |
| 10 | **RTC rate** | |
| 11 | **Printer status; RS-232 presence** | |

The framework has no notion of "stop the run because a prerequisite failed"
([test-framework.md](test-framework.md)). This is the use case that justifies adding one.
Two gates are built, each for one screen or one run, and neither follows the order above.
EI Writes is the first: it writes nothing unless the ROM canary agrees with its takeover and
EI Check's clock check passes first, and ends INCONCLUSIVE otherwise ("nothing written",
section 4). Diagnosis's run of all tests (1.8.0, `RunAll.h`) stops at the first FAIL.

**What is built (1.2.0 to 1.8.0).** Of the steps above:

- 3, the presence probe: the clock's bit in the Target step (1.2.0), and memory at `8000`
  or `C000` with none at `4000` where the clock gives no sign (1.2.1);
- the read side of 4, in EI Check (1.2.0; more decoded lines in 1.3.0 and 1.6.0), and the
  overlap marker at `4000` and `8000` (1.8.0, section 2);
- 5, in EI Check (1.8.0): one cell of each bank in both write orders, shown and not judged
  (section 3);
- 6, as fifteen cells of each bank in EI Check; 8 as EI RAM, on the banks where memory
  answers - and with it 7, where both answer and are tested as one range (1.2.0);
- 9, in EI Writes (1.6.0), once the operator has agreed: the status, the register walk, the
  drive-select loopback and the motor timer (section 4). The polarity calibration is folded
  into the walk;
- 10, the clock's rate, in EI Check (1.2.0);
- 11: the printer's status in EI Check (1.2.0; read a hundred times more since 1.8.0) and
  its loopback in EI Writes, with a plug (1.6.0); the RS-232 card's ports `E8-EF` read in
  EI Check (1.6.0), with `E8` and `EA` decoded bit by bit, and every port by Port Scan
  (1.8.0). Read with IN cycles only, and judged nowhere (section 7).

Rules in `EiChecks.h` and `EiWrites.h`, screens under `screens/expansion/`, what the operator
sees in [../user-guide.md](../user-guide.md#exp-interface). Still open: steps 1 and 2,
which are the operator's; a gate in the order above; step 5 as a probe the ledger judges;
the bank-independence step of section 3; the RS-232 loopback. It has run against a model of
the interface generated from its netlist, and against no interface.

Two things came out differently from what this document expected:

- **The measured rate does not name a failing stage.** On the model no stuck or open pin
  of a divider gives another ratio: a divider runs or it stops, and a clock that has
  stopped reads the same from the connector wherever in the chain it stopped. A count that
  is neither 40 nor 0 is a wrong crystal or a counter of another type.
- **The primed differential read is `pull()`**, and it has to discharge the lines as well
  as switch the pull-ups: [../constraints.md](../constraints.md), section 20.

## The primitive everything depends on: a primed differential read

Most EI registers drive only **some** data lines - 0x37E0 drives only D7 and D6, 0x37E8 only
D7-D4. The rest float, and a floating Model I bus holds its last driven value for
microseconds. **Every naive read test on this board is a false-positive generator.**

```
readDriven(addr) -> { value, drivenMask }:
    write 0x00 to a known-good main board RAM address   // prime the bus low
    v0 = readMemory(addr)
    write 0xFF to the same address                      // prime the bus high
    v1 = readMemory(addr)
    drivenMask = ~(v0 ^ v1)        // bits that did NOT follow the prime are driven
    value      = v0 & drivenMask
```

One mechanism gives presence detection, false-positive immunity, and a per-bit map of which
buffer channels are alive. Make it a named, shared helper - nearly every test below uses it.

**Corollary: never use a RAM write/read-back as a presence probe.** `writeMemory` leaves the
value on the bus and a `readMemory` microseconds later returns it from bus capacitance. That
is a guaranteed false positive on a bare machine.

## 1. Presence

| Test | Method | Expected | Reading the result |
| --- | --- | --- | --- |
| EI presence | `readDriven(0x37E0)` | `drivenMask == 0xC0` | `0x00` = no EI, or unpowered. `0x40`/`0x80` = half of Z49's bank is dead, or a 7416/pull-up fault |
| Secondary confirmation | `readDriven(0x37E8)` | `drivenMask == 0xF0` | Confirms the printer status buffer independently |

On a bare Model I, 0x37E0-0x37FF is decoded by nothing, so `drivenMask == 0x00` is the
correct "no EI" answer rather than an error.

## 2. Decode and aliasing

Run before any subsystem test.

**As built (1.2.0, 1.3.0, 1.6.0):** EI Check's clock checks read `37F0` (A4 not decoded),
keep the bit through reads of `37E4`, `37E8` and `37EC` (the quadrants), and through reads
with one decoded line low (`37C0` ... `17E0`, 1.3.0) and high (`3FE0`, `77E0`, `B7E0` for
A11, A14 and A15, 1.6.0). The `37E1-37E3` aliases are shown, not judged: no fault of the
board model makes them differ.

**As built (1.8.0): the main board overlap.** With a Model I set as the target, where the
interface's memory answers at `8000` and the Model I's keeps a marker at `4000` by itself,
EI Check writes `5A` to `4000` and `A5` to `8000`, reads both back and puts both back
(`EiWritePath::overlap()`): `EI: overlap 4000/8000 independent=1 read=5A/A5`, a warning
where the two are not independent, and "4000, 8000 apart: No" on the page. Each read
follows the other marker on the bus, so a cell that does not answer cannot pass for its own.
Shown, not judged: no fault of the board models joins the two ranges. Without a Model I, or
without memory at `4000`, it is not asked and nothing is said.

- **Expected-alias verification.** 0x37F0 must behave as 0x37E0 (A4 undecoded). This is
  *correct behaviour* - the same trap class as the keyboard's 3x shadow. Confirm also that
  0x37C0 and 0x37D0 do **not** alias, since A5 *is* decoded; if they do, `Z43` has a stuck
  input and the failing address line names itself.
- **Quadrant isolation** - the highest-value decode test, and one no per-subsystem test would
  catch. Let the RTC latch set (wait 30 ms), read 0x37E8, then read 0x37E0: **D7 must still
  be 1.** If reading the printer quadrant clears the real-time clock, `Z39` or `Z43` is
  faulty. Repeat across all four quadrants and both strobes.
- **Main board overlap.** Marker at 0x4000 and at 0x8000, confirm independence. Catches an EI
  decoder claiming the Model I's own range - which `Z40` pin 5 being unconnected is supposed
  to prevent.

## 3. Expansion RAM

**As built (1.2.0):** EI RAM (`RAMTestSuiteConsole(EI_RAM)` since 1.7.0) runs the suite over
the interface's banks that answer, with the chips of `RAMTestSuiteConsole::dramBanks()`; EI Check reads fifteen
cells of each bank. **Not built in this form:** the two runs below.

Two runs, with the two IC-reference arrays from the hardware reference:

```cpp
runSpecializedTest(0x8000, 16384, {"Z16","Z15","Z14","Z13","Z12","Z11","Z10","Z9"});
runSpecializedTest(0xC000, 16384, {"Z8", "Z7", "Z6", "Z5", "Z4", "Z3", "Z2", "Z1"});
```

Bit N is a different chip in each bank, so one set of eight IC names for a 32 KB run cannot
name the failing IC, which is the whole value of the suite.

**As built (1.1.0):** the DRAM suite does this in a single run instead of two. It counts
wrong bits per 16 KB bank and reports each bank with its own IC names (`RamIcNames.h`,
handed out by `RAMTestSuiteConsole::dramBanks()`: main board, then the two Expansion
Interface banks above).
One run over the whole range keeps what two separate runs would lose: the address-uniqueness
test still sees a fault that makes an address in one bank select a cell in another.

### The Rev D write-path risk - flag this hardest

Rev D does not use the Model I's `CAS` or `MUX`; it regenerates `RAS`/`MUX`/`CAS` locally
from the Model I's `RAS` through delay line `Z37`. The harness's bit-banged timing was built
against the bare main board and has never been validated against this.

Reasoning about what that implies:

- **Reads should work.** `readMemory` holds `RAS` low for about a microsecond, long enough
  for the EI's delay chain to fire, and samples well inside that window.
- **Refresh should work.** Both boards end up with row = A0-A6 and column = A7-A13, and
  A14/A15 are low during refresh so no spurious quadrant strobes fire.
- **Writes become a read-modify-write.** `writeMemory` asserts `WR` after `RAS` falls, but the
  EI's local `CAS` falls before that - so what is an early write on the main board becomes an
  RMW cycle on the EI. That is legal for a 4116, but it is **the single most likely reason EI
  writes fail while reads succeed on first power-on.**

**Therefore step 5 of the bring-up order is a write-path probe**, not a memory test: try both
orders on a single cell - the stock sequence, and `WR` before `RAS` via `Model1LowLevel` -
and report which works. That converts a multi-day mystery into a ten-minute answer, and it is
exactly what a never-powered board needs.

**As built (1.8.0): step 5 in EI Check** (`EiWritePath.h`, after every read the checks above
judge, with the bus already held and the refresh running). In each bank one cell, its first
byte: written in the library's order (`RAS*`, then `WR*`, `Model1.writeMemory()`), then with
`WR*` low before `RAS*` (`Model1Io::writeWrFirst()`, the library's cycle with the address
and the data on the bus before `WR*` falls, only at `8000-FFFF` - `WriteGuard::
allowsWrFirst()` - so no decode of `37E0-37FF` can see it), each read back with the bus
pulled to the byte before it, and put back in an order the cell keeps. Kept is five bits of
eight, as `memoryAnswers()` counts. `EI: write path 8000 RAS-first=1 WR-first=1
readsAnswer=1`, a warning where an order is lost or where neither is kept and the reads
answer; on the page "Writes kept: both orders" (on the small panels only where it says
more), "RAS* first only", "WR* first only" - the risk above: EI RAM's writes and EI Check's
own cells do not reach the chips - or "Reads answer, writes do not.": a line driven LOW at
the cell, which a chip does and an empty socket does not (the interface's buffers drive
`FF` for empty sockets, their inputs floating high). One cell that holds `FF` reads as an
empty socket. Shown, not judged: the verdict, the ledger and `EiChecks.h` are unchanged.

What the reference says about the two orders is in `EiWritePath.h`: the interface makes its
RAM's `RAS*`, `MUX` and `CAS*` from the Model I's `RAS*` alone, through the delay line
`Z37`, and its WE is the bus's `WR*`; a 4116 takes both cycles, and which one a board keeps
depends on the taps' delays, which the reference does not give. The bench's 4116 model
keeps both orders.

**Bank independence** deserves its own step: write 0x00 across one bank and 0xFF across the
other, then verify both. A `Z40`/`Z27` fault that CAS-es both banks together will not show up
cleanly in per-cell algorithms.

## 4. Floppy controller

**As built (1.6.0): EI Writes** (`EiWrites.h`, `EiCheckConsole`'s ASK and WRITES modes,
[user-guide.md](../user-guide.md#ei-writes)). It differs from the design below where 1.6.0
found a safer or a closer way:

- **It runs only with the operator's consent**, and writes only what `EiWriteList.h` lists
  ([constraints.md section 14](../constraints.md#14-writing-0x37ec-issues-a-floppy-command---it-is-not-a-register-write)).
- **No drive is selected while the registers are written.** `37E0` is cleared and Force
  Interrupt sent first; the status must then drive all eight lines, say NOT READY and not
  be busy (`FDC_STATUS_DRIVEN`). With READY standing anyway the registers are left alone.
  The FD1771 runs Restore, Seek and Step without READY: what protects is that a step pulse
  reaches no drive.
- **No polarity calibration step:** the walk reads back what it wrote, and the two
  inversions around the FD1771 cancel. A failure is reported by half-byte, `FDC_LOW_BITS`
  (Z50) and `FDC_HIGH_BITS` (Z51). The sector register is walked within five bits
  (`37EE` no higher than `0x1F`, which the doubler's sector numbers share) and put back.
- **Writes apart** (`FDC_WRITES_APART`): values with D0-D3 set written to `37E4`,
  `37ED-37EF` and, with the plug, `37E8` must not make READY - a write that reached `37E0`
  would select a drive.
- **The drive-select loopback** as designed (`FDC_DRIVE_0` ... `_3`), and **the motor
  timer last**: drive 0 selected, READY must still be there after 1.5 s and gone within 5 s,
  with no write to `37E0` in that window - each one would start Z33B again. The time is
  logged. Where READY has not gone, the run writes `00` to `37E0` before it gives the bus
  back (`EiCheckConsole`), so that no drive stays selected.
- **No interrupt path test:** the only command is Force Interrupt `0xD0`, which raises no
  interrupt. `0xD8` would, and needs section 14 changed first.

**Safety first.** Writing 0x37EC issues a command
([constraints.md section 14](../constraints.md#14-writing-0x37ec-issues-a-floppy-command---it-is-not-a-register-write)).
Walk 0x37ED/EE/EF, never 0x37EC. Force Interrupt (0xD0) is the only unconditional command.
Head movement is gated on a declared "no disk in drive", defaulting to blocked.

### Polarity calibration, which runs first and gates the rest

```
write 0x00 -> 0x37ED (track register) ; prime ; r0 = readDriven(0x37ED)
write 0xFF -> 0x37ED                  ; prime ; r1 = readDriven(0x37ED)

r0 == 0x00 && r1 == 0xFF  -> polarity TRUE     (expected)
r0 == 0xFF && r1 == 0x00  -> polarity INVERTED
otherwise                 -> FAIL: data path dead or partly stuck; report the mask
```

Apply the result to every subsequent FDC value. This makes the open question in the hardware
reference irrelevant at zero cost, instead of betting the suite on an argument.

### The tests

| Test | Method | Expected | Fault caught | False-positive guard |
| --- | --- | --- | --- | --- |
| Register walk | Walking 1s and 0s on 0x37ED/EE/EF; then write 0x5A to track and 0xA5 to sector **simultaneously** and read both | Exact readback | Any of the 16 buffer channels; A0/A1 decode; the register block | Two distinct values held at once - bus capacitance cannot fake that |
| Status sanity | Force Interrupt, settle, read 0x37EC | About 0x80: NOT READY set, BUSY clear, index/track0/write-protect clear with no drive | Dead FDC, no clock, stuck reset | `drivenMask` must be 0xFF - unlike 0x37E0/0x37E8, the FDC drives all eight lines |
| **Drive-select loopback** | Write 0x01 to 0x37E0, read 0x37EC: **NOT READY must clear**. Write 0x00: it must set again. Repeat for 0x02, 0x04, 0x08 | Bit 7 tracks each selection | **Proves a closed loop through five ICs with no drive attached** - the decoder, the latch, the "any selected" gate, the FDC's READY input, and the read buffer | The bit is driven both ways; a floating bus cannot produce a correlated toggle |
| Motor one-shot decay | Select drive 0, then poll status without touching 0x37E0 | NOT READY returns after roughly 3 s | The one-shot, its resistor or capacitor | Accept a wide window (1.5-5 s) and **report the measured value** rather than pass/fail alone |
| Interrupt path | Force Interrupt with immediate-interrupt, then `readDriven(0x37E0)` D6 must be 1; read 0x37EC and it must return to 0 | D6 toggles | The FDC's INTRQ output, the open-collector driver, the status buffer, the wired-OR | Must *clear* on a status read, not merely be high |

The drive-select loopback is the flagship: it is the only test in the whole EI suite that
proves a multi-IC closed loop with nothing plugged in.

## 5. Real-time clock

**As built (1.2.0):** `EiChecks::checkClock()`. The bit at `37E0` is cleared by a read and set
again within 30 ms, the same at `37F0`, and the reads of `37E4`, `37E8` and `37EC` keep it;
`INT*` is counted for one second with only the harness's own pull-up on it - it is never
driven HIGH (constraints, section 22) - and a count of 38 to 42 passes: the window is cut by
the harness's own clock. **Not built:** the floppy controller's Force Interrupt of step 1.
The fallback below is not needed: since library 2.2.0 nothing drives `INT*` HIGH, so the
count always reads the line itself.

**The rate cannot be measured by polling 0x37E0** - every read clears the latch being
measured ([constraints.md section 15](../constraints.md#15-reading-0x37e0-has-a-side-effect)).
Observe `INT*` directly.

```
1. Clear the FDC interrupt first (Force Interrupt, read 0x37EC, verify D6 == 0).
   The FDC is wired-OR onto the same INT* line; a stuck FDC makes this measurement garbage.
2. Model1LowLevel::configWriteINT(INPUT);   // stop driving INT*, observe it
                                            // leave PORT high; do NOT write it low first
3. read 0x37E0                              // clear and arm
4. t0 = micros(); count = 0
   while (micros() - t0 < 1000000):
       if (readINT() == LOW): read 0x37E0; count++      // clear, re-arm
5. leave INT* an input: it is never driven HIGH (constraints, section 22)
```

**Expect 40.** A 4 MHz crystal divided by 100,000 is accurate to about 0.01%; the window
of 38 to 42 is the harness's own second, not the crystal's.

The dividers are one chain: the oscillator (`Z19`), the 74LS90 (`Z22`), then the four halves
of the two 4518s (`Z23`, `Z24`), each clocked by the one before, and at the end the two
flip-flops (`Z26`) and the open-collector driver (`Z34`). **A dead stage stops everything
after it**, so a dead part anywhere gives 0, and 0 cannot say which.

| Measured | What it means |
| --- | --- |
| 40 | Pass |
| 0 | Something in the whole chain, the flip-flops, the driver or the `INT*` line itself. All of them are suspects |
| Any other figure | Wrong division. A stage is bypassed or a wrong part is fitted: a build error, not a dead chip |
| Large, with D6 set | Not the clock - the floppy controller's interrupt request, on the same line |

An earlier revision of this table named a dead stage for 200, 400 and 4000. A dead stage
cannot produce those figures.

On an interface that is not connected to a Model I, nothing has reset the floppy controller
(`SYS_RES*` has only a pull-up there), so its interrupt request is undefined after power-on.
Read `0x37EC` once before counting; that clears it.

**Fallback** if `INT*` must keep being driven (no longer the case, above): clear 0x37E0,
wait 100 ms, `readDriven(0x37E0)` and expect D7 = 1. That proves it ticks but does not
measure the rate. Report which method was used.

Do not run this against a Rev C board built from the current sources without first checking
the capture defects noted in the hardware reference.

## 6. Printer port

Be honest about the ceiling: **with no printer and no loopback plug there is no closed loop
here.** The latch outputs go only to the connector and nothing reads them back.

| Test | Expected | Note |
| --- | --- | --- |
| Status presence | `readDriven(0x37E8).drivenMask == 0xF0` | With no printer, floating TTL inputs give value 0xF0 - "busy, out of paper, selected, no fault". **That is the correct no-printer reading**, not a fault |
| Status stability | 100 reads identical | Catches an intermittent buffer |
| Quadrant isolation | Reading 0x37E8 must not clear the RTC latch; writing it must not clock the drive-select latch | The real value here - see section 2 |
| Optional loopback | Four-wire plug J4 3-21, 5-23, 7-25, 9-28. Write 0x0F then 0x00 and read the status bits | Tests the latch, four outputs, four inputs and the status buffer. **Always write before reading** - the 74LS273 has no reset and powers up random |

The 1-2 us data strobe is not reliably measurable by AVR polling; do not propose a timing
test that would report noise.

**As built (1.6.0):** the optional loopback, in EI Writes, only with the plug declared fitted
(`PRINTER_LOOP_0` ... `_3`): `00`, `0F` and each bit alone, D(n) read back on D(7-n). Where
every read is `F0` the page says that no plug was seen, and nothing is noted for the printer.
The latch is left at `00`. Status presence, stability and quadrant isolation are EI Check's
reads.

**As built (1.8.0): status stability.** EI Check reads `37E8` a hundred times more, each a
primed read of value and driven lines (`EiChecks::statusAt()`), in the same takeover with
the refresh running, and counts those that differ from the first: `EI: printer 37E8 read
100 times more, differ=0` (a warning where any differs), "100 reads, differ: 0" on the page
(on the small panels only where one differs). Shown, not judged.

## 7. RS-232

The card is not on the EI - see the hardware reference.

**As built (1.6.0):** presence and a register decode as far as reads show it (`Rs232Check.h`,
on EI Check): ports `E8-EF` read with IN cycles, "no card" where nothing drives them, "a card
answers" where `E8`, `EA` and `EB` drive what the rebuilt card's tables say and `EC-EF` stay
undriven, "answers oddly" otherwise. Shown, not judged: the card is not in the board models.
Since 1.8.0 a card that answers has its `E8` and `EA` decoded bit by bit, `EA` by the published
programming model, and Exp Interface > Port Scan reads every port the same way; the bench has a
behavioural card (`plug rs232`). **Not built:** the loopback.

- **Presence**: `readDriven(0xE8).drivenMask == 0x00` means absent, with no false positive.
- **Register decode**: start from the tables in
  [the hardware reference](../reference/expansion-interface.md#rs-232-registers). The rows
  taken from the former serial tool are unverified and have known errors; confirm the
  layout against the fitted card's manual before any verdict depends on it.
- **Loopback**: an off-the-shelf DB25 plug (TX-RX, RTS-CTS, DTR-DSR/CD) avoids needing a
  level shifter. Write 0xEB, poll data-ready in 0xEA, read 0xEB.

**Blocker to clear first:** no board has confirmed how long a port read has to wait before
it samples
([constraints.md section 16](../constraints.md#16-readio-waits-125-us-before-it-samples)).
`Model1::readIO()` waits 1.25 us, and is used on port `0xFF` alone. EI Check's reads of
`E8-EF` (1.6.0) and Port Scan's of every port (1.8.0) are a cycle of the harness's own
(`BusIo.h`, `in()`), which waits 1.75 us, as `readMemory()` does; they have run on the board
models alone. A working card can look dead. Verify the port path before concluding anything
from an RS-232 result.

## Reporting

Because the boards are unverified, the report must distinguish three things that look alike:

1. **The test found a fault** - a specific IC or signal is named.
2. **The test could not run** - a prerequisite gate failed, or the role does not support it.
3. **The board has never been known to work** - a first-power-on failure is as likely to be
   an assembly error, a missing rail, or a capture defect as a component fault.

Until one of these boards has been powered on and passed, every EI result should carry the
third caveat. **As built:** the user guide's Known limitations carries it, once, for every
result; the screens do not repeat it.
