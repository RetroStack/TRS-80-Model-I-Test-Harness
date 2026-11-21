#ifndef AUTO_FORWARD_H
#define AUTO_FORWARD_H

// Auto-forward for the boot screens: continue to the next screen by itself
// when nobody presses a button.
//
// The library has this built in (ConsoleScreen::setAutoForward) and it must
// NOT be used. When its delay expires, ConsoleScreen::loop() calls
// M1Shield.setScreen(), which closes and deletes the current screen, and then
// carries on running ContentScreen::loop() on the object it has just deleted.
//
// The harness-side replacement follows the one rule that makes switching
// screens from inside a screen safe: after M1Shield.setScreen() the screen no
// longer exists, so nothing may touch it. In practice:
//
//   void MyConsole::loop() {
//     ConsoleScreen::loop();                   // library work first
//     autoForwardIfDue(_autoForward, *this);   // LAST statement, nothing after
//   }
//
// Arm the timer at the end of _executeOnce(). Never forward from inside
// _executeOnce(): the library is still using the screen when that returns.

#include <Arduino.h>
#include <M1Shield.h>
#include <Screen.h>

#include "./Timing.h"

// How long a boot screen waits before it continues by itself.
const unsigned long BOOT_AUTO_FORWARD_MS = 5000;

// Tells the operator that the screen continues by itself: as a notification,
// or - on the panels that do not draw notifications - as a line of the
// console. Defined in globals.cpp, where the text is checked against the
// duration above.
class ConsoleScreen;
void announceAutoForward(ConsoleScreen& console);

// Switches to the screen's "continue" target when the timer is due. That
// target is whatever a press of `button` leads to, so the automatic and the
// manual path cannot drift apart. MENU on most screens; the welcome screen
// keeps MENU for the way past the boot checks and continues as any other
// button does.
//
// When this switches screens, `screen` and `timer` (a member of it) are gone
// by the time it returns. The caller must return immediately.
inline void autoForwardIfDue(OneShotTimer& timer, Screen& screen,
                             ActionTaken button = BUTTON_MENU) {
  if (!timer.due(millis())) {
    return;
  }
  Screen* next = screen.actionTaken(button, 0, 0);
  if (next != nullptr) {
    M1Shield.setScreen(next);
  }
}

#endif  // AUTO_FORWARD_H
