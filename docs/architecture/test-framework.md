# Test Framework

**Maturity: Ready to build.** Designed against verified code; no dependency on an
unresolved spike.

Prerequisite reading: [../constraints.md](../constraints.md).

## The problem

Three requested features look like three features, but they are three *views* of one
missing abstraction:

1. Boot diagnostics - run a fixed critical subset at power-on.
2. Individual selection - browse and run any single test.
3. Run-all - execute everything in sequence and produce one report.

Today none are possible in general, because a test is not a thing. It is fused into the
screen that draws it. `DRAMTestSuiteConsole` is simultaneously the UI (a `ConsoleScreen`),
the navigation (`actionTaken` returns `new DRAMMenu()`), and the algorithm
(`_executeOnce()` runs it inline). That fusion is exactly why `TestSuiteResult`, a struct
with one result per RAM test pass, was declared and never instantiated (removed in 1.1.0,
see git history): there is no seam through which a result could escape a screen.

## The mechanism

Split into three layers. The important property is that **layer 1 already almost
exists**, so this is mostly a re-shaping rather than a rewrite.

| Layer | What it is | Status |
| --- | --- | --- |
| 1. Test body | A plain callable. No `Screen` dependency beyond `Print&` for output. | `RAMTestSuiteConsole::_runAndEvaluate()` is ~95% of the way there |
| 2. Test shell | The existing `ConsoleScreen` subclasses, for standalone human use | Unchanged |
| 3. Orchestrator | A new screen that calls layer-1 bodies and accumulates results | New |

### Descriptor table

The registry lives in PROGMEM - flash is comfortable at 44%, SRAM is not.

```cpp
typedef TestResultRecord (*TestBodyFn)(Print& out);

struct TestDescriptor {          // PROGMEM: 0 bytes of SRAM per entry
  const __FlashStringHelper* name;
  uint8_t  area;                 // DRAM, VRAM, ROM, ADDR_DECODE, EI, Z80, SIGNAL, CASSETTE
  uint16_t roleMask;             // physical positions that support it (see roles-and-modes.md)
  uint16_t flags;                // NEEDS_TEST_SIGNAL, NEEDS_SD, DESTRUCTIVE, INTERACTIVE
  TestBodyFn run;                // nullptr if not yet extracted from its screen
  Screen* (*fallbackScreen)();   // used when run == nullptr
  uint8_t  estSeconds;           // for run-all time estimates
};
```

All three views are filters over this one table:

- **Boot diagnostics** - entries whose `flags` carry a boot-critical bit, in table order.
- **Individual selection** - a `MenuScreen` built by filtering on `area`.
- **Run-all** - iterate the whole table, skipping entries whose `roleMask` excludes the
  current role and whose `flags` demand unavailable resources.

### Result record

```cpp
enum class TestVerdict : uint8_t {
  NOT_RUN, PASS, FAIL, INCONCLUSIVE, SKIPPED, ABORTED
};

struct TestResultRecord {        // 5 bytes
  uint8_t     testId;            // index into the PROGMEM descriptor table
  TestVerdict verdict;
  uint8_t     primaryErrorCode;  // failing bit, IC index, or subsystem code
  uint16_t    errorCount;
};
```

`INCONCLUSIVE` already exists in spirit - `DiagnosticConsole.cpp` defines
`enum class TestOutcome { PASS, FAIL, INCONCLUSIVE }` locally and rolls it up into a
three-state verdict. That enum should be promoted to a shared header rather than
duplicated.

`SKIPPED` and `ABORTED` are new and both matter: a report that silently omits what it did
not run is the failure mode the current diagnostic already had to be fixed for once.

## Incremental migration, and why it is not a rewrite

The single biggest risk to this design is that **existing tests cannot be called as
synchronous functions.** Verified examples:

- `CassetteTestSuiteConsole::_executeOnce()` opens with a literal `while (true)` spin
  waiting for a physical button press before tests begin.
- `DRAMTestSuiteConsole::_executeOnce()` and `VRAMTestSuiteConsole::_executeOnce()` do not
  run anything: they show what is about to be tested and wait for a start press. The run
  is a separate synchronous call, `_runSuite()`, made from `RAMTestSuiteConsole::loop()`.
  (Until 1.1.0 they ran the suite themselves, after a `delay(5000)`.)
- `RAMTestSuiteConsole::_runAndEvaluate()` holds `TEST*` across all 19 algorithms.

Demanding that all ~20 screens be refactored before any of this ships would stall the
work. The `run` / `fallbackScreen` pair avoids that:

- The table lists **every** test from day one, extracted or not.
- Where `run != nullptr`, the orchestrator calls it directly and chains automatically.
- Where `run == nullptr`, the orchestrator navigates to `fallbackScreen()` exactly like
  normal navigation today, and resumes when the operator returns.

Run-all therefore degrades from "fully automatic" to "automatic except for a few pauses",
and each screen is converted one at a time. The registry ships before the refactor
finishes, and the refactor has a visible, incremental payoff.

**Note the blocking spin is also a latent bug in its own right.**
The abort path in `DiagnosticConsole::_executeOnce()` documents that a previous
`while (true)` never called
`M1Shield.loop()`, so buttons were dead and only a power cycle escaped. The same shape is
still live in `CassetteTestSuiteConsole`. Extracting it is worth doing on those grounds
alone.

## Reuse, not replacement

`RAMTestSuiteConsole` is the most valuable asset in the tree and must not be rewritten.
It already:

- implements 19 memory algorithms (march C, march SS, march LA, walking ones and zeros,
  moving inversions, read-destructive, address uniqueness, retention, and more);
- is parameterised by `(start, length, bank table, tested bits)`, so it is address-range
  agnostic. The bank table (`RamBankInfo`, in flash) names the eight ICs of each 16 KB bank;
- counts wrong bits per bank (`RamTests::BankTotals`) and an overall total;
- **maps a failing bit to a physical IC reference**, so it names the chip to replace.

That last property is the harness's best diagnostic feature and the reason this framework
adapts to it rather than the reverse.

The only change needed at layer 1 is that `_runAndEvaluate()` should **return** its
accumulated result instead of discarding it. `runSpecializedTest()` stays as it is.
Evidence that the seam is in the right place: Expansion Interface RAM needed two more
entries in the DRAM bank table and no new algorithm code at all. The algorithms themselves
are in `RamTests.h`, templated over the memory they run on, and are tested on the host
against a model of the Model I's memory (`test/test_ram_tests`).

## SRAM budget

Baseline is 3,712 bytes used of 8,192, leaving ~4,480 bytes.

| Item | Size | Notes |
| --- | --- | --- |
| `TestResultRecord log[64]` | 320 B | caps run-all history at 64 entries |
| Orchestrator run state | ~16 B | index, count, filter mask, aggregate tallies |
| Role/mode singleton | ~16 B | current role, unit id, capability cache |
| Descriptor table | **0 B** | PROGMEM; 80 entries x 12 B = 960 B of flash |
| **Total new steady-state** | **~350 B** | under 10% of free SRAM |

Two rules that follow from the budget rather than from taste:

- The orchestrator must call test bodies as **flat function calls**. The existing chain
  is already `Screen::loop()` -> `ContentScreen::loop()` -> `ConsoleScreen::loop()` ->
  `_executeOnce()`, which is deep for a part with no stack-overflow detection. Do not add
  another dispatch layer.
- The registry-driven menu allocates through `MenuScreen`'s malloc path
  (see [constraints.md](../constraints.md#10-no-malloc-is-already-false)). Measure free
  heap across long sessions with repeated menu entry and exit, rather than assuming.

## Result persistence

This is the requirement most easily under-specified, and the TEST\* arithmetic in
[constraints.md](../constraints.md#1-the-test-bus-takeover-flaw) is why it cannot be:
an unattended run on an unmodified machine is more likely than not to be interrupted by a
crash or a target reset.

Therefore:

- **Write each result as the test completes**, not at the end of the run. A crash costs
  at most one result.
- **The run must be resumable** - on restart, offer to continue from the first `NOT_RUN`
  entry.
- The report must distinguish "passed", "failed", "skipped because the role does not
  support it", "skipped because a resource was missing", and "not reached".
- The report should record whether the TESTMod hardware fix is present, because it
  changes how much the run can be trusted.

Persisting to SD (the card and library support already exist and are unused) also unlocks
before-and-after comparison across a repair, and the cold-versus-warm differential run in
[../test-catalog.md](../test-catalog.md).

## Progress and abort

**Progress** reuses `setProgressValue()` unchanged. The orchestrator additionally tracks
"test N of M" and maps each test's own 0-100 into a slice of the overall bar. `estSeconds`
gives a remaining-time estimate.

**Abort** deserves an explicit scope limit. The loops that read and write - tight `for`
loops around `Model1.readMemory()` and `writeMemory()` - do not check for input, and they
should not: their timing matters. Threading an abort check through them is exactly the
invasive change this design is trying to avoid.

What exists since 1.1.0 is **abort at phase boundaries.** A RAM algorithm announces each of
its phases with `Io::step()`, and a `false` from it ends the pass there (`RamTests.h`). The
suite's console samples MENU in that call, and `_runAndEvaluate()` leaves its loop over the
19 passes (`RamTests::PASSES`) when a stop was asked for. The latency is one phase: seconds
on 48 KB, which is why the screen says "hold MENU". The run then reports `ABORTED`, never a
verdict. The bus-verification loops have no such checkpoint yet.

## Open questions

- Exact `area` and `flags` bit assignments - deferred until the catalog stabilises.
- Whether the log should be a ring buffer at 64 entries or grow into SD-backed storage
  once the SD plumbing exists.
- `M1Shield`'s button debounce interaction with abort checkpoints has not been verified
  in detail; confirm `wasMenuPressed()` behaviour when `loop()` is not being pumped.
