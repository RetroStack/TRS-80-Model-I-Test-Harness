# Test Catalog

**Maturity: Living backlog.** Entries are added, re-prioritised, and dropped freely.
Nothing here is a commitment.

Prerequisite reading: [constraints.md](constraints.md) - several entries below exist
only because of a constraint recorded there, and a few proposals were killed by one.

## How to read this

Each entry records: the fault it **actually catches** (not the mechanism it exercises),
what must be true to run it, which roles from
[architecture/roles-and-modes.md](architecture/roles-and-modes.md) support it, and rough
effort assuming the framework in
[architecture/test-framework.md](architecture/test-framework.md) exists.

Effort is relative: **Low** is a day or so on top of the framework, **Medium** needs new
logic or careful timing, **High** is blocked on hardware or a driver that does not exist.

Priority is by **diagnostic value to someone repairing a machine** - a test that names
the chip to replace beats a test that reports a number.

Status says whether a row is built, and in which version, or open.

## A. Address decode and chip select

The gap this fills: the memory suites test *cells*, not *decoders*. A machine whose
address decoding is broken can pass a DRAM test on the region that does respond while
silently mirroring or dropping others.

| Test | Fault caught | Prereq | Roles | Effort | Status |
| --- | --- | --- | --- | --- | --- |
| Keyboard shadow-mirror check | None as first written: the keyboard does not decode `A8` or `A9` at all, so its window repeats four times by design and there is no partial decode of them to fail (TRS80_M1_Info, keyboard.md). What is left is the select itself at each mirror | `TEST*` | Edge, CPU socket | **Low** | Built in 1.6.0 as far as it goes: the keyboard at rest is read at `38FF`, `39FF`, `3AFF` and `3BFF`, all into one probe |
| Region boundary walk | Off-by-one decode faults at 0x2FFF/0x3000, 0x37DF/0x37E0, 0x3FFF/0x4000 | `TEST*` | Edge, CPU socket | Low | Shown in 1.6.0, not judged: HW Detection reads `2FFF` (the ROM drives it), `3000` and `37DF` (nothing does), `3C00` and `3FFF` (video RAM does) and says whether they are as on a stock board. `37E0` is never read there |
| MMIO chip-select isolation (0x37E0-0x37FF) | Decode logic bleeding writes across drive-select, cassette-select, printer, and FDC ranges - a classic intermittent-glitch cause | `TEST*` | Edge, CPU socket | Low-medium | Reads built: EI Check's reads next to `37E0` (1.2.0), with one decoded line low (1.3.0), and at `3FE0`, `77E0` and `B7E0` for `A11`, `A14` and `A15` (1.6.0). Writes in part in 1.6.0: EI Writes writes `37ED-37EF` (and `37E8` with the plug) with `D0-D3` set and asks that no drive becomes ready - a write that reached `37E0` would select one |
| Unused-region determinism (0x3000-0x37DF) | Bus driver contention. A floating bus should read *stable*, repeatable garbage; per-read randomness means something is fighting for the bus | `TEST*` | Edge, CPU socket | **Low** | Shown in 1.6.0, not judged: HW Detection reads sixteen addresses across it eight times each and says "quiet" or where it changes. No fault of the board models makes it change, so it is not a probe |
| ROM write-protect check | ROM socket or decode fault allowing writes into what should be read-only | `TEST*` | Edge, CPU socket | Low | Shown in 1.6.0, not judged, on request: SELECT after ROM Detection's result writes the inverse of one byte at `0000`, `1000` and `2000` and reads it back. On a Rev G the ROM select has no `RD*`, so a write cycle there meets a ROM that drives the bus; the board models show no fight for it on any revision, and it waits for the operator all the same |
| EI decode overlap | An EI decoder claiming ranges the main board already claims - miswiring or a bad decode PROM | `TEST*`, EI attached | EI standalone (cleanest), edge with EI inline | Medium | Shown in 1.8.0, not judged: with a Model I, EI Check writes a marker to `4000` and another to `8000` and reads both back (`EiWritePath.h`); the other ranges are open |

**The correctness trap.** The keyboard is *intentionally* shadowed three times at
0x3900-0x3BFF (`Model1.cpp:322`), and decodes A0-A7 as one-hot row selects with 0x38FF
reading all rows OR'd together (`M1MemoryMap.h:35`). A naive aliasing detector reports
every legitimate mirror as a decoder fault. **The expected shadow map must be encoded in
the test**, and this is the single most likely way to ship a test that produces confident
nonsense.

The library's existing address predicates (`isROMAddress`, `isUnusedAddress`,
`isMemoryMappedIOAddress`, `isKeyboardAddress`, `isVideoAddress`, `isSystemAddress`,
`isLowerMemoryAddress`, `isHigherMemoryAddress`) already encode the region map and should
be the basis for the boundary walk rather than fresh constants.

## B. Expansion Interface

> **These entries are now designed in detail.** See
> [architecture/ei-test-design.md](architecture/ei-test-design.md) for the methods, expected
> values and false-positive guards, and
> [reference/expansion-interface.md](reference/expansion-interface.md) for the hardware.
> The table below is the index; the designs are authoritative.

**Built in 1.2.0, the first slice:** the presence probe (the clock's bit, in Target), the
40 Hz rate on `INT*`, the interrupt path, the decode of the `37E0` block as far as reads
show it, and EI RAM by IC with or without a Model I - `EiChecks.h`, Exp Interface in the
main menu, [user-guide.md](user-guide.md#exp-interface). Nothing in it writes to
`37E0`-`37FF`. What a wrong rate says turned out differently from the row below: on the
netlist's model no stuck or open pin gives a ratio. A divider runs or stops, and the
stages of a clock that has stopped cannot be told apart from the connector.

**Built in 1.6.0, behind a write:** EI Writes, a row of its own in Exp Interface, run only
after the operator agrees to what it writes (`EiWrites.h`,
[user-guide.md](user-guide.md#ei-writes), [constraints.md](constraints.md#14-writing-0x37ec-issues-a-floppy-command---it-is-not-a-register-write)):
the controller's status driven, a walk of its track, sector and data registers read back by
half-byte (the two buffers), writes to them that must not reach the drive select, READY
following each of the four drives, the motor timer holding and letting go, and with a
loopback plug on the printer port its four latch bits read back. It has its own area in the
ledger. **Behind a port:** EI Check reads the RS-232 card's ports with IN cycles and shows
what it finds, without judging it.

Port reads other than `0xFF` have still not been checked against a real card: the library's
`readIO` timing (constraints, section 16) is unmeasured there. The video menu's 32/64
read-back is the existing path to verify it on first.

Three things learned while designing these that change how the table should be read:

- **Order is a gate, not a preference.** Both EI recreations have never been powered on, so
  the suite opens with a bring-up sequence - rails, presence, decode, a single-cell
  write-path probe - before any full memory run.
- **A primed differential read is mandatory**, because most EI registers drive only some
  data lines and a floating Model I bus holds its last value. Naive reads produce confident
  false positives.
- **Writing 0x37EC issues a floppy command**, so the FDC entry below walks 0x37ED/EE/EF only.

| Test | Fault caught | Prereq | Roles | Effort | Status |
| --- | --- | --- | --- | --- | --- |
| EI presence probe | Gates everything else. Distinguishes "an EI is attached and answering" from a floating bus | `TEST*` | Edge, loop-through, EI standalone | Low | Built in 1.2.0 (Target: the clock's bit), and by memory in 1.2.1 |
| EI RAM, two banks | Failed expansion RAM, **named down to the IC**. Bit N is a different chip per bank: one run over the banks that answer, each failing bit named by its bank's chip | `TEST*`, EI attached, write-path probe passed | Edge with EI, EI standalone | **Low** | Built in 1.2.0 (EI RAM, and fifteen cells of each bank in EI Check); the write-path probe, one cell in both orders of `WR*` and `RAS*`, in EI Check since 1.8.0, shown and not a gate |
| RS-232 register decode (0xE8-0xEB) | Dead or misconfigured TR-1602; wrong baud or framing settings. **The card is not on the EI** - it plugs into J10 | `TEST*`, RS-232 card, `readIO` settle fixed | Edge with EI | Low-medium | In part: EI Check reads `E8-EF` with IN cycles and shows what it reads (1.6.0), with `E8` and `EA` decoded bit by bit (1.8.0); nothing is judged or written. Open: the register layout against a fitted card, and the settle time |
| RS-232 loopback | Faulty line drivers or receivers, end to end | DB25 loopback plug | Wire side | Medium | Open |
| FDC polarity calibration | Dead or partly stuck FDC data path; settles the buffer-inversion question at runtime | `TEST*`, EI attached | Edge with EI, EI standalone | Low | Folded into the register walk (1.6.0): the two inversions around the FD1771 cancel, so a value read back as written settles them, and a buffer that fails shows as its half-byte |
| FDC register walk (0x37ED/EE/EF only) | Any of the 16 buffer channels; A0/A1 decode | `TEST*`, EI attached | Edge with EI, EI standalone | Medium | Built in 1.6.0 (EI Writes, with consent; `37EE` no higher than `0x1F`), with no drive selected |
| **FDC drive-select loopback** | Proves a closed loop through five ICs **with no drive attached** - the flagship EI test | `TEST*`, EI attached | Edge with EI, EI standalone | Medium | Built in 1.6.0 (EI Writes): READY follows each drive, and the motor timer (Z33B) holds it 1.5 s and lets it go within 5 s |
| Printer port handshake (0x37E8) | Bad strobe/busy handshake timing | `TEST*`, EI attached | Edge with EI | Medium | In part in 1.6.0 (EI Writes, with a loopback plug on J4: 3-21, 5-23, 7-25, 9-28): the latch's four bits come back on the status lines. The strobe's timing is open |
| 40 Hz RTC rate | Dead oscillator or divider. **Measured by observing `INT*` directly** - polling 0x37E0 clears the latch being measured. A wrong rate names no stage: on the model a divider runs or stops (see above) | EI attached, FDC interrupt cleared first | Edge with EI | Low-medium | Built in 1.2.0 (EI Check) |
| Loop-through versus edge signal diff | EI buffer faults, by running the same tests at both positions and comparing | `TEST*` | Both, sequentially | Low | Open |

**EI RAM is the best evidence the framework design is right** - it reuses all 19 passes
and the failing-bit-to-IC mapping with no new algorithm code. It is one run over
`8000`-`FFFF`, or the bank of it that answers, and names a failing bit by the chip of the
bank it failed in, because bit N maps to a different chip in each bank (the table of
`RamIcNames.h`). The designators are extracted and verified in
[reference/expansion-interface.md](reference/expansion-interface.md#expansion-ram). A run
that named one chip per bit for all 32 KB would still find faults but could not name the
failing IC, which is the entire value of this suite.

**RS-232 register decode: start from the recorded tables, and verify them first.** The
project's former serial tool decoded 0xE8 status, 0xE9 sense switches, 0xEA UART status and
0xEB RX data. That decode is preserved, next to what the hardware reference establishes, in
[reference/expansion-interface.md](reference/expansion-interface.md#rs-232-registers). The
two describe different cards and the old decode has known errors, so the first RS-232 test
is the one that settles which table matches the card on the bench.

## C. Z80 CPU exercising

Blocked on the master-mode driver core described in
[architecture/roles-and-modes.md](architecture/roles-and-modes.md). Recorded now because
the payoff is large and it should shape that driver's requirements.

| Test | Fault caught | Prereq | Roles | Effort | Status |
| --- | --- | --- | --- | --- | --- |
| **CPU substitution smoke test** | Answers "is my Z80 bad?" definitively | Z80 hat built, master-mode core | CPU socket only | High (the core is the cost) | Open |
| Instruction-set exerciser | Faults that only appear under realistic instruction-fetch patterns rather than flat read/write loops | Same core | CPU socket only | High (shared cost) | Open |
| Refresh-cycle generation self-check | Validates the driver's own refresh generation before anything else in this role is trusted | Same core | CPU socket only | Medium | Open |

**The substitution test is the flagship and deserves its framing.** Pull the Z80, install
the hat, and re-run the existing DRAM, VRAM, and ROM tests *unchanged*. If they now pass,
the Z80 was the fault; if they still fail, it was not. That converts a speculative parts
swap into a definitive answer, and it costs no new test code at all - only a `roleMask`
that admits `CPU_SOCKET`.

There is a second, quieter benefit: because master mode is immune to the TEST\* takeover
flaw, running the existing suite from the CPU socket is also the most *reliable* way to
execute it.

## D. Signal and timing integrity

Distinct from the existing `SignalOscilloscope` and `SignalGeneratorMenu`, which are manual
inspection tools. These are automated and produce a verdict.

| Test | Fault caught | Prereq | Roles | Effort | Status |
| --- | --- | --- | --- | --- | --- |
| **TEST\* takeover corruption rate** | Quantifies this machine's actual takeover reliability | `TEST*` | Edge | **Low-medium** | Open; wants the bench to tell a corrupt takeover from a fault (was F3). Its canary goes in free RAM, never on the ROM's stack (the bus-takeover spike, rung 0) |
| RAS/CAS/MUX ordering sanity | Grossly wrong ordering, stuck lines, badly out-of-spec mux delay | Passive read | Edge | Medium-high | Open |
| WAIT-state round trip | Broken wait-state generation or handling | `TEST*` | Edge, CPU socket | Medium | Open; a library bug first (was F14) |
| Crosstalk matrix | Adjacent-line coupling | `TEST*` | Edge | Medium (repair, not new) | Built, experimental: bridged lines (1.1.0; in every build since 1.7.0) |
| Clock presence and frequency | Dead or off-frequency clock | **CPU socket only** | CPU socket | Medium | Open |
| Reset propagation | Reset button or reset circuit faults | Operator interaction | Edge | Already exists | Built (Bus Check's reset step) |

**The takeover corruption-rate test is unusually high-leverage for its cost.** It repeats
TEST\* acquisition against a known pattern and counts corruption, turning the assumed rate
([constraints.md section 1](constraints.md#1-the-test-bus-takeover-flaw)) into a *measured,
per-machine number*. That number then qualifies every other result: it tells the operator
whether run-all can be trusted on this specific machine, and it gives a hard
before-and-after measurement for anyone deciding whether to perform the TESTMod hardware
fix.

**Crosstalk has been revived** (`Crosstalk.h`, run by every bus check since 1.7.0, and
experimental). The old `verifyUnifiedCrosstalk()` compared a baseline read
without pull-ups against readings with the pull-ups of one port switched on, so every
floating neighbour "changed": that was its "too many issues". It also pulled `WR*` and
`OUT*` LOW with nothing holding the address bus. The check now reads rest and test in one
electrical state - every line an input with its pull-up on, one line pulled LOW - never
pulls a write strobe, and reports pairs of lines that follow each other every time. It is
a test for bridged lines, not for coupling at speed: see the limits below.

**Two honest limits to state in any implementation:**

- AVR polling resolves to roughly 200-500 ns, which is coarser than the Z80's own setup
  and hold specifications. Timing tests here are **sanity-level, not oscilloscope-grade**,
  and should be reported as such rather than implying measurement precision they do not
  have.
- The WAIT-state test is effectively blocked on the `activateWaitSignal()` /
  `activateInterruptRequestSignal()` bugs already recorded in `TODO.md`. It doubles as the
  acceptance test for fixing them, which is a reasonable sequencing.

## E. Additional opportunities

Not in the four requested areas, but cheap and genuinely useful.

| Test | Why it earns a place | Prereq | Effort | Status |
| --- | --- | --- | --- | --- |
| **AVR self-Vcc check** | Stops the harness blaming the Model I for its own brownout. Uses the AVR's internal bandgap reference - no new hardware. With a loop-back plug, the shield and the cable as well (was F11) | None; a plug for the second part | **Low** | Open |
| Boot-time-to-ready benchmark | A slow boot is a classic *early* symptom of marginal RAM, ROM, or decode, before it becomes a hard failure | Reuses existing VRAM reads | Low | Open |
| **Cold-versus-warm differential** | Catches thermally intermittent faults, which are the hardest class to diagnose by hand | Result persistence | Medium | Open |
| Keyboard ghosting and rollover | None as first written: the matrix has no diodes (TRS80_M1_Info, keyboard.md), so ghosting is how a healthy keyboard behaves, not a fault. A dead row or column is a fault, and 1.6.0 names its chip: the keyboard tester's Done page, where a line you pressed every key of and that registered nothing fails | `TEST*` | Low-medium | Rows and columns built in 1.6.0; ghosting is not a fault |
| Model I power rail measurement | Age-related supply sag under load | **New hardware** - a divider tap | Medium | Open |

**The cold-versus-warm differential ties the whole design together.** Run the suite at
power-on, run it again after a 10-15 minute soak, and diff. It cannot exist without the
result persistence described in
[architecture/test-framework.md](architecture/test-framework.md#result-persistence) - which
is the strongest practical argument for building that first, beyond tidiness.

The self-Vcc check is worth doing early for a different reason: it makes every other
result more trustworthy by ruling out the harness itself as the fault.

## F. Ideas from 1.2.0

1.2.0 built a model of each board from its netlist, a simulated bench on top of it, the
fault dictionary and the parts ledger, target detection, revision hints and the first
slice of the Expansion Interface tests. These came up on the way and were not built,
ranked by what they would give someone repairing a machine. Three of the list as it first
stood were built in 1.2.1 and are no longer on it: swap and confirm, the capture of the
harness's own bus cycles compared with the bench's, and a second sign of an Expansion
Interface for Target. 1.3.0 built one of the smaller ones: `INT*` held low is a failure in the
ledger where Target says "Model I", without an interface.

| # | Idea | What it gives | Needs | Effort |
| --- | --- | --- | --- | --- |
| 1 | The Z80 tests itself | A routine written into RAM and hooked into a vector the ROM calls; the CPU runs an instruction and at-speed memory test and leaves the verdict in RAM. The only test of the Z80 and of real bus timing; checkable on the emulator | The program-injection gates | High |
| 2 | Soak and repeat | A test looped for hours, failures by time: warm-only and intermittent faults. **Built in 1.6.0 for the RAM suites** (SELECT at the start: laps until MENU, each failing lap with its minute), and in 1.8.0 for HW Detection's quick probes (SELECT on its result: what passed and failed in the laps goes to the ledger once, where a probe that did both comes and goes) | Counters | Low |
| 4 | Guided physical steps | "Unplug the keyboard cable and run Bus Check again" to split the parts on one stuck line | The ledger | Medium |
| 5 | Repair map on the PC | The board drawn from its KiCad layout, parts coloured by ledger state. **Built in 1.6.0**: on the colour panels (UP on the ledger), and on RetroStack's site through each board's link - a QR code on the map, a `Ledger: map` line in the log | The ledger's log lines | Medium |
| 6 | Settings, evidence and a before/after report in EEPROM | Results survive power-off; proof that a repair worked. The layout is designed in [architecture/roles-and-modes.md](architecture/roles-and-modes.md#eeprom-layout), the records in [architecture/test-framework.md](architecture/test-framework.md#result-persistence) | - | Medium |
| 8 | Virtual tape recorder | Programs played into the cassette input and CSAVE recorded | The cassette tests' limits | High |
| 9 | True retention test | Refresh paused for growing intervals finds weak DRAM cells | Bench | Medium |
| 10 | Breadboard target | An EPROM and a static RAM on the connector as a known-good "machine" | Parts | Medium |
| 12 | Results to SD; the report as a QR code | A report without a PC. 1.6.0 has a QR encoder (`QrCode.h`) and shows each board's link as one, which carries the ledger's states; the whole report does not fit a code a phone reads off these panels | SD, flash | Medium |
| 13 | Known-good baseline | A healthy machine's signatures stored and compared | EEPROM or SD | Medium |
| 15 | Run-all with stop on a failed gate | Unattended diagnosis. Designed in [architecture/test-framework.md](architecture/test-framework.md); 1.8.0 has its smallest form, Diagnosis's run of all tests, which stops at the first FAIL | The test framework | High |

Ideas 3, 7, 11 and 14 were the same as rows of the sections above and are kept there: the
takeover rate and the `WAIT*` round trip in D, the Expansion Interface's writes in B, the
supply self-check in E.

Smaller ones, each an extension of something that is there:

- **Video > Test Screens > Looks wrong** names the video chain's parts to look at since
  1.8.0, said and not judged; it could make them suspects of a table that knows them.
- **The cassette loop** could feed the ledger. It does not: the cassette tests are
  experimental. The keyboard tester does since 1.6.0, through its Done page.
- **A parts table for Rev A.** Its model exists and passes the reference checks; Rev D and
  E have had one table since 1.8.0 (3,109 B of flash in the format 1.8.0 packs them in),
  and Rev A's waits for the next regeneration of the fault tables (TODO.md).
- **The interface's crystal** is listed as out of reach while its clock demonstrably runs
  at 40 Hz: it is not a part of the model. A fourth kind of evidence would say so.
- **After a swap that went with the chip** the other parts on the chip's line - in the
  DRAM example the ROMs and the data buffer - are named as cleared by the swap since 1.8.0,
  not as suspects. The tables cannot say so, and still count them: a table that knew the
  swap could clear them there.
- **An interface that gives no sign next to a Model I** is proposed as no interface, since
  memory at `8000` beside a Model I may be the board's own. HW Detection and Diagnosis say
  "memory above 16K, Target says no interface" since 1.8.0; nothing asks the interface
  itself yet.
- **Memory at `4000` asked on its own.** Target asks it only where memory answered at
  `8000`: a Rev A, D or E with a dead decoder input, a Z80 that does not run and no
  interface behind it is still "nothing", though its DRAM would answer.
- **The other lines in the trace.** The bench writes, and the comparison reads, the eight
  lines that make a cycle. A 16-channel analyser could have the low address byte as well,
  and say that the refresh walks the rows.

## Explicitly excluded

Recorded so they are not re-proposed. See
[constraints.md](constraints.md#13-things-that-simply-are-not-reachable).

| Proposal | Why not |
| --- | --- |
| Character generator ROM checksum | The chargen ROM is **not on the CPU bus.** Port 0xFF bit 7 only *selects* between A and B (`Cassette.cpp:355-370`); the ROM is addressed by the video circuitry. Verification is necessarily visual - which the existing `VideoTestScreensMenu` "All Characters" pattern already supports - or needs a probe on the video side |
| Clock frequency at the edge connector | `CLK` is not in the harness pin set at all. Possible only from the CPU socket |
| Harness-driven reset | `SYS_RES*` is read-only to the harness; it can observe the reset button but cannot pulse reset |
| Automated keyboard entry | `Keyboard` is read-only and the matrix is not reachable from the edge connector. The harness cannot type for the operator |
| Video timing and sync measurement | Not reachable from the bus; needs a probe on the video output |

## Suggested first slice

If the framework lands and only a handful of tests follow it, these have the best
value-to-effort ratio and between them exercise every part of the new machinery:

1. **Keyboard shadow-mirror check** - low effort, and validates the "add one new test"
   workflow end to end including the expected-aliasing trap.
2. **Unused-region determinism** - low effort, catches a real fault class nothing
   currently looks for.
3. **AVR self-Vcc check** - low effort, no hardware, and improves confidence in every
   other result.
4. **TEST\* takeover corruption rate** - tells the operator whether run-all can be trusted
   on this machine, which is a prerequisite for trusting run-all at all.

Of these, the keyboard's mirrors are read into one probe and the unused region is shown,
not judged, since 1.6.0 (HW Detection): what is left of the first two is a verdict. The
AVR self-Vcc check and the corruption rate are open.

EI RAM was on this list; it was built in 1.2.0, and proves the reuse of the suite with a
third table of chips.
