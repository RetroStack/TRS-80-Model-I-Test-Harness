#ifndef HELP_CONSOLE_H
#define HELP_CONSOLE_H

#include <ConsoleScreen.h>

#include "../../Buttons.h"
#include "../../PageWaitCue.h"

// Help on the device: a few pages of text, kept in flash, on what the
// buttons do, what happens at start-up, what the tests do to the Model I,
// what the LED says, and how to get a report out of the harness.
//
// UP and DOWN turn the pages; MENU goes back to the main menu. It does not
// touch the Model I.
class HelpConsole : public ConsoleScreen {
 public:
  PAGE_WAIT_CUE

  HelpConsole();

  // MENU: back. UP: the page before. DOWN: the next page.
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

 private:
  JoystickRepeat _joystickRepeat;  // a stick held to one side steps once per interval
  void _showPage();

  uint8_t _page;
};

#endif  // HELP_CONSOLE_H
