#ifndef WELCOME_CONSOLE_H
#define WELCOME_CONSOLE_H

#include <ConsoleScreen.h>

#include "../Timing.h"

class WelcomeConsole : public ConsoleScreen {
 private:
 public:
  WelcomeConsole();
  void loop() override;
  Screen *actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 private:
  void _executeOnce() override;
  OneShotTimer _autoForward;  // see AutoForward.h
};

#endif  // WELCOME_CONSOLE_H
