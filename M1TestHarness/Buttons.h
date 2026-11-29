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
#include <Screen.h>

#include "./Timing.h"
#include "./config.h"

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

// How often a joystick that is held to one side moves a screen on.
constexpr uint16_t JOYSTICK_REPEAT_MS = 250;

// Whether `action` is a joystick direction that comes too soon after the last
// one to be acted on.
//
// A button is reported once per press. A joystick held off-centre is reported
// on every pass of the main loop, hundreds of times a second: a screen that
// turns a page or scrolls on a direction would run to the end at once. Such a
// screen asks this first, after its MENU branch, with a guard of its own
// (JoystickRepeat), and ignores the action when it says so. An action that
// includes a button is never held back. Without HARNESS_ENABLE_JOYSTICK no
// direction is reported twice: the guard is empty and the check is nothing.
#if HARNESS_ENABLE_JOYSTICK
typedef RepeatGuard JoystickRepeat;
inline bool isJoystickRepeat(ActionTaken action, JoystickRepeat& guard) {
  if ((action & BUTTON_ANY) != 0 || (action & JOYSTICK_ANY) == 0) {
    return false;
  }
  return !guard.accept(millis(), JOYSTICK_REPEAT_MS);
}
#else
struct JoystickRepeat {};
inline bool isJoystickRepeat(ActionTaken, JoystickRepeat&) {
  return false;
}
#endif

// Whether a press may start or confirm something: the stick is at rest, so
// the press was a button's. A stick held to one side is reported on every
// pass - also on the one after the pass that opened the screen, or that
// asked "again?" - and would start or confirm at once. The stick still
// moves, opens and asks; a run, a second press and a swap take a button.
inline bool pressIsDeliberate() {
#if HARNESS_ENABLE_JOYSTICK
  return M1Shield.isJoystickCentered();
#else
  return true;
#endif
}

#endif  // BUTTONS_H
