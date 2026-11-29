#ifndef HELD_LINE_GATE_H
#define HELD_LINE_GATE_H

// The second press a menu asks for before it opens a screen that would drive
// a line the last Bus Check found held (HeldLines.h): Hardware Detection, the
// Keyboard tester and the three RAM suites.
//
// The first press names the line in the log and, on a panel that shows
// notifications, on screen, and the row shows "Again?". A second press on the
// same row within CONFIRM_MS opens the screen. Nothing is blocked: the line
// may be held by what the operator is about to find. A row value is used
// because the library draws no notifications on small displays.

#include <Arduino.h>
#include <MenuScreen.h>

#include "./Timing.h"

class HeldLineGate {
 public:
  static const unsigned long CONFIRM_MS = 3000;

  HeldLineGate() : _row(-1) {}

  // Whether a press on `row` of `menu` may open its screen. `writesData`: the
  // screen tests RAM, so it drives the data lines at every write as well.
  bool allows(MenuScreen& menu, int row, bool writesData);

  // The row's value while it waits for the second press, or nullptr.
  const __FlashStringHelper* value(uint8_t row) const;

 private:
  int8_t _row;  // the row that asked, or -1
  OneShotTimer _window;
};

#endif  // HELD_LINE_GATE_H
