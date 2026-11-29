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
// touch the Model I. A panel 128 pixels high or lower shows a page a
// screenful at a time, with the page in the title and the buttons on the
// last line: UP and DOWN move a screenful, and past the end of a page to the
// next one.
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
  // The small panels: how many lines of text a screenful has.
  uint8_t _linesPerPart();

  uint8_t _page;
  uint8_t _part;   // the screenful of the page, on the small panels
  uint8_t _lines;  // and how many lines the page takes there
};

#endif  // HELP_CONSOLE_H
