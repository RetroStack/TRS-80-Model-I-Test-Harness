#ifndef DIAGNOSTIC_CONSOLE_H
#define DIAGNOSTIC_CONSOLE_H

#include <ConsoleScreen.h>

#include "../Timing.h"

// Forward declaration of result structures
struct ResetButtonTestResult;

class DiagnosticConsole : public ConsoleScreen {
 private:
 public:
  // launchedFromMenu: run on request from the main menu instead of as part of
  // the boot chain. Such a run does not auto-forward and returns to the menu.
  explicit DiagnosticConsole(bool launchedFromMenu = false);
  bool open() override;
  void close() override;
  void loop() override;
  Screen *actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 private:
  void _executeOnce() override;
  ResetButtonTestResult verifyResetButton();

  OneShotTimer _autoForward;  // see AutoForward.h
  bool _launchedFromMenu;
  bool _aborted;  // the TEST* check failed and the bus tests did not run
};

#endif  // DIAGNOSTIC_CONSOLE_H
