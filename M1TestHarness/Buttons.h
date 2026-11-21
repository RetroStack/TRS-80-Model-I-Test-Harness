#ifndef BUTTONS_H
#define BUTTONS_H

// Reading the shield's buttons from code that does not return to the main
// loop while it runs.
//
// The library reads the buttons once per pass of its loop. A RAM test or a
// song runs for minutes inside one call, so it samples MENU itself, where
// its work allows it. Such a sample is the level of the pin at that moment:
// the button has to be held until the next one, and the screen says "hold".

#include <Arduino.h>
#include <M1Shield.h>

// Whether any button has been pressed since this was last asked. It takes
// the press: the library does not report it again, so the press that ended a
// wait is not also the first input of the screen that follows.
inline bool anyButtonWasPressed() {
  // Every button is asked, so that none keeps a press for later: "|", not
  // "||".
  bool pressed = M1Shield.wasMenuPressed();
  pressed = M1Shield.wasSelectPressed() | pressed;
  pressed = M1Shield.wasLeftPressed() | pressed;
  pressed = M1Shield.wasRightPressed() | pressed;
  pressed = M1Shield.wasUpPressed() | pressed;
  pressed = M1Shield.wasDownPressed() | pressed;
  return pressed;
}

// Whether MENU is down right now.
inline bool menuHeld() {
  return M1Shield.isMenuPressed();
}

// Waits until MENU is let go. The press that stopped a run must not be seen
// by the library as a new press afterwards, which would leave the screen as
// well. Not forever: a button that is stuck ends the wait after five seconds.
inline void waitForMenuRelease() {
  for (uint16_t waited = 0; M1Shield.isMenuPressed() && waited < 5000; waited += 10) {
    delay(10);
  }
}

#endif  // BUTTONS_H
