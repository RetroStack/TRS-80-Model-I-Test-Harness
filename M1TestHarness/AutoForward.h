#ifndef AUTO_FORWARD_H
#define AUTO_FORWARD_H

// Auto-forward for the boot screens: continue to the next screen by itself
// when nobody presses a button.
//
// The library has one built in (ConsoleScreen::setAutoForward). Up to 1.4.0
// it went on running on the screen its M1Shield.setScreen() had deleted;
// since 2.1.0 M1Shield makes a switch asked for from inside a screen once
// its call into that screen has returned (2.2.1 is pinned). The harness keeps
// its own all the same, for where it leads: the library's always goes where
// MENU goes, and the welcome screen and Target keep MENU for another way and
// continue as SELECT does. Its progress bar counts the wait as the library's
// does.
//
// The call is the last statement of the screen's loop(): once it has asked
// for the next screen, nothing more is drawn or done on this one, which goes
// when loop() has returned. In practice:
//
//   void MyConsole::loop() {
//     ConsoleScreen::loop();                   // library work first
//     autoForwardIfDue(_autoForward, *this);   // LAST statement, nothing after
//   }
//
// Arm the timer at the end of _executeOnce(), once the screen has said what
// it found: the wait starts there.

#include <Arduino.h>
#include <Screen.h>

#include "./Timing.h"

// How long a boot screen waits before it continues by itself.
const unsigned long BOOT_AUTO_FORWARD_MS = 5000;

// Tells the operator that the screen continues by itself: as a notification,
// or - on the panels 128 pixels high or lower, as a console's other notices
// there (notifyIfShown(), Texts.h) - as a line of the console. The bar alone,
// two pixels high there, would not say it.
// Defined in AutoForward.cpp, where the text is checked against the
// duration above.
class ConsoleScreen;
void announceAutoForward(ConsoleScreen& console);

// Switches to the screen's "continue" target when the timer is due. That
// target is whatever a press of `button` leads to, so the automatic and the
// manual path cannot drift apart. MENU on most screens; the welcome screen
// and Target continue as SELECT does.
//
// While the timer runs, the progress bar fills in steps of 5%, drawn only
// when it moves (a frame of an OLED takes some 25 ms): the bar of the run
// before it - Bus Check's, HW Detection's - is emptied as the wait begins. A
// screen that cancels the timer and stays empties the bar itself (Target).
//
// When this switches screens, `screen` and `timer` (a member of it) go once
// the caller has returned to M1Shield: it returns at once. Defined in
// AutoForward.cpp, once for the four screens.
void autoForwardIfDue(OneShotTimer& timer, ConsoleScreen& screen, ActionTaken button = BUTTON_MENU);

#endif  // AUTO_FORWARD_H
