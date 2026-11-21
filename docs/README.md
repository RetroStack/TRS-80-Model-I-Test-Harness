# TRS-80 Model I Test Harness - Design Documentation

Design notes for where this harness is going. These are working documents, not a
specification: the harness is under active development and breaking changes are
expected (see the top-level `README.md`).

## Why these documents exist

The harness today is a linear pipeline - `WelcomeConsole` -> `DiagnosticConsole` ->
`HardwareDetectionConsole` -> `MainMenu` - after which every test is reached by hand.
That structure cannot express three things we want:

1. Run a chosen individual test, on demand.
2. Run everything in one pass and produce a single report.
3. Know where the harness is physically plugged in, and cooperate with other units.

All three are blocked by the same missing abstraction: there is no first-class notion
of "a test" that exists independently of the screen that draws it. An earlier attempt
left a `struct TestSuiteResult` (one result per RAM test pass) that was declared and
never instantiated, because there is nowhere for a result to go once a screen closes.
It was removed in 1.1.0; `git log -S TestSuiteResult` finds it.

## Maturity legend

Each document carries a maturity tag. The tag is load-bearing: **nothing tagged Ready
to build may depend on an unresolved Spike.** Read it before trusting a document.

| Tag | Meaning |
| --- | --- |
| **As built** | Describes the firmware as it is. Kept in step with the code. |
| **Binding** | Established facts about the hardware and toolchain. Violating these breaks things silently. |
| **Ready to build** | Designed against verified code. Can be implemented as written. |
| **Design ready** | Shape is settled, but some parts need hardware that does not exist yet. |
| **Living backlog** | An evolving list. Entries are added and re-prioritised freely. |
| **Schematic-derived, unconfirmed** | Read off a schematic for hardware that has never been powered on. Structurally sound, but not one claim has been observed on a working board. |
| **Spike** | Research. Has an explicit go/no-go gate that must be passed before committing effort. |

## The documents

| Document | Maturity | What it covers |
| --- | --- | --- |
| [user-guide.md](user-guide.md) | As built | For whoever uses the harness: every screen, what it does to the Model I, how to read its results. |
| [troubleshooting.md](troubleshooting.md) | As built | Symptom, likely cause, what to do next. |
| [constraints.md](constraints.md) | Binding | Hardware and toolchain invariants every change must respect. **Read this first.** |
| [conventions.md](conventions.md) | Binding | How the firmware is written: screens, the words on the display, the format of the serial log. Binding for new code. |
| [architecture/test-framework.md](architecture/test-framework.md) | Ready to build | The test registry, result model, and orchestrator that unify boot diagnostics, single-test selection, and run-all. |
| [architecture/bus-acquisition.md](architecture/bus-acquisition.md) | Ready to build | Bus ownership as a scoped, verified, accounted resource - and why the acquisition count dominates run reliability. |
| [architecture/roles-and-modes.md](architecture/roles-and-modes.md) | Design ready | Physical positions the harness can occupy, capability gating, role selection and persistence, and the multi-unit coordination spec. |
| [reference/expansion-interface.md](reference/expansion-interface.md) | Schematic-derived, unconfirmed | Expansion Interface hardware reference: address decode, IC designators, bit-to-IC maps, connectors. |
| [architecture/ei-test-design.md](architecture/ei-test-design.md) | Schematic-derived, unconfirmed | Test designs for EI RAM, the floppy controller, the real-time clock, the printer port, and RS-232. |
| [spikes/reliable-bus-takeover.md](spikes/reliable-bus-takeover.md) | Spike | Whether the TEST\* flaw can be worked around without the hardware fix. Answers the screen-printer question. |
| [test-catalog.md](test-catalog.md) | Living backlog | Test opportunities across address decode, Expansion Interface, Z80 exercising, and signal/timing. |
| [spikes/program-injection.md](spikes/program-injection.md) | Spike | Loading programs from SD into the machine, by cassette replay and by direct bus write. |

## Reading order

- **Adding a test?** `constraints.md`, then `architecture/test-framework.md`, then find
  or add your entry in `test-catalog.md`.
- **Working on hardware or a new plug position?** `architecture/roles-and-modes.md`.
- **Touching anything timing-sensitive, the LED, or `Model1.begin()`?**
  `constraints.md` - several of its entries describe traps already present in the tree.
- **Looking for what is unfinished or was never ported from the old serial tool?**
  [`../TODO.md`](../TODO.md), the engineering backlog. `test-catalog.md` holds test ideas;
  the two do not overlap.

## Current state, in one page

Verified against the tree at the time of writing.

**Platform.** Arduino Mega 2560 plus the M1Shield, into the Model I 40-pin expansion
edge connector. Build is 115,802 bytes flash (44.2%) and 3,712 bytes SRAM (45.3%).
Flash is comfortable; **SRAM is the binding constraint.**

**Bus access.** `TEST*` is the only bus-takeover primitive. There is no
BUSRQ/BUSAK/HALT/RFSH/CLK access anywhere in the library. See `constraints.md` for why
this matters far more than it first appears.

**What exists.** Bus verification (`DiagnosticConsole`), 19 memory-test algorithms with
failing-bit-to-IC mapping (`RAMTestSuiteConsole`, reused by DRAM and VRAM), ROM
checksums and identification, a full 64x16 video mirror, a keyboard matrix tester,
content viewers, and a manual signal generator plus oscilloscope.

**What does not exist.** Any cross-subsystem result, any run-all, any port I/O beyond port
`0xFF` (the library's `Cassette` class reads and writes it through `Model1::readIO`/
`writeIO` for the video and cassette menus and the song player; no screen calls those two
directly and no other port has ever been touched), any Expansion Interface support, any SD
card use, any CAS or CMD parsing, and any FDC code.

**Experimental code.** The cassette test suite judges three loops through the cassette
cable (`CassetteChecks.h`) against limits derived from the circuit; it is offered only in a
build with `HARNESS_EXPERIMENTAL=1` until those have been confirmed on a machine. The bus
check's crosstalk test (`Crosstalk.h`) runs only in a build
with `HARNESS_EXPERIMENTAL=1`, until it has been confirmed on a known-good machine.

**Removed in 1.1.0.** The `include/` tree, the serial-driven tool this firmware replaced,
was dead and not compiled. Its RS-232 register decode is preserved in
[reference/expansion-interface.md](reference/expansion-interface.md#rs-232-registers), and
the things only it could do are listed in [`../TODO.md`](../TODO.md). The source is in
history: `git show 6fbd97b:include/<file>`.
