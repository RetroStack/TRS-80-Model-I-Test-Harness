#ifndef SHIELD_TEST_CONSOLE_H
#define SHIELD_TEST_CONSOLE_H

#include <ConsoleScreen.h>

#include "../../ShieldButtons.h"

// A test of the shield itself: its six buttons, its LED and - where one was
// found at power-on (JoystickPresence.h) - the joystick.
//
// When a result is in doubt, the first question is whether the harness
// works. This screen answers it for the parts the operator touches and sees:
// a button is shown while it is down and stays counted once it has been
// seen, and the LED goes through its seven colours, a second each, so that
// each of its three channels shows alone and together. A press counts once
// the library has handed it over (actionTaken()), so that no redraw of the
// screen holds the loop while the library has yet to see a press.
//
// It does not touch the Model I. MENU is one of the buttons under test: its
// first press is shown, its second one leads back to the main menu. The log
// then lists what was never seen down: buttons, and the joystick's parts
// where one was found.
class ShieldTestConsole : public ConsoleScreen {
 public:
  ShieldTestConsole();

  // Reads the buttons and the stick, and moves the LED on.
  void loop() override;

  // Logs what was seen and switches the LED off.
  void close() override;

  // Counts the press; MENU, the second time: back to the main menu.
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

 private:
  void _show();

  ShieldButtons::State _buttons;
  uint8_t _taken;          // presses the library has handed over since loop() last ran
  uint8_t _joystick;       // direction and button as they are shown
  uint8_t _color;          // which of its colours the LED shows
  unsigned long _colorAt;  // and since when, in milliseconds
};

#endif  // SHIELD_TEST_CONSOLE_H
