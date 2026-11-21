#ifndef STATUS_LED_H
#define STATUS_LED_H

// What the shield's status LED says, in one place.
//
// Only the LEDColor overload of setLEDColor() is used: the overload that
// takes channel values can reprogram the DRAM refresh timer
// (docs/constraints.md, section 3).

#include <M1Shield.h>

#include "test_types.h"

namespace StatusLed {

// The result of a test: green for PASS, red for FAIL, yellow for
// INCONCLUSIVE.
inline void show(TestOutcome outcome) {
  switch (outcome) {
    case TestOutcome::PASS:
      M1Shield.setLEDColor(COLOR_GREEN);
      break;
    case TestOutcome::FAIL:
      M1Shield.setLEDColor(COLOR_RED);
      break;
    default:
      M1Shield.setLEDColor(COLOR_YELLOW);
      break;
  }
}

}  // namespace StatusLed

#endif  // STATUS_LED_H
