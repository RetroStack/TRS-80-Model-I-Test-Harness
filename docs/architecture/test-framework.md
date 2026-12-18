# Test Framework

**Maturity: Ready to build** - on the OLED builds once the static RAM it needs has been
found there ("SRAM budget" below). Designed against verified code; no dependency on an
unresolved spike. Run-all is built in its smallest form (1.8.0, "As built").

Prerequisite reading: [../constraints.md](../constraints.md).

## The problem

Three requested features look like three features, but they are three *views* of one
missing abstraction:

1. Boot diagnostics - run a fixed critical subset at power-on.
2. Individual selection - browse and run any single test.
3. Run-all - execute everything in sequence and produce one report.

Part of this exists. The boot chain runs Target, Bus Check and HW Detection; every test is
in a menu, the DRAM, VRAM and EI Single menus run one algorithm, and Diagnosis opens the test
the ledger asks for and comes back to it. Results leave their screens: `Globals` keeps one
`TestOutcome` per `TestArea` (`setLastOutcome()`: the menus' marks and the report) and the
probes each test noted (`recordEvidence()`, `ProbeEvidence.h`), from which the ledger works
out which parts are cleared and which test decides most (`Diagnosis::nextTest()`).

What is missing is the framework, because a test is still not a thing apart from its
screen. `RAMTestSuiteConsole` is the UI (a `ConsoleScreen`), the navigation (`actionTaken`
returns the next screen) and the run (`_executeOnce()` runs it inline): an orchestrator has
nothing to call. Run-all exists since 1.8.0 in a minimal form that needs none of it - the
fallback path below, through Diagnosis - see "As built (1.8.0)".

## As built (1.8.0)

Run all is a mode of Diagnosis, not an orchestrator screen: the "automatic except for a few
pauses" of the migration below, with every test on its fallback path. `RunAll.h` holds the
decision and the stored run, host-tested (`test/test_run_all`); `DiagnosisConsole` and
`Globals` hold the rest.

- **Order and registry.** No descriptor table: the order is the ledger's
  (`Diagnosis::nextTest()`, the suite it offers in its place), the "test" is a `TestArea`,
  and the screen is the one RIGHT opens (`DiagnosisConsole::_openNext()`). The seven areas
  from Bus Check to EI RAM run by themselves; Keyboard and EI Writes are the operator's.
- **Chaining.** SELECT on the ledger's page, with TESTMod Yes, sets the run going
  (`Globals`' `RunAll::Run`, 2 bytes: where it is, and a bit per area whose verdict landed in
  it); with TESTMod No or Unknown it is refused (`RunAll: refused, TESTMod is not Yes`).
  Diagnosis opens the next test as RIGHT does. A verdict lands through
  `GlobalsClass::setLastOutcome()`, the one place every test keeps one (`RunAll::land()`);
  the sketch's `loop()` then turns the test's page into a countdown
  (`runAllForward()`: the library's `ConsoleScreen::setAutoForward()`, the bar, "Hold
  M:Stop") whose end is the test's own MENU, `backToDiagnosis()`. A RAM suite asks for its
  start itself where a run opened it; a page of results turns after its time as well
  (`resultsPaging()`).
- **Stop rules** (`RunAll::decide()`): the first FAIL, a run MENU stopped (ABORTED) or MENU
  on a test's page, nothing left to ask, a test that needs the operator, an area that has
  had its verdict in this run - and, applied by Diagnosis after them, the held-line gate,
  whose second press a run never gives. Each stop is one line in the log, `RunAll: stopped
  at DRAM Tests (fail)`, and the page's last line.
- **Persistence** - this design's "Result persistence" - by what exists: each verdict lands
  in the results the store keeps (`StoredResults.h`, written by `storeChanges()` as it lands,
  with the bus let go), and the run beside it in EEPROM at `0040`
  ([roles-and-modes.md](roles-and-modes.md#eeprom-layout)). After a reset Diagnosis offers to
  continue it: RIGHT restores the results and goes on from the test the ledger names, which
  is the one the reset cut short.
- **The report**: `Report: runAll=<idle|running|done|stopped-<why>> testMod=<Yes|No|Unknown>`.

What stays design: the descriptor table and test bodies apart from their screens, a run of
a chosen set, a run of tests the ledger does not ask for (the cassette suite, Signal Gen),
`TestResultRecord` and its history, progress as "test N of M" and an estimate of the time,
one report of the run apart from the log, and SD.

## The mechanism

Split into three layers. The important property is that **layer 1 already almost
exists**, so this is mostly a re-shaping rather than a rewrite.

| Layer | What it is | Status |
| --- | --- | --- |
| 1. Test body | A plain callable. No `Screen` dependency beyond `Print&` for output. | The algorithms are there (`RamTests.h`, no screen in them). The run around them, `RAMTestSuiteConsole::runSpecializedTest()`, is not: see "Reuse, not replacement" |
| 2. Test shell | The existing `ConsoleScreen` subclasses, for standalone human use | Unchanged |
| 3. Orchestrator | A new screen that calls layer-1 bodies and accumulates results | New |

### Descriptor table

The registry lives in PROGMEM - flash has more room than SRAM, though since 1.2.0 not much
of either (the figures are in [../README.md](../README.md#build-footprint)).

```cpp
typedef TestResultRecord (*TestBodyFn)(Print& out);

struct TestDescriptor {          // PROGMEM: 0 bytes of SRAM per entry
  const __FlashStringHelper* name;
  uint8_t  area;                 // a TestArea (test_types.h), or one added to it: Z80, SIGNAL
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

### On what exists

Run-all reports into the model that is there, so that nothing has two places:

- `TestDescriptor::area` is a `TestArea` (`test_types.h`) where one exists; an area
  without one (Z80, signal) is added to it, not kept beside it. Sixteen fit: the ledger and
  a swap keep a bit per area in 16-bit masks (`SwapCheck::bitOf()`). Nine are used since
  1.6.0; the cassette suite, which records no evidence, is the tenth `TestArea`. An area
  that records evidence goes before `CASSETTE` (the `static_assert`s in `test_types.h`).
- An orchestrated run records what a run from its menu records: `setLastOutcome()` for its
  area, and its probes through `Globals.recordEvidence()`, so that the menus' marks, the
  report and the ledger see it. `TestResultRecord` adds only what an outcome cannot say:
  skipped, aborted, the error count.
- The order of a run can be the ledger's: `Diagnosis::nextTest()` already names the test
  that decides most of what is still open.

`TestOutcome { PASS, FAIL, INCONCLUSIVE }` exists (`test_types.h`) and every test rolls
its findings up into it. `TestVerdict` adds the three states that are not the outcome of a
test. Today those are words in the log (`RESULT SKIPPED`, `RESULT ABORTED`), and `Globals`
keeps one result per test area: an outcome, `SKIPPED`, `ABORTED`, or none (since 1.8.0;
`keptOf()` in `test_types.h`), which the report writes and every other reader takes as
none.

`SKIPPED` and `ABORTED` both matter: a report that silently omits what it did not run is
the failure mode the current diagnostic already had to be fixed for once.

Six states do not fit two bits. Where verdicts are persisted
([roles-and-modes.md](roles-and-modes.md#eeprom-layout)) a test takes a nibble, which also
leaves room for a seventh state, "blocked by a failed prerequisite", that
[ei-test-design.md](ei-test-design.md) needs and this enum does not have yet.

## Incremental migration, and why it is not a rewrite

The single biggest risk to this design is that **existing tests cannot be called as
synchronous functions.** Verified examples:

- `CassetteTestSuiteConsole::_executeOnce()` used to open with a literal `while (true)`
  spin waiting for a button. Since 1.1.0 its start prompt is a phase of the screen and the
  run is a synchronous call from `loop()`, as in the RAM suites.
- `RAMTestSuiteConsole::_executeOnce()` (one screen class for the three memories since
  1.7.0) does not run anything: it shows what is about to be tested and waits for a start
  press. The run is a separate synchronous call, `_runSuite()`, made from
  `RAMTestSuiteConsole::loop()`. (Until 1.1.0 the suites ran themselves, after a
  `delay(5000)`.)
- `RAMTestSuiteConsole::runSpecializedTest()` holds `TEST*` across all 19 passes.

Demanding that all ~20 screens be refactored before any of this ships would stall the
work. The `run` / `fallbackScreen` pair avoids that:

- The table lists **every** test from day one, extracted or not.
- Where `run != nullptr`, the orchestrator calls it directly and chains automatically.
- Where `run == nullptr`, the orchestrator navigates to `fallbackScreen()` exactly like
  normal navigation today, and resumes when the operator returns.

Run-all therefore degrades from "fully automatic" to "automatic except for a few pauses",
and each screen is converted one at a time. The registry ships before the refactor
finishes, and the refactor has a visible, incremental payoff.

**A blocking spin was also a bug in its own right.** A `while (true)` in the diagnostic's
abort path never called `M1Shield.loop()`, so buttons were dead and only a power cycle
escaped; the cassette suite had the same shape. Both are gone since 1.1.0. What remains
blocking are the runs themselves, which sample MENU at checkpoints (see "Progress and
abort").

## Reuse, not replacement

`RAMTestSuiteConsole` is the most valuable asset in the tree and must not be rewritten.
It already:

- implements 12 memory algorithms, run as 19 passes (march C, march SS, march LA, walking
  ones and zeros, moving inversions, read-destructive, address uniqueness, retention, and
  more), and can run the passes of one algorithm alone (`RamTests::PassSet`);
- is parameterised by `(start, length, bank table, tested bits)`, so it is address-range
  agnostic. The bank table (`RamIcNames::RamBankInfo`, in flash) names the eight ICs of each 16 KB bank;
- counts wrong bits per bank (`RamTests::BankTotals`) and an overall total;
- **maps a failing bit to a physical IC reference**, so it names the chip to replace.

That last property is the harness's best diagnostic feature and the reason this framework
adapts to it rather than the reverse.

**What layer 1 still needs.** `runSpecializedTest()` returns nothing and reports as it goes:
the line of each pass, the progress bar, the LED, the summary and the log are all written
from inside it, through the console it is a member of. To be a test body it has to return
a `TestResultRecord` and send that output through a small sink - or take a
`ConsoleScreen&` - so that the orchestrator can show it its own way. That touches the run
loop and the summary. It touches none of the algorithms, and `runSpecializedTest()` keeps
its signature.

Evidence that the seam is in the right place: Expansion Interface RAM needed two more
entries in the DRAM bank table and no new algorithm code at all. The algorithms themselves
are in `RamTests.h`, templated over the memory they run on, and are tested on the host
against a model of the Model I's memory (`test/test_ram_tests`).

## SRAM budget

How much static data each build takes, and the budget CI holds it to, is kept in one place:
[../README.md](../README.md#build-footprint). What is left is not free: it is shared by
the heap and the stack. The open screen, the strings a menu copies and the two buffers of
a formatted log line all come out of it.

| Item | Size | Notes |
| --- | --- | --- |
| `TestResultRecord log[64]` | 320 B | caps run-all history at 64 entries |
| Orchestrator run state | ~16 B | index, count, filter mask, aggregate tallies |
| Role/mode singleton | ~16 B | current role, unit id, capability cache |
| Descriptor table | **0 B** | PROGMEM; 80 entries x 12 B = 960 B of flash |
| **Total new steady-state** | **~350 B** | more than the OLED builds have left of their 3,830 B budget |

So the framework as drawn here does not fit every build: on the two OLED builds, whose
budget leaves room for their 1 KB frame buffer, the static RAM it needs has to be found
first - a smaller history, or something that moves to flash. Two more rules follow from the
budget rather than from taste:

- The orchestrator must call test bodies as **flat function calls**. The existing chain
  is already `M1Shield::loop()` -> the screen's `loop()` -> `ConsoleScreen::loop()` ->
  `_executeOnce()`, and for a RAM run the screen's `loop()` -> `_runSuite()` ->
  `runSpecializedTest()` -> `_runPass()` -> the algorithm. That is deep for a part with no
  stack-overflow detection. Do not add another dispatch layer.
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
suite's console samples MENU in that call, and `runSpecializedTest()` leaves its loop over the
19 passes (`RamTests::PASSES`) when a stop was asked for. The latency is one phase: seconds
on 48 KB, which is why the screen says "hold MENU". The run then reports `ABORTED`, never a
verdict. The bus-verification loops have no such checkpoint yet.

## Open questions

- Exact `area` and `flags` bit assignments - deferred until the catalog stabilises.
- Whether the log should be a ring buffer at 64 entries or grow into SD-backed storage
  once the SD plumbing exists.
- Settled: abort checkpoints read the level of the pin (`M1Shield.isMenuPressed()`,
  `menuHeld()` in `Buttons.h`), which works while `loop()` is not being pumped. A tap
  between two checkpoints is not seen, so the screens say "Hold M".
