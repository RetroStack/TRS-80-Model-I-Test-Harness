#ifndef AUTO_FORWARD_H
#define AUTO_FORWARD_H

// Auto-forward for the boot screens: continue to the next screen by itself
// when nobody presses a button.
//
// The library has one built in (ConsoleScreen::setAutoForward). Up to 1.4.0
// it went on running on the screen its M1Shield.setScreen() had deleted;
// since 2.1.0 a switch asked for from inside a screen takes effect once
// M1Shield's call into it has returned. The harness keeps its own all the
// same: the library's always goes where MENU goes, and the welcome screen
// keeps MENU for the way past the boot checks.
//
// The call is the last statement of the screen's loop(), so that nothing
// runs on a screen that has asked to be left. In practice:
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
// or - on the panels 128 pixels high or lower, as the harness's other
// notices there (notifyIfShown(), Texts.h) - as a line of the console.
// Defined in AutoForward.cpp, where the text is checked against the
// duration above.
class ConsoleScreen;
void announceAutoForward(ConsoleScreen& console);

// Switches to the screen's "continue" target when the timer is due. That
// target is whatever a press of `button` leads to, so the automatic and the
// manual path cannot drift apart. MENU on most screens; the welcome screen
// keeps MENU for the way past the boot checks and continues as any other
// button does.
//
// When this switches screens, `screen` and `timer` (a member of it) go once
// the caller has returned to M1Shield: it returns at once.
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
