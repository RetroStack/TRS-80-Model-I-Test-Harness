# Bus Acquisition

**Maturity: Ready to build.** Everything here is arithmetic or straightforward code against
verified behaviour. The unproven mitigations live in
[../spikes/reliable-bus-takeover.md](../spikes/reliable-bus-takeover.md) and are deliberately
kept out of this document, because run-all must not be built on an unmeasured premise.

Prerequisite reading: [../constraints.md](../constraints.md), sections 1, 2 and 18.

## The idea

Since 1.1.0 every takeover goes through one guard, `BusScope` (`BusScope.h`), which is the
only caller of `Model1.activateTestSignal()`: every screen that takes the bus uses it. Two
places assert `TEST*` raw instead, without the library's refresh arming, because they work
on the pins themselves: the bus check and the signal generator. Both call `assertTestPin()`
(`BusScope.h`: the latch LOW with `Model1LowLevel::writeTEST(LOW)`, then the pin an output)
and let go with `releaseTestPin()`; `scripts/check.sh` rule 14 allows the raw writes in
`BusScope.h` alone. Each takeover asserts `TEST*` once. From 1.3.0 to 1.7.0 a `BusScope`
asserted it twice - a check of the pin, `testPinGoesLow()`, and then the library's call,
which since library 2.2.0 reads the pin back itself - so every acquisition below counted as
two rolls of the dice.
One screen, the video mirror, re-acquires about twice a second for as long as it is open
and live - the highest acquisition count of any screen. SELECT holds its picture and stops
the acquisitions, and on leaving it logs how many there were, and how many were refused.

Each acquisition is an independent roll of the dice described in
[constraints.md section 1](../constraints.md#1-the-test-bus-takeover-flaw). The guard knows
that `TEST*` was free and that the request was made. Since 1.8.0 it also reads `WAIT*`
before each takeover (`checkWaitBeforeTakeover()`), with the Mega's pull-up on, for about
50 us: LOW throughout, the Z80 is held in a wait state and does not let go of the bus. A
stock board's buffers let go regardless, so the bus is taken with a warning in the log and a
notification; where the main menu's TESTMod row says Yes, whose fix waits for the Z80's
grant, the takeover is refused (`Bus: not taken (<who>), WAIT* is LOW: the Z80 cannot let
go`). The bus check and the signal generator do not ask (TODO.md). The RAM tests, ROM
detection, hardware detection, EI Check, EI Writes, Port Scan and the keyboard test go
further and check the takeover against the ROM (see "What is built" below). Since 1.8.0 the
session's takeovers, refusals and canary verdicts are counted and the report carries them
("Accounting" below).

**Treat bus ownership as a first-class, budgeted, verified resource.** Three properties:

1. **Scoped** - acquisitions nest and are reference-counted, so a run performs as few as
   possible.
2. **Verified** - every acquisition is checked before results derived from it are trusted.
3. **Accounted** - the count of acquisitions and their failures is part of the run report.

## Why the count matters more than anything else

The probability a run completes without a bad takeover is `(1 - p)^N`, where `p` is the
per-acquisition failure rate (assumed 0.20-0.30: nothing has measured it,
[constraints.md section 1](../constraints.md#1-the-test-bus-takeover-flaw)) and `N` is the
number of acquisitions. `N` is the only term the firmware controls.

| p | N = 1 | N = 5 | N = 10 | N = 30 |
| --- | --- | --- | --- | --- |
| 0.20 | 80% | 33% | 11% | 0.1% |
| 0.30 | 70% | 17% | 3% | ~0% |

A per-test acquisition pattern across a few dozen tests is, by this arithmetic, essentially
guaranteed to be interrupted. Collapsing that to one acquisition per contiguous block moves
a run from "cannot complete" to "usually completes".

## Scoped acquisition

**To build.** `BusScope.h` is the guard as it is: `acquire(who)`, which names the caller in
the log, `release()` and `held()`; `acquireMovedCable(who)` for Target, and beside it
`acquireTrusted()`, which asks the canary and takes the bus again (below). No nesting
across scopes, no purpose, no `valid()`. What follows is what it would grow into.

Wrap the library call rather than replacing it. `Model1::activateTestSignal()` (library 2.2)
says whether it took the bus: it refuses before `begin()` and while this board drives
`WAIT*`; it asserts `TEST*`, and lets it go and refuses when the line does not read LOW
5 us later; where this board holds `TEST*` already it warns and answers whether it holds
the bus. A reference-counting wrapper composes with that:

```cpp
class BusScope {                 // RAII; nests safely
 public:
  explicit BusScope(BusPurpose purpose);
  ~BusScope();                   // releases only when the outermost scope ends
  bool valid() const;            // false if acquisition failed validation
};
```

Rules:

- A test body **never** calls `activateTestSignal()` directly; it opens a `BusScope`.
- The orchestrator opens one scope around a contiguous block of bus-taking tests, so the
  inner scopes are free.
- `valid()` must be checked. An invalid scope produces `INCONCLUSIVE`, never `FAIL` - the
  test did not observe a fault, it failed to observe anything.
- A raw assertion of `TEST*` (`assertTestPin()`) either goes through `BusScope` or is
  exempted explicitly, with its reason stated at the call site and in
  [constraints.md section 5](../constraints.md#5-who-refreshes-dram-and-when). The two
  exemptions today are the bus diagnostic (refresh would disturb the line checks) and the
  signal generator (the operator drives `RAS*`/`CAS*` by hand). A migration that wraps only
  the library call would miss both - the tally counts them apart, `countRawTakeover()` -
  and the mirror's periodic re-acquisition has to be counted too.

### This is a trade, not a free win

Holding `TEST*` for a whole block re-introduces the hazard in
[constraints.md section 2](../constraints.md#2-dram-refresh-margin-is-about-20-percent): the
harness owns DRAM refresh for the entire hold, with only the slack that section gives, and the exposure
grows with the number of tests inside the hold. The design swaps a well-quantified risk
(takeover corruption) for a less-quantified one (refresh-margin violation). Anything inside
a long hold that blocks interrupts - an SD write, a long SPI transfer - must be measured
against that slack, not against the raw 2 ms.

It is also **not** "one acquisition per run", and the document should not claim that:

- The `fallbackScreen` path in [test-framework.md](test-framework.md) navigates to a screen
  and waits for an operator; the bus cannot be held across that.
- Cassette injection deliberately runs with the bus released
  ([constraints.md section 12](../constraints.md#12-the-two-cassette-apis-are-electrically-disjoint)).
- Interactive tests need the machine running between steps.

The honest formulation is **one acquisition per contiguous block of non-interactive,
bus-taking tests**, and the report should state how many blocks a run actually used.

## Verification: the takeover-validity canary

A bad takeover is currently silent. It should not be.

**Check unchanging ROM, not RAM.** The harness cannot preserve target state
([constraints.md section 18](../constraints.md#18-the-harness-destroys-the-targets-software-state)),
so a RAM canary conflates "the takeover was bad" with "a previous test wrote here". ROM
cannot change, so a mismatch is unambiguous evidence that the acquisition itself is
untrustworthy.

```
acquire():
  assert TEST*
  wait
  sum = checksum(0x0000 .. 0x00FF)       // 256 bytes; milliseconds, see below
  if sum != expected:                    // expected captured at first good acquisition
      release; back off; retry (up to k)
      on final failure -> scope is invalid
```

With retries the effective failure rate is `p^k` - at p=0.25 and k=3, about 1.6%. The cost
is milliseconds per acquisition - about eight as built, for two readings of 256 bytes and
their CRC, estimated and not measured - which is negligible beside a test and not beside a
screen that re-acquires twice a second.

### Two failure modes, two checks

`TESTMod.md` names both **data corruption** and **crash or reset**. The ROM canary catches
the first. The second cannot be read from `SYS_RES*`, although the line is readable
(`Model1::readSystemResetSignal()`): on the main boards it goes LOW for a RESET press, the
power-on delay, and a moment when the Z80 halts
([constraints.md section 25](../constraints.md#25-sys_res-is-an-output-of-the-main-board)).
A Z80 that a bad takeover sends astray without halting leaves it HIGH, so a check of it
would call the very failure it is for alive. What shows a crash is the machine no longer
running its ROM once the bus is given back: the keyboard scan the bus check listens for
(`Presence.h`, `BusListener` in `BusIo.h`), heard after a takeover that overwrote nothing.
`SYS_RES*` LOW during a takeover, if it is ever looked at, says that RESET was held or the
power came on - a counted warning, never worded as a crash. A target that has reset is not
a target whose test results mean anything.

A canary-only pass therefore means "the bytes I checked survived", not "the machine is
healthy". Route that to `INCONCLUSIVE` rather than silently retrying into a `PASS`.

### What is built

A first slice of the canary, with retries and without the liveness check (`BusCanary.h`,
`busCanaryAgrees()`, `acquireTrusted()`):

- The DRAM, VRAM and EI RAM tests ask it after taking the bus and again when their passes
  are done, and so does hardware detection's soak (1.8.0); ROM detection, hardware
  detection, EI Check, EI Writes, Port Scan (1.8.0) and the keyboard test (1.8.0) ask it
  once. The other takeovers - viewers, mirror, menus - do not.
- The first question comes before anything is written, and there a takeover the canary does
  not agree with, `UNSTABLE` or `CHANGED`, is tried again (1.8.0): the bus is given back,
  taken again about 100 ms later through `BusScope` and the canary asked again, at most
  twice (k = 2: each retry is one more roll of the dice). Without a retry the verdict stands
  as below; after one, only `SAME` is trusted - `CHANGED` and then `SAME` means two
  takeovers agree on what the ROM reads now. A retake that is refused ends the run as a
  refused takeover. The RAM tests' second question comes after their writes and is not
  retried. On the simulated bench (1.8.0, `canary-retry.scn`: the ROM's `D0` held LOW
  after the start), with the bus given back between the two lines:

  ```text
  [WARN] Bus: ROM canary changed (VRAM Single), was 4191 now DA75
  [INFO] Bus: canary retry 1 (VRAM Single)
  ```
- It reads `0x0000`-`0x00FF` twice and compares a CRC-16 of the bytes, not their sum: a sum
  is the same when two bytes change places or when a data line reads inverted in every byte.
- Two readings that differ are `UNSTABLE`. A steady reading that is not what an earlier
  takeover read is `CHANGED`; it then becomes what the next takeover is compared with,
  because which of the two was the bad one cannot be known. One value in every byte with
  nothing known from before is `NO_ROM`: no ROM answers, which says nothing about the
  takeover.
- A RAM test whose takeover stays `UNSTABLE` or `CHANGED` ends `INCONCLUSIVE`, with its counts
  shown and the advice on chips replaced by "The ROM read differently than before". Hardware
  detection is then not complete. ROM detection keeps its verdicts and says the same in
  place of its general advice. The keyboard test reads and shows the keys, but what its Done
  page records is `INCONCLUSIVE` and kept out of the ledger: garbage read from the keyboard's
  addresses would pass its rows and columns. EI Check ends `INCONCLUSIVE` and keeps nothing
  for the ledger (`EI: RESULT INCONCLUSIVE, ROM canary`). EI Writes writes nothing at all
  and ends `INCONCLUSIVE` (`EI Writes: RESULT INCONCLUSIVE, ROM canary: nothing written`):
  for a screen that writes the floppy controller's latches, a takeover it cannot trust is
  one it does not write through. Port Scan names the canary in its line, and hardware
  detection's soak keeps none of its laps for the ledger.
- It cannot tell a good ROM from one that is wrong the same way every time.

## Accounting

The run report must carry, alongside the results themselves:

- acquisitions attempted, and how many needed a retry;
- canary failures and liveness failures, separately;
- how many contiguous blocks the run used;
- whether the TESTMod hardware fix is declared present (the harness cannot detect it - see
  the spike - so this is operator-declared and belongs in the persisted config);
- the measured corruption rate, if the corruption-rate test in
  [../test-catalog.md](../test-catalog.md) has been run on this machine.

Without those, two runs on two machines are not comparable, and a clean-looking run on an
unmodified machine cannot be distinguished from a lucky one.

**Built (1.8.0):** the first of them, for the session rather than for a run - Diagnosis's
run of all tests (`RunAll.h`) is not counted apart. `BusCanary::Tally` counts every takeover through `BusScope` that got the bus
and every one refused (`TEST*` read LOW already, or did not go LOW, or `WAIT*` LOW with
TESTMod Yes), each `TEST*` the bus check and the signal generator assert themselves
(`countRawTakeover()`, called beside their `assertTestPin()`), the canary's `UNSTABLE` and
`CHANGED` verdicts, and the takeovers given back and taken again because of them. A
takeover not made because the target is an interface's outward connector
(`busMustNotBeTaken()`) is a setting, not a roll of the dice, and is not counted. The
report writes them - after the run above, `Report: takeovers=6 refused=0 raw=1
canaryUnstable=0 canaryChanged=1 retries=1`: a result that needed a retry is not a silent
`PASS`. They count from start-up: clearing the ledger, which forgets the machine, keeps them, as
they are about the session. Each stops at its largest value rather than wrap. The declared
TESTMod fix is the main menu's TESTMod row, kept in EEPROM with the other settings and
written in the report, `Report: testMod=Yes`; with Yes a takeover while `WAIT*` reads LOW is
refused (constraints section 1). Open: blocks per run, liveness failures, the measured
corruption rate.

## What this does not do

- It does not make takeover reliable. It makes takeover **accounted for**. Reliability is
  the subject of the spike, and the guaranteed fix remains the hardware modification.
- It does not preserve target state. Nothing can; see constraints section 18.
- It does not remove the need for persist-as-you-go and resume in
  [test-framework.md](test-framework.md#result-persistence). Those remain the mechanism that
  makes an interrupted run survivable, and they are independent of how often interruption
  happens.
