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

#include "./JoystickPresence.h"
#include "./Timing.h"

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

// How the library reports a press (2.2.1, InputKernel.cpp): MENU and SELECT
// once. A direction - LEFT, RIGHT, UP or DOWN, as a button or as the stick
// held to one side - once when it goes down, and then again after 400 ms
// and every 120 ms for as long as it is held, as a new press. A menu takes
// LEFT and RIGHT on its rows as SELECT. A change of screens drops what is
// held (the library's setScreen()).
//
// Moving through a list, a page or a view repeats, as it should. One press
// that drives the Model I, writes, changes a setting or answers a question
// must act once: such an action calls oneActionPerPress(), and so does a
// question that a second press answers, right after it is asked - or the
// repeat of the press that asked would be its answer.

// The press that is down now has acted: it sends nothing more to the screen
// until it has been let go - the stick until it has been at the centre
// (M1Shield.dropHeldInput(), 2.2.0). A press after that is a new one. Not
// inlined: one copy for its many callers.
__attribute__((noinline)) inline void oneActionPerPress() {
  M1Shield.dropHeldInput();
}

// How often a joystick that is held to one side moves a screen on.
constexpr uint16_t JOYSTICK_REPEAT_MS = 250;

// Whether `action` is a joystick direction that comes too soon after the last
// one to be acted on.
//
// A screen that turns a page or scrolls on a direction takes the stick's at
// most once per JOYSTICK_REPEAT_MS: it asks this first, after its MENU
// branch, with a guard of its own (JoystickRepeat), and ignores the action
// when it says so. An action that includes a button is never held back.
// Without a joystick (findJoystick()) the library reports no direction, and
// the check is never true.
typedef RepeatGuard JoystickRepeat;
inline bool isJoystickRepeat(ActionTaken action, JoystickRepeat& guard) {
  if ((action & BUTTON_ANY) != 0 || (action & JOYSTICK_ANY) == 0) {
    return false;
  }
  return !guard.accept(millis(), JOYSTICK_REPEAT_MS);
}

// Whether a press may start or confirm something: the stick is at rest, so
// the press was a button's. A stick is pushed by accident, and comes back
// past the centre when it is let go; it still moves, opens and asks, but a
// run, a second press and a swap take a button. Beside oneActionPerPress(),
// which stops a held one from repeating. Without a joystick its inputs
// float, and are not read.
inline bool pressIsDeliberate() {
  return !M1Shield.isJoystickActive() || M1Shield.isJoystickCentered();
}

// The joystick's axes, as the library wires them: PIN_JOYSTICK_X and _Y in
// its M1Shield.cpp (lines 32-33 at 7551221), which its header does not
// export.
constexpr uint8_t JOYSTICK_X_PIN = A12;
constexpr uint8_t JOYSTICK_Y_PIN = A13;

// Whether a joystick is fitted (JoystickPresence.h): both axes read with the
// pins' pull-ups on, each twice - the first conversion after the ADC's input
// has changed is not to be trusted - and then the pins put back as
// M1Shield.begin() left them. `x` and `y` are what was read, for the log.
inline bool findJoystick(uint8_t& x, uint8_t& y) {
  pinMode(JOYSTICK_X_PIN, INPUT_PULLUP);
  pinMode(JOYSTICK_Y_PIN, INPUT_PULLUP);
  delay(2);  // an empty pin charges through the pull-up within microseconds
  M1Shield.getJoystickX();
  x = M1Shield.getJoystickX();
  M1Shield.getJoystickY();
  y = M1Shield.getJoystickY();
  pinMode(JOYSTICK_X_PIN, INPUT);
  pinMode(JOYSTICK_Y_PIN, INPUT);
  return JoystickPresence::found(x, y);
}

#endif  // BUTTONS_H
