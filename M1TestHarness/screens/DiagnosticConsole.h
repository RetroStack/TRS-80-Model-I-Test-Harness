#ifndef DIAGNOSTIC_CONSOLE_H
#define DIAGNOSTIC_CONSOLE_H

#include <ConsoleScreen.h>

#include "../LineList.h"
#include "../Timing.h"

// Forward declaration of result structures
struct ResetButtonTestResult;

class DiagnosticConsole : public ConsoleScreen {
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

  void _abortBusTests(bool testWasDriven);
  void _beginStep(const __FlashStringHelper *label, uint8_t progress);
  void _endStep(uint8_t progress);
  void _printSectionTitle(const __FlashStringHelper *title);
  void _printPass();
  void _printLineList(const __FlashStringHelper *label, uint16_t mask, uint8_t width,
                      LineList::Namer namer);

  OneShotTimer _autoForward;  // see AutoForward.h
  bool _launchedFromMenu;
  bool _aborted;  // the TEST* check failed and the bus tests did not run
};

#endif  // DIAGNOSTIC_CONSOLE_H
