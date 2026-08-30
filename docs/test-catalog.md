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

## A. Address decode and chip select

The gap this fills: the memory suites test *cells*, not *decoders*. A machine whose
address decoding is broken can pass a DRAM test on the region that does respond while
silently mirroring or dropping others.

| Test | Fault caught | Prereq | Roles | Effort |
| --- | --- | --- | --- | --- |
| Keyboard shadow-mirror check | Partial A8/A9 decode fault, invisible to "does the keyboard work" testing | `TEST*` | Edge, CPU socket | **Low** |
| Region boundary walk | Off-by-one decode faults at 0x2FFF/0x3000, 0x37DF/0x37E0, 0x3FFF/0x4000 | `TEST*` | Edge, CPU socket | Low |
| MMIO chip-select isolation (0x37E0-0x37FF) | Decode logic bleeding writes across drive-select, cassette-select, printer, and FDC ranges - a classic intermittent-glitch cause | `TEST*` | Edge, CPU socket | Low-medium |
| Unused-region determinism (0x3000-0x37DF) | Bus driver contention. A floating bus should read *stable*, repeatable garbage; per-read randomness means something is fighting for the bus | `TEST*` | Edge, CPU socket | **Low** |
| ROM write-protect check | ROM socket or decode fault allowing writes into what should be read-only | `TEST*` | Edge, CPU socket | Low |
| EI decode overlap | An EI decoder claiming ranges the mainboard already claims - miswiring or a bad decode PROM | `TEST*`, EI attached | EI standalone (cleanest), edge with EI inline | Medium |

**The correctness trap.** The keyboard is *intentionally* shadowed three times at
0x3900-0x3BFF (`Model1.cpp:132`), and decodes A0-A7 as one-hot row selects with 0x38FF
reading all rows OR'd together (`Keyboard.cpp:11-12`). A naive aliasing detector reports
every legitimate mirror as a decoder fault. **The expected shadow map must be encoded in
the test**, and this is the single most likely way to ship a test that produces confident
nonsense.

The library's existing address predicates (`isROMAddress`, `isUnusedAddress`,
`isMemoryMappedIOAddress`, `isKeyboardAddress`, `isVideoAddress`, `isSystemAddress`,
`isLowerMemoryAddress`, `isHigherMemoryAddress`) already encode the region map and should
be the basis for the boundary walk rather than fresh constants.

## B. Expansion Interface

The gap this fills: there is currently **no EI code anywhere in the repository.** Also
note that `Model1::readIO`/`writeIO` are implemented but called nowhere in the
application, so the port-access path needs bring-up verification before the RS-232 work
depends on it.

| Test | Fault caught | Prereq | Roles | Effort |
| --- | --- | --- | --- | --- |
| EI presence probe | Gates everything else. Distinguishes "an EI is attached and answering" from a floating bus | `TEST*` | Edge, loop-through, EI standalone | Low |
| EI RAM (0x8000-0xFFFF) | Failed expansion RAM, **named down to the IC** | `TEST*`, EI attached | Edge with EI, EI standalone | **Low** |
| RS-232 register decode (0xE8-0xEB) | Dead or misconfigured TR-1602; wrong baud or framing settings | `TEST*` | Edge with EI | Low-medium |
| RS-232 loopback | Faulty line drivers or receivers, end to end | DB25 loopback plug | Wire side | Medium |
| WD1771 register sanity (0x37EC-0x37EF) | Dead, wrong, or unsoldered FDC - **without needing a drive attached** | `TEST*`, EI attached | Edge with EI, EI standalone | Medium |
| Printer port handshake (0x37E8) | Bad strobe/busy handshake timing | `TEST*`, EI attached | Edge with EI | Medium |
| 40 Hz real-time clock tick count | Dead RTC oscillator or divider - shows up to the user as broken timing software | EI attached, observe `INT*` | Edge with EI | Low-medium |
| Loop-through versus edge signal diff | EI buffer faults, by running the same tests at both positions and comparing | `TEST*` | Both, sequentially | Low |

**EI RAM is the best evidence the framework design is right.** It is
`runSpecializedTest(0x8000, length, eiIcRefs)` - a third `icRefs[]` array and a different
address range, reusing all 19 algorithms and the failing-bit-to-IC mapping with no new
algorithm code. Pull the actual IC designators from the `Expansion_Interface_C`/`_D` KiCad
sources before implementing.

**RS-232 register decode should be ported, not written.** `include/ports_th.cpp:187-270`
already decodes 0xE8 status (RXD, RI, CD active-low, DSR, CTS), 0xE9 sense switches (word
length, stop bits, parity, baud), 0xEA UART status (parity error, framing error, overrun,
TBMT, data ready), 0xEB RX data, and carries the baud lookup table
`{110, 150, 300, 600, 1200, 2400, 4800, 9600}`. That tree is dead and not compiled, but
this is the only RS-232 code in the repository and it represents real reverse-engineering
effort.

## C. Z80 CPU exercising

Blocked on the master-mode driver core described in
[architecture/roles-and-modes.md](architecture/roles-and-modes.md). Recorded now because
the payoff is large and it should shape that driver's requirements.

| Test | Fault caught | Prereq | Roles | Effort |
| --- | --- | --- | --- | --- |
| **CPU substitution smoke test** | Answers "is my Z80 bad?" definitively | Z80 hat built, master-mode core | CPU socket only | High (the core is the cost) |
| Instruction-set exerciser | Faults that only appear under realistic instruction-fetch patterns rather than flat read/write loops | Same core | CPU socket only | High (shared cost) |
| Refresh-cycle generation self-check | Validates the driver's own refresh generation before anything else in this role is trusted | Same core | CPU socket only | Medium |

**The substitution test is the flagship and deserves its framing.** Pull the Z80, install
the hat, and re-run the existing DRAM, VRAM, and ROM tests *unchanged*. If they now pass,
the Z80 was the fault; if they still fail, it was not. That converts a speculative parts
swap into a definitive answer, and it costs no new test code at all - only a `roleMask`
that admits `CPU_SOCKET`.

There is a second, quieter benefit: because master mode is immune to the TEST\* takeover
flaw, running the existing suite from the CPU socket is also the most *reliable* way to
execute it.

## D. Signal and timing integrity

Distinct from the existing `SignalOscilloscope` and `SignalGenerator`, which are manual
inspection tools. These are automated and produce a verdict.

| Test | Fault caught | Prereq | Roles | Effort |
| --- | --- | --- | --- | --- |
| **TEST\* takeover corruption rate** | Quantifies this machine's actual takeover reliability | `TEST*` | Edge | **Low-medium** |
| RAS/CAS/MUX ordering sanity | Grossly wrong ordering, stuck lines, badly out-of-spec mux delay | Passive read | Edge | Medium-high |
| WAIT-state round trip | Broken wait-state generation or handling | `TEST*` | Edge, CPU socket | Medium |
| Crosstalk matrix | Adjacent-line coupling | `TEST*` | Edge | Medium (repair, not new) |
| Clock presence and frequency | Dead or off-frequency clock | **CPU socket only** | CPU socket | Medium |
| Reset propagation | Reset button or reset circuit faults | Operator interaction | Edge | Already exists |

**The takeover corruption-rate test is unusually high-leverage for its cost.** It repeats
TEST\* acquisition against a known pattern and counts corruption, turning the generic
"70-80%" from `TESTMod.md` into a *measured, per-machine number*. That number then
qualifies every other result: it tells the operator whether run-all can be trusted on this
specific machine, and it gives a hard before-and-after measurement for anyone deciding
whether to perform the TESTMod hardware fix.

**Crosstalk should be revived, not rewritten.** `verifyUnifiedCrosstalk()` already exists
in `DiagnosticConsole.cpp` - a 36-signal matrix, several hundred lines - but is commented
out at both its call site and its report site with "Too many issues. There is something
wrong here". Debugging it is very likely cheaper than writing a parallel implementation,
and the suspicion is that it shares a root cause with the RAS/CAS/MUX timing limits below.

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

| Test | Why it earns a place | Prereq | Effort |
| --- | --- | --- | --- |
| **AVR self-Vcc check** | Stops the harness blaming the Model I for its own brownout. Uses the AVR's internal bandgap reference - no new hardware | None | **Low** |
| Boot-time-to-ready benchmark | A slow boot is a classic *early* symptom of marginal RAM, ROM, or decode, before it becomes a hard failure | Reuses existing VRAM reads | Low |
| **Cold-versus-warm differential** | Catches thermally intermittent faults, which are the hardest class to diagnose by hand | Result persistence | Medium |
| Keyboard ghosting and rollover | Matrix diode or trace faults that single-key testing misses | `TEST*` | Low-medium |
| Model I power rail measurement | Age-related supply sag under load | **New hardware** - a divider tap | Medium |

**The cold-versus-warm differential ties the whole design together.** Run the suite at
power-on, run it again after a 10-15 minute soak, and diff. It cannot exist without the
result persistence described in
[architecture/test-framework.md](architecture/test-framework.md#result-persistence) - which
is the strongest practical argument for building that first, beyond tidiness.

The self-Vcc check is worth doing early for a different reason: it makes every other
result more trustworthy by ruling out the harness itself as the fault.

## Explicitly excluded

Recorded so they are not re-proposed. See
[constraints.md](constraints.md#13-things-that-simply-are-not-reachable).

| Proposal | Why not |
| --- | --- |
| Character generator ROM checksum | The chargen ROM is **not on the CPU bus.** Port 0xFF bit 7 only *selects* between A and B (`Cassette.cpp:234-245`); the ROM is addressed by the video circuitry. Verification is necessarily visual - which the existing `VideoTestScreensMenu` "All Characters" pattern already supports - or needs a probe on the video side |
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
5. **EI RAM** - proves the `runSpecializedTest` reuse claim with a third IC-reference
   array.
