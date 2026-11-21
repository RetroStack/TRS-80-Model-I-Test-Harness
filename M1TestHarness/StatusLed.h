#ifndef STATUS_LED_H
#define STATUS_LED_H

// What the shield's status LED says, in one place:
//
//   blue    working: a test or probe is running, or the harness holds the bus
//   yellow  the operator is asked to do something, or a result is inconclusive
//   green   pass
//   red     fail
//   off     nothing to report
//
// A screen that uses the LED switches it off in close(), and only there, so a
// result stays lit for as long as the screen that produced it is open and
// never carries over into the next screen.
//
// One screen uses the LED differently while it is open: the keyboard tester
// shows key activity with it (KeyboardTester.cpp).
//
// Only the LEDColor overload of setLEDColor() is used: the overload that
// takes channel values can reprogram the DRAM refresh timer
// (docs/constraints.md, section 3).

#include <M1Shield.h>

#include "./test_types.h"

namespace StatusLed {

// A test or probe is running, or the harness holds the bus.
inline void working() {
  M1Shield.setLEDColor(COLOR_BLUE);
}

// The operator is asked to do something.
inline void attention() {
  M1Shield.setLEDColor(COLOR_YELLOW);
}

// Nothing to report. Called from close() by every screen that uses the LED.
inline void off() {
  M1Shield.setLEDColor(COLOR_OFF);
}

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
