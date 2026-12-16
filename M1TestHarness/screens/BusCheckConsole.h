#ifndef BUS_CHECK_CONSOLE_H
#define BUS_CHECK_CONSOLE_H

#include <ConsoleScreen.h>

#include "../LineList.h"
#include "../PackedText.h"
#include "../Target.h"
#include "../Timing.h"
#include "../test_types.h"

namespace BusLineCheck {
struct StuckLines;
}

// The bus check: looks for lines of the Model I's bus that are stuck, checks
// that TEST* can be asserted and is released again, and that the RESET
// button reaches SYS_RES*. It is the second screen of the boot chain and
// "Bus Check" in the main menu.
//
// What it does to the Model I. It stops the library (open()) and works on the
// pins itself, through Model1LowLevel and ControlLines (BusChecks.h). TEST*
// is driven directly, so DRAM is not refreshed while the checks hold the
// bus - a few seconds - and the machine's memory is lost. It drives one line
// at a time, briefly, and writes to no address. close() starts the library
// again.
//
// How it ends. It waits for the operator once: five seconds for a press of
// RESET. Its results open with the verdict and what it found, the sections of
// each check below (docs/conventions.md, 2.1). In the boot chain it then
// moves on to hardware detection by itself,
// unless the result is FAIL, which stays on the screen. Run from the menu, a
// button leads back to it. When TEST* could not be asserted, or was not
// released, the bus is not usable: the way on is the main menu, and nothing
// moves on by itself.
class BusCheckConsole : public ConsoleScreen {
 public:
  // onRequest: run on request - from the main menu or from Diagnosis - instead
  // of as part of the boot chain. Such a run does not auto-forward, and a
  // button leads back where it was opened from.
  explicit BusCheckConsole(bool onRequest = false);
  bool open() override;
  void close() override;
  void loop() override;
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

 private:
  // What the RESET dialogue found, and what one run found. Defined in the
  // .cpp; the checks on the pins are in BusChecks.h.
  struct ResetButtonTestResult;
  struct Results;

  // The run, then its steps in this order. _checkTestInactive() and
  // _activateTest() return false when they aborted it.
  void _run();
  void _listenForModel1();
  bool _checkTestInactive();
  bool _activateTest();
  void _runBusChecks(Results& results);
  void _releaseTest(Results& results);
  void _runResetButtonCheck(Results& results);
  ResetButtonTestResult _verifyResetButton();
  void _printOverall(const Results& results, TestOutcome overall);
  void _printOneStuck(const Results& results);
  void _printResults(const Results& results);
  static TestOutcome _overallOf(const Results& results);
  static uint8_t _inconclusiveCount(const Results& results);
  static uint8_t _stuckLineCount(const Results& results);
  TestOutcome _announceOverall(const Results& results);
  void _beginAbort(bool testWasDriven);
  void _logAbort(bool testWasDriven, uint16_t lowSamples);
  void _finish(TestOutcome overall);

  void _abortBusTests(bool testWasDriven);
  void _logBusResults(const Results& results);
  void _recordEvidence(const Results& results);
  static PackedText _intLowText();
  void _recordHeldLines(const Results& results);
  bool _detectionFollows() const;
  uint8_t _beginStep(PackedText label, PackedText shortLabel, uint8_t progress);
  void _endStep(uint8_t used, uint8_t progress);
  void _printSectionTitle(PackedText title);
  void _printPass();
  // A section's verdict in `ink`, indented and wrapped ("  FAIL (not
  // released)"), and under it, indented, what it means.
  void _printFinding(uint16_t ink, PackedText verdict, PackedText explanation);
  void _printLineList(const __FlashStringHelper* label, uint16_t mask, uint8_t width,
                      LineList::Namer namer);
  // A bus's title and its stuck lines; false, and no list, when none is stuck.
  bool _printBusSection(PackedText title, const BusLineCheck::StuckLines& lines, uint8_t width,
                        LineList::Namer namer);

  OneShotTimer _autoForward;  // see AutoForward.h
  bool _onRequest;            // opened from a menu, not by the boot chain
  bool _ready;                // the run has said what it found: buttons count
  // What this run does and leaves out for what is on the cable (Target.h),
  // and whether it found a fault: both decide where the start goes next.
  Target::BusCheckPlan _plan;
  bool _failed;
  // The bus is not usable: a TEST* check failed and the bus tests did not
  // run, or TEST* was not released after them. The way on is the main menu.
  bool _aborted;
  // Something holds TEST* LOW: before the harness drove it, or after it let
  // go. The pin stays an input when the screen closes, where the library
  // would drive it HIGH against whatever holds it.
  bool _testHeldLow;
  // RAS* or RD* moved while the check listened, before it took the bus
  // (Presence.h). Without that, a row of stuck lines is first of all a
  // machine that is off or not connected.
  bool _modelRunning;
};

#endif  // BUS_CHECK_CONSOLE_H
