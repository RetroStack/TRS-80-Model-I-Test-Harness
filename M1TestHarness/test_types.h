#ifndef TEST_TYPES_H
#define TEST_TYPES_H

// What a test can say about the hardware.
//
// Three outcomes, not two. "The test could not reach a verdict" is different
// information from "the hardware is good": a test that timed out, or that
// could not take the bus, has shown nothing and is not reported as a pass.
//
// No Arduino dependency: the host tests in test/test_outcome run this as it
// is. The LED colour that goes with each outcome is in StatusLed.h.

#include <stdint.h>

enum class TestOutcome : uint8_t { PASS, FAIL, INCONCLUSIVE };

// The tests whose last result is kept for the menus, until the next run or a
// reset (GlobalsClass::setLastOutcome). Keyboard and EI Writes are the two
// the operator takes part in: the keys pressed, the writes agreed to.
enum class TestArea : uint8_t {
  BUS_CHECK,
  DETECTION,
  DRAM,
  VRAM,
  ROM,
  EI_CHECK,
  EI_RAM,
  KEYBOARD,
  EI_WRITES,
  CASSETTE
};
const uint8_t TEST_AREA_COUNT = 10;
static_assert((uint8_t)TestArea::CASSETTE + 1 == TEST_AREA_COUNT, "a count of every area");
// The ones that record evidence for the ledger: all but the cassette suite,
// which notes no probe. Only these are in a swap's tests, the ledger's names
// and its evidence line, a bit each of 16 (SwapCheck::bitOf).
const uint8_t LEDGER_AREA_COUNT = 9;
static_assert((uint8_t)TestArea::CASSETTE == LEDGER_AREA_COUNT, "the ledger's areas come first");
static_assert(LEDGER_AREA_COUNT <= 16, "16 bits have a bit for each of the ledger's areas");

// The outcome of a check that can only pass or fail.
inline TestOutcome outcomeOf(bool failed) {
  return failed ? TestOutcome::FAIL : TestOutcome::PASS;
}

// Two results taken together. One FAIL makes a FAIL whatever the other says:
// a fault was found. Without a FAIL, one INCONCLUSIVE makes the whole
// INCONCLUSIVE: no fault was found, but not everything was checked.
inline TestOutcome combine(TestOutcome a, TestOutcome b) {
  if (a == TestOutcome::FAIL || b == TestOutcome::FAIL) {
    return TestOutcome::FAIL;
  }
  if (a == TestOutcome::INCONCLUSIVE || b == TestOutcome::INCONCLUSIVE) {
    return TestOutcome::INCONCLUSIVE;
  }
  return TestOutcome::PASS;
}

// The bus check's verdict from its six parts - the data, address and control
// lines, crosstalk, the release of TEST* and the reset button - as
// BusCheckConsole gives it: the worst of them.
inline TestOutcome busCheckOverall(TestOutcome data, TestOutcome address, TestOutcome control,
                                   TestOutcome crosstalk, TestOutcome release, TestOutcome reset) {
  return combine(combine(combine(data, address), combine(control, crosstalk)),
                 combine(release, reset));
}

// A run that ended without a verdict: it could not begin - the bus refused,
// a setting missing, WR* held LOW - or MENU stopped it. Its RESULT line says
// SKIPPED or ABORTED.
enum class NoVerdict : uint8_t { SKIPPED, ABORTED };

// A test's last result as Globals keeps it, in one byte: KEPT_NONE where it
// has not run since the start or since the ledger was cleared, 1 +
// TestOutcome for a verdict, and 4 and 5 for a run that was SKIPPED or
// ABORTED. Only a verdict is a result: a menu row's mark, the ledger's "has
// run" and the Exp Interface row take 4 and 5 as none. The report alone
// tells them apart: "none", "skipped", "aborted".
const uint8_t KEPT_NONE = 0;
const uint8_t KEPT_KINDS = 6;  // none, the three verdicts, skipped, aborted
inline uint8_t keptOf(TestOutcome outcome) {
  return (uint8_t)(1 + (uint8_t)outcome);
}
inline uint8_t keptOf(NoVerdict why) {
  return (uint8_t)(4 + (uint8_t)why);
}
// Whether a kept result is a verdict, and so a result at all.
inline bool keptVerdict(uint8_t kept) {
  return kept >= 1 && kept <= 3;
}
static_assert((uint8_t)TestOutcome::INCONCLUSIVE + 1 == 3 &&
                  (uint8_t)NoVerdict::ABORTED + 5 == KEPT_KINDS,
              "verdicts at 1-3, then SKIPPED and ABORTED");

// The last results of two tests behind one menu row, kept as Globals keeps
// them (keptOf()). Both taken together where both have a verdict, otherwise
// the one that has, and KEPT_NONE where neither has: a run that was skipped
// or aborted says nothing about the row.
inline uint8_t combineKept(uint8_t a, uint8_t b) {
  if (!keptVerdict(a)) {
    return keptVerdict(b) ? b : KEPT_NONE;
  }
  if (!keptVerdict(b)) {
    return a;
  }
  return keptOf(combine((TestOutcome)(a - 1), (TestOutcome)(b - 1)));
}

// What the main menu's Exp Interface row shows, from `kept`, a kept result
// per TestArea as Globals keeps them: the three judged tests behind it - EI
// Check, EI Writes and EI RAM - taken together (combineKept()). Declining EI
// Writes keeps nothing, so it turns nothing into INCONCLUSIVE.
inline uint8_t expansionRowKept(const uint8_t kept[TEST_AREA_COUNT]) {
  return combineKept(
      combineKept(kept[(uint8_t)TestArea::EI_CHECK], kept[(uint8_t)TestArea::EI_WRITES]),
      kept[(uint8_t)TestArea::EI_RAM]);
}

// The verdict on a line that has been let go of and should now read HIGH,
// from `samples` readings of which `lowSamples` were LOW.
//
// LOW every time: something holds the line there, FAIL. HIGH every time:
// PASS. Both levels: nothing holds it at either - it floats, as it does when
// no pull-up reaches the pin - and that shows neither a fault nor that the
// line is free: INCONCLUSIVE.
inline TestOutcome outcomeOfReleasedLine(uint16_t lowSamples, uint16_t samples) {
  if (samples == 0) {
    return TestOutcome::INCONCLUSIVE;
  }
  if (lowSamples >= samples) {
    return TestOutcome::FAIL;
  }
  return lowSamples == 0 ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE;
}

#endif  // TEST_TYPES_H
