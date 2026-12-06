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
//
// Help is this screen too (Mode::HELP): one page, a QR code to the user
// guide, its short link and what the LED's colours say. Only MENU acts
// there. A class of its own would take some 62 bytes of static RAM for its
// table of virtual functions, which the OLED images do not have.
class AboutConsole : public ConsoleScreen {
 public:
  PAGE_WAIT_CUE

  enum class Mode : uint8_t { ABOUT, HELP };

  explicit AboutConsole(Mode mode = Mode::ABOUT);
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

 private:
  JoystickRepeat _joystickRepeat;  // a stick held right sends the report once
  Mode _mode;

  void _showHelp();
};

#endif  // ABOUT_CONSOLE_H
