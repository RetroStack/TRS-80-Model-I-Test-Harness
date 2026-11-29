#ifndef ABOUT_CONSOLE_H
#define ABOUT_CONSOLE_H

#include <ConsoleScreen.h>

#include "../../Buttons.h"
#include "../../PageWaitCue.h"

// About: what this unit is - version, build, library, display, the settings
// that matter for a report, and how much RAM is free right now.
//
// RIGHT writes the same and what the tests said when they last ran to the
// serial log (logSystemReport()). Every other button leads back to the main
// menu. It does not touch the Model I.
class AboutConsole : public ConsoleScreen {
 public:
  PAGE_WAIT_CUE

  AboutConsole();
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

 private:
  JoystickRepeat _joystickRepeat;  // a stick held right sends the report once
};

#endif  // ABOUT_CONSOLE_H
