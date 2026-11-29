#ifndef WELCOME_CONSOLE_H
#define WELCOME_CONSOLE_H

#include <ConsoleScreen.h>

#include "../PageWaitCue.h"
#include "../Timing.h"

// The first screen after the logo: what the harness is, that its tests
// overwrite the Model I's memory, and what comes next. It does not touch the
// Model I.
//
// It moves on to Target - and from there to the bus check - after five
// seconds or on a button. MENU leads past Target, the bus check and hardware
// detection, straight to the main menu.
class WelcomeConsole : public ConsoleScreen {
 public:
  PAGE_WAIT_CUE

  WelcomeConsole();
  void loop() override;
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

 private:
  OneShotTimer _autoForward;  // see AutoForward.h
};

#endif  // WELCOME_CONSOLE_H
