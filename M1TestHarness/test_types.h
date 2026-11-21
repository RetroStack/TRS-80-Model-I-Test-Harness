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
// reset (GlobalsClass::setLastOutcome).
enum class TestArea : uint8_t { BUS_CHECK, DETECTION, DRAM, VRAM, ROM };
const uint8_t TEST_AREA_COUNT = 5;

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

#endif  // TEST_TYPES_H
