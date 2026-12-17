#ifndef RUN_ALL_H
#define RUN_ALL_H

// Run all (1.8.0): the tests one after the other without a press, in the
// order the parts ledger asks for them. SELECT on Diagnosis's page starts it,
// and only with TESTMod Yes: an unattended run of many takeovers is what the
// TEST* flaw makes a gamble of on a board without the fix
// (docs/constraints.md, section 1). Diagnosis opens the test it names next,
// as RIGHT does; a test that ends with a verdict counts down on its page and
// leads back to Diagnosis by itself, as its MENU does; Diagnosis opens the
// next. A RAM suite starts by itself there, and only there.
//
// A run stops - Diagnosis says where and why, in the log and on its page:
//   - at the first FAIL, at that test: the operator sees it before anything
//     else runs;
//   - on MENU: a run MENU stopped (ABORTED), or MENU pressed on a test's
//     page, its countdown included;
//   - before a test that needs the operator: the Keyboard tester, EI Writes;
//   - before a test it has had a verdict from already (AGAIN): an
//     INCONCLUSIVE, or a SKIPPED, that the ledger asks for again would loop;
//   - before a test that would drive a line the last Bus Check found held:
//     the gate asks, as for RIGHT, and a run never gives the second press
//     (HeldLineGate.h; Diagnosis applies it, after these rules);
//   - when the ledger has nothing left to ask: the run is done.
//
// What a test finds is stored as its verdict lands (StoredResults.h), and so
// is the run: after a reset Diagnosis offers to continue it, from the test
// the ledger names then - the one the reset cut short, which has no verdict.
//
// The decision and the bytes the EEPROM keeps of a run (SettingsStore.h's
// RUN_AT), with no Arduino dependency: test/test_run_all runs them.

#include <stdint.h>

#include "./FlashList.h"
#include "./SettingsStore.h"
#include "./test_types.h"

namespace RunAll {

// Where a run is.
enum class Phase : uint8_t {
  IDLE,      // none since the start, or forgotten
  OFFERED,   // one a reset cut short: Diagnosis offers to continue it
  RUNNING,   // Diagnosis opens the next test, or a test it opened runs
  LANDED,    // that test's verdict has landed: its countdown is to begin
  STOPPING,  // MENU on that test's page: Diagnosis stops the run
  DONE,      // nothing was left to ask
  // Stopped, and why:
  OPERATOR,  // before a test that needs the operator
  HELD,      // before a test that would drive a line found held
  FAIL,      // at a test that failed
  MENU,      // by MENU
  AGAIN      // before a test that has had its verdict in this run
};
const uint8_t PHASE_COUNT = 11;

// The tests a run opens by itself: Bus Check to EI RAM, the TestArea values
// below the two the operator takes part in. A bit each in Run::done.
const uint8_t AREAS = (uint8_t)TestArea::KEYBOARD;
const uint8_t ALL_AREAS = (uint8_t)((1u << AREAS) - 1);
static_assert(AREAS == 7 && (uint8_t)TestArea::EI_RAM == 6 &&
                  (uint8_t)TestArea::EI_WRITES == AREAS + 1,
              "Keyboard and EI Writes follow the tests a run opens by itself");

// Nothing left to ask, as Diagnosis has it (SwapCheck::NO_AREA).
const uint8_t NO_AREA = 0xFF;

struct Run {
  Phase phase;
  uint8_t done;  // the areas whose verdict landed in this run: bit n for TestArea n
};

inline uint8_t bitOf(uint8_t area) {
  return (uint8_t)(1u << area);
}

// A run that goes on: what the report calls "running".
inline bool goesOn(Phase phase) {
  return phase >= Phase::RUNNING && phase < Phase::DONE;
}

// A verdict of `area` has landed while a test Diagnosis opened is open: in a
// run, counted, and its page is to count down to Diagnosis.
inline void land(Run& run, uint8_t area) {
  if (run.phase == Phase::RUNNING && area < AREAS) {
    run.phase = Phase::LANDED;
    run.done = (uint8_t)(run.done | bitOf(area));
  }
}

// MENU on the page of a test Diagnosis opened: a run that goes on is
// stopped when Diagnosis has it again.
inline void menu(Run& run) {
  if (goesOn(run.phase)) {
    run.phase = Phase::STOPPING;
  }
}

// What a run does at Diagnosis: open `area` (RUNNING), or stop at it - a
// stop's Phase - or end (DONE, `area` NO_AREA).
struct Step {
  Phase phase;
  uint8_t area;
};

// The step of `run` at Diagnosis, where the ledger names `next` (a
// TestArea, or NO_AREA) and `kept` holds each area's last result (keptOf()).
inline Step decide(const Run& run, uint8_t next, const uint8_t kept[TEST_AREA_COUNT]) {
  // What this run's tests said: the first FAIL, or a run MENU stopped.
  for (uint8_t area = 0; area < AREAS; area++) {
    if ((run.done & bitOf(area)) == 0) {
      continue;
    }
    if (kept[area] == keptOf(TestOutcome::FAIL)) {
      return {Phase::FAIL, area};
    }
    if (kept[area] == keptOf(NoVerdict::ABORTED)) {
      return {Phase::MENU, area};
    }
  }
  if (next == NO_AREA) {
    return {Phase::DONE, NO_AREA};
  }
  if (run.phase == Phase::STOPPING) {
    return {Phase::MENU, next};
  }
  if (next >= AREAS) {
    return {Phase::OPERATOR, next};
  }
  if ((run.done & bitOf(next)) != 0) {
    return {Phase::AGAIN, next};
  }
  return {Phase::RUNNING, next};
}

// A word for where a run is: idle (an offer not answered yet too),
// running, done, or why it stopped - "fail" - which the report writes after
// "stopped-" (stopped()): "Report: runAll=stopped-fail".
inline const char* wordOf(Phase phase) {
  static constexpr char WORDS[] PROGMEM =
      "idle\0"
      "running\0"
      "done\0"
      "operator\0"
      "held\0"
      "fail\0"
      "menu\0"
      "again\0";
  static_assert(FlashList::entries(WORDS) == PHASE_COUNT - (uint8_t)Phase::DONE + 2,
                "a word for idle, running and each end");
  const uint8_t at = (uint8_t)phase;
  return FlashList::nth(WORDS, at < (uint8_t)Phase::RUNNING ? 0
                               : at < (uint8_t)Phase::DONE
                                   ? 1
                                   : (uint8_t)(at - (uint8_t)Phase::DONE + 2));
}

// Whether a run has stopped, before it was done: its word follows
// "stopped-".
inline bool stopped(Phase phase) {
  return phase > Phase::DONE;
}

// ---------------------------------------------------------------------------
// The run in the EEPROM, at SettingsStore::RUN_AT
// ---------------------------------------------------------------------------

const uint8_t KIND = 'R';
const uint8_t VERSION = 1;

// The block, byte by byte: 'M', 'R', the version, the phase, the areas done,
// crc8.
enum BlockByte : uint8_t { BLOCK_PHASE = 3, BLOCK_DONE, BLOCK_CRC, BLOCK_SIZE };
static_assert(SettingsStore::RUN_AT + BLOCK_SIZE <= SettingsStore::RESULTS_AT,
              "the run ends before the results");

// A run that goes on is kept as RUNNING, and so is one offered and not
// answered yet: after a reset it is a run cut short.
inline void encode(const Run& run, uint8_t (&block)[BLOCK_SIZE]) {
  block[BLOCK_PHASE] =
      (uint8_t)(goesOn(run.phase) || run.phase == Phase::OFFERED ? Phase::RUNNING : run.phase);
  block[BLOCK_DONE] = run.done;
  SettingsStore::seal(block, KIND, VERSION, BLOCK_SIZE);
}

// The run a start begins with, from the block: a run cut short is OFFERED,
// with the areas it had done; any other - none stored, one that was done or
// stopped, one that does not check out - is no run (IDLE). The status says
// which; anything but VALID and ABSENT is said in the log.
inline SettingsStore::Status decode(const uint8_t (&block)[BLOCK_SIZE], Run& run) {
  run = {Phase::IDLE, 0};
  const SettingsStore::Status status = SettingsStore::check(block, KIND, VERSION, BLOCK_SIZE);
  if (status == SettingsStore::Status::VALID && block[BLOCK_PHASE] == (uint8_t)Phase::RUNNING) {
    run = {Phase::OFFERED, (uint8_t)(block[BLOCK_DONE] & ALL_AREAS)};
  }
  return status;
}

}  // namespace RunAll

#endif  // RUN_ALL_H
