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
// A screen that uses the LED switches it off in close(), so that a result
// stays lit for as long as the screen that produced it is open and never
// carries over into the next screen. It also switches it off when a run
// begins, or ends without a verdict.
//
// Blue is for a hold an operator can watch, seconds long: the tests, ROM
// Dump and a memory viewer's dump. The takeovers of a few milliseconds do not
// light it - a memory viewer's page, a load of the Screen Mirror, a test
// screen's fill, the port writes of the Video and Cassette menus (character
// mode, character generator, motor relay), EI RAM's look for its banks before
// its introduction, ROM Detection's write check: the LED would only flicker.
//
// Two screens use the LED differently while they are open: the keyboard
// tester shows key activity with it - green as a key goes down for the first
// time, white while one is down, blue while none is (KeyboardTester.cpp; the
// user guide's Keyboard section) - and the shield
// test shows the LED itself, every colour in turn (showTestColor()). And
// under Advanced it follows TEST* rather than a screen: blue for as long as
// the Signal Generator holds the bus - through the Advanced menu and the
// oscilloscope too, with DRAM not refreshed - and off when it lets go
// (AdvancedSignalController.cpp).
//
// Only the LEDColor overload of setLEDColor() is used, and only with its
// default intensity (255): the overload that takes channel values, or an
// intensity other than 0 and 255, can reprogram the DRAM refresh timer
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

// The LED itself under test (the shield test): its seven colours in turn,
// so that each of its three channels is seen alone and together. Red, green,
// blue, yellow, magenta, cyan, white - the order of the library's LEDColor
// after COLOR_OFF.
const uint8_t TEST_COLOR_COUNT = 7;
inline void showTestColor(uint8_t index) {
  static_assert(COLOR_WHITE - COLOR_RED + 1 == TEST_COLOR_COUNT, "the colours after COLOR_OFF");
  M1Shield.setLEDColor((LEDColor)(COLOR_RED + index % TEST_COLOR_COUNT));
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
