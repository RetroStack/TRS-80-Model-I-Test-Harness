# Harness Roles, Modes, and Multi-Unit Coordination

**Maturity: Design ready.** The role model and gating are implementable now. Several
roles need hardware that does not exist yet, and the multi-unit section is a
specification only - by decision, the shape is settled now and the transport is built
later.

Prerequisite reading: [../constraints.md](../constraints.md).

## The organising axis

The natural framing is "six connectors the harness can plug into". That framing is
misleading, because it hides the distinction that actually determines the low-level
driver: **which side of the CPU relationship the harness is playing.**

| | Peripheral mode | Master mode |
| --- | --- | --- |
| Is a live Z80 present? | Yes, running | No - removed or absent |
| How the bus is obtained | Request it with `TEST*` | Owned continuously; nothing to negotiate with |
| Subject to the TESTMod flaw | **Yes** | **No** |
| Who refreshes DRAM | Harness while it holds the bus, CPU otherwise | Harness, always |
| Status | Built, in use today | Not built |

This distinction carries real weight. The TEST\* takeover flaw
([constraints.md](../constraints.md#1-the-test-bus-takeover-flaw)) is the single largest
threat to unattended operation, and **master mode is immune to it** - there is no CPU to
race. A CPU-socket harness does not merely add Z80 tests; it removes the reliability
ceiling from every test that already exists.

## The positions

| Position | Mode | What becomes testable | What becomes impossible | Hardware status |
| --- | --- | --- | --- | --- |
| **Edge connector** (today's default) | Peripheral | Everything the app does now: ROM, DRAM, VRAM, keyboard, cassette, bus integrity | Testing the Z80 itself; anything needing the CPU out of the way | Built and in use |
| **CPU socket** (Z80 removed) | Master | All of the above, but **immune to the TEST\* flaw**; plus Z80 exerciser tests that cannot exist otherwise; plus `CLK`, which is unreachable elsewhere | Testing the customer's own Z80 - it has been removed | `Arduino_Z80_Hat` exists as KiCad only. Needs assembly **and** a master-mode driver core, which is the real cost |
| **Expansion Interface, EI detached from the Model I** | Master | EI address decode, FDC registers, RS-232 registers, EI RAM, the real-time clock - all in isolation, with no Model I decode logic to confound results | Anything needing the Model I itself: video, keyboard | Software only, sharing the master-mode core with CPU socket |
| **Loop-through** (the EI's internal expansion connector) | Peripheral | Whatever the edge connector tests, but through the EI's own buffers - which is exactly how you isolate an EI buffer fault from a mainboard fault | Seeing the raw, unbuffered Model I bus; the EI transceivers are in the way | Connector is real (present in the `Expansion_Interface_C`/`_D` KiCad sources). Needs a cable, not new firmware architecture |
| **Serial, bus side** (ports 0xE8-0xEB) | Peripheral | TR-1602 UART status, sense switches, baud selection, RX data | Anything at RS-232 line level | Available today and unused. `Model1::readIO`/`writeIO` are implemented but called nowhere in the app |
| **Serial, wire side** (DB25) | Not on the bus at all | End-to-end loopback through the real UART and its line drivers | Nothing, but 5 V logic cannot touch RS-232 +/-12 V directly | Needs a level shifter - **or** sidestep it entirely with an off-the-shelf DB25 loopback plug and stay on the register side |
| **Disk connector** (FDC ribbon) | Drive emulation | Nothing with current hardware | Everything, for now | **Out of scope.** Real-time INDEX, STEP, TRACK00, and WRITE-GATE emulation at ~300 RPM is a Gotek/FlashFloppy-class problem - a separate future unit, not an extension of the M1Shield |

## How a test declares where it can run

Via the `roleMask` field on `TestDescriptor`
([test-framework.md](test-framework.md#descriptor-table)). The orchestrator skips any
test whose mask excludes the current role and records it as `SKIPPED` **with a reason**,
so the report distinguishes "did not apply here" from "did not run".

This is also what makes the CPU-socket substitution workflow work: the existing DRAM,
VRAM, and ROM tests simply declare that they support both `EDGE_CONNECTOR` and
`CPU_SOCKET`, and become reusable in master mode with no changes.

## Auto-detection: mostly not possible

It is tempting to detect the role automatically. Be honest about the limits:

- **Edge connector and the EI's own connector are electrically identical** from the
  harness's point of view - the same 40 pins, with different things wired on the far
  side. Nothing readable locally distinguishes them.
- **Loop-through is identical by construction.** It exists to present the same signals as
  what is downstream of it.
- **CPU socket is genuinely different** (a different physical connector and a different
  driver), so it can be known at build or configuration time rather than probed.

The one genuinely useful bit that *is* detectable: whether a live, responding ROM is
present, via `ROM::identifyROM()` and the existing checksum path. That distinguishes
"attached to a machine that answers" from "attached to a bare EI or to nothing" - which is
worth surfacing, because it catches the common setup error of a dead or unpowered target.

**Recommendation: operator-selected role, persisted like board revision already is in
`GlobalsClass`, with ROM presence used as a sanity check** that warns on an obvious
mismatch. Do not imply six-way auto-detection in the UI.

Note that `detectBoardRevision()` (`screens/HardwareDetectionConsole.cpp:60-72`) is still
a stub that always reports `UNKNOWN`. Board revision and harness role are independent
axes and should not be conflated.

## Multi-unit coordination

**Specification only.** Per the current decision, the role model and message set are fixed
now; the I2C transport is not implemented yet.

### Topology

**Star, not mesh.** One PRIMARY owns the SD card, the UI, and all decisions. N SECONDARY
units are addressed by it. Every use case below needs only one-to-one or one-to-many
command and response - never secondary-to-secondary - and a mesh of independent state
machines is a substantially harder problem for no gain.

### Transport

Two planes, because one transport cannot serve both needs.

**Control plane: I2C on pins 20/21.** Free, and `Wire` is already linked into the build
(see [constraints.md](../constraints.md#6-there-is-no-spare-hardware-uart)). Multi-drop,
addressable, short wiring. Addresses assigned from a small reserved block via a menu and
persisted in EEPROM, so no jumpers are needed.

```cpp
enum class MsgType : uint8_t { HELLO, SET_ROLE, ARM, READY, GO, RESULT, ABORT, PING };

struct HarnessMessage {   // 8 bytes; well inside Wire's 32-byte buffer
  uint8_t version;
  MsgType type;
  uint8_t payload[6];     // role mask, TestResultRecord, or test id + params
};
```

**Timing plane: shared observation, not messaging.** A `Wire` transaction costs on the
order of 100 us to 1 ms. A Z80 bus cycle at 1.77 MHz is about 565 ns. No message-passing
scheme closes a gap of two to three orders of magnitude, so **do not attempt
cycle-accurate coordination by sending messages.**

Instead, both units trigger independently off the *same physical bus signal* they can each
already observe - a `RAS*` edge, or a specific address decode. Synchronisation is achieved
by observing a shared reality rather than by one unit telling the other what to do.

`CR1`/`CR2` are **not** available as a sync strobe. They are the cassette remote
motor-control lines, already used by `CassetteTestSuiteConsole` and needed by program
injection (see [constraints.md](../constraints.md#12-the-two-cassette-apis-are-electrically-disjoint)).
If a dedicated hardware strobe is later required, use one of the genuinely free pins
(17 or 53).

Rejected transports, for the record: hardware UART (none spare); `SoftwareSerial`
(blocking, imprecise, and only pin 53 has a pin-change interrupt); SPI (already shared
between TFT and SD, and AVR slave mode is awkward here); wireless (right answer for
physically separated units later, but needs new hardware and blocks nothing now).

### TEST\* ownership is mandatory

The reviews were emphatic on this and it is worth stating as a hard rule:

> **Only one unit may assert `TEST*` at any time, and only after an explicit grant from
> the PRIMARY.**

Two units on the same bus both asserting `TEST*` is physical contention on real silicon,
not a software race. `ARM` / `GO` / `RELEASE` are message *names*; they are not by
themselves a mutual-exclusion protocol. The protocol must include an explicit,
single-owner token, and a unit must verify it holds the token before every acquisition.

Additionally: I2C inside a chassis with switching supplies, CRT flyback, and relay clicks
is workable but needs deliberate pull-up, grounding, and shielding discipline. Budget for
it rather than assuming a clean bus.

### What genuinely needs more than one unit

Three cases justify the whole feature, because a single unit cannot do them even in
principle:

1. **Correlating two ends of the same intermittent failure.** One unit at the CPU socket
   logging what it drove and received, and a second at the EI loop-through logging what
   the EI produced, capture both sides of a *single* fault event for later diff. A single
   unit occupies one position at a time and cannot reproduce a genuinely intermittent
   fault on demand to fake this with two sequential passes.
2. **Live-traffic cable and crosstalk verification.** The sibling `Arduino_Cable_Tester`
   already solves *static* continuity with the cable unplugged and nothing running. It
   cannot see crosstalk that only appears under real 1.77 MHz switching with a live CPU.
   That needs one unit driving real traffic at one end while a second, independent unit
   samples the far end at the same instants - structurally impossible for one unit to be
   bus master at one end and independent observer at the other end of the same cable.
3. **Validating multi-unit safety itself.** Deliberately having two units contend and
   confirming the arbitration is graceful rather than destructive. By definition this
   needs two independent originators, and it is the prerequisite trust-building exercise
   before recommending anyone run two units on one machine.

### Note on the CPU-socket plus EI observation case

Case 1 above requires the CPU-socket unit to genuinely act as a bus master: driving
refresh, honouring `WAIT*`, and generating correct read and write timing. That is a
richer signal set than the current edge-connector `TEST*` model implements, and the
`Arduino_Z80_Hat` pinout has not been reviewed against the existing `Model1LowLevel`
abstraction.

Treat `CPU_SOCKET` as **a separate hardware abstraction layer**, not merely another value
in the `roleMask`, until that review happens. Two specific unknowns to close first:
whether the hat sources `CLK` from the mainboard or generates its own, and how much of
the existing `Model1` code can be reused at all in master mode.
