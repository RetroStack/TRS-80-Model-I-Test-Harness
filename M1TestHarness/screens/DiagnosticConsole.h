#ifndef DIAGNOSTIC_CONSOLE_H
#define DIAGNOSTIC_CONSOLE_H

#include <ConsoleScreen.h>

#include "../LineList.h"
#include "../Timing.h"
#include "../test_types.h"

class DiagnosticConsole : public ConsoleScreen {
 public:
  // launchedFromMenu: run on request from the main menu instead of as part of
  // the boot chain. Such a run does not auto-forward and returns to the menu.
  explicit DiagnosticConsole(bool launchedFromMenu = false);
  bool open() override;
  void close() override;
  void loop() override;
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

 private:
  // What one run found. Defined with the checks, in the .cpp.
  struct Results;

  // The run, in this order. The second and third return false when they
  // aborted it.
  void _listenForModel1();
  bool _checkTestInactive();
  bool _activateTest();
  void _runBusChecks(Results& results);
  void _releaseTest(Results& results);
  void _runResetButtonCheck(Results& results);
  void _printResults(const Results& results);
  TestOutcome _printOverall(const Results& results);
  void _finish(TestOutcome overall);

  void _abortBusTests(bool testWasDriven, uint16_t lowSamples);
  void _logBusResults(const Results& results);
  void _beginStep(const __FlashStringHelper* label, uint8_t progress);
  void _endStep(uint8_t progress);
  void _printSectionTitle(const __FlashStringHelper* title);
  void _printPass();
  void _printLineList(const __FlashStringHelper* label, uint16_t mask, uint8_t width,
                      LineList::Namer namer);

  OneShotTimer _autoForward;  // see AutoForward.h
  bool _launchedFromMenu;
  // The bus is not usable: a TEST* check failed and the bus tests did not
  // run, or TEST* was not released after them. The way on is the main menu.
  bool _aborted;
  // RAS* or RD* moved while the check listened, before it took the bus
  // (Presence.h). Without that, a row of stuck lines is first of all a
  // machine that is off or not connected.
  bool _modelRunning;
};

#endif  // DIAGNOSTIC_CONSOLE_H
