#ifndef BUS_CHECK_CONSOLE_H
#define BUS_CHECK_CONSOLE_H

#include <ConsoleScreen.h>

#include "../BusLineCheck.h"
#include "../Crosstalk.h"
#include "../LineList.h"
#include "../PackedText.h"
#include "../Target.h"
#include "../Timing.h"
#include "../test_types.h"

// The bus check: looks for lines of the Model I's bus that are stuck, checks
// that TEST* can be asserted and is released again, and that the RESET
// button reaches SYS_RES*. In the boot chain after Target, before hardware
// detection; "Bus Check" in the main menu.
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
// moves on by itself, unless the result is FAIL, which stays on the screen:
// to hardware detection, or to the main menu where the target is an
// Expansion Interface alone or its outward connector, where lines are held
// on a cable with nothing found on it, or where detection would drive a line
// found held (_detectionFollows(), Target.h). Run from the main menu
// or from Diagnosis, a button leads back there (backToDiagnosis(); to
// Diagnosis in a run of all tests by itself, after a countdown) - and where
// nobody pressed RESET in time, RIGHT waits for it again, that step alone
// (_run()). When TEST* could not be asserted, or was not released, the bus
// is not usable: the way on is the main menu, or Diagnosis where the check
// was opened from there, and nothing moves on by itself.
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
  // What the RESET dialogue found (_verifyResetButton()), and what one run
  // found; the checks on the pins are in BusChecks.h.
  struct ResetButtonTestResult {
    // PASS: SYS_RES* went LOW on the press and HIGH on release.
    // FAIL: SYS_RES* was LOW from the start, or the release never came.
    // INCONCLUSIVE: nobody pressed RESET in time.
    TestOutcome outcome;
    bool pressSeen;  // a press was seen and SYS_RES* was still LOW 100 ms later
  };

  // What one run found.
  struct Results {
    BusLineCheck::StuckLines data;
    BusLineCheck::StuckLines address;
    BusLineCheck::ControlResult control;
    ResetButtonTestResult reset;
    bool resetRun;  // false with an Expansion Interface alone: `reset` is then a filler

    // The data lines as they were read, before what a Japanese board's pack
    // holds was taken out of `data` (RevisionHints.h), and of those held high
    // the ones that gave way when driven LOW: for the evidence, as below.
    BusLineCheck::StuckLines dataAsRead;
    uint8_t dataGaveWay;
    bool heldByPack;     // the board is set to a Japanese one and lines gave way: not counted
    bool looksLikePack;  // it is not set so, and all eight were held high and gave way

    // The control lines as they were read, before what a Rev A holds by
    // design was taken out of `control` (RevisionHints.h): for the evidence,
    // which is about what the lines do and not about what is forgiven.
    BusLineCheck::StuckLines controlAsRead;
    bool heldAsRevA;     // the board is set to Rev A and holds RAS*, CAS* or MUX: not counted
    bool looksLikeRevA;  // it is not set to Rev A and holds exactly those three

    // Whether TEST* read HIGH once the harness had let go of it, and how many
    // of the CONFIRM_LOOPS samples read LOW.
    TestOutcome testRelease;
    uint16_t releaseLowSamples;

    // Lines that follow each other (Crosstalk.h). SKIPPED: lines are stuck,
    // and a stuck line follows nothing or everything. `crosstalk` is valid
    // when DONE.
    enum class CrosstalkRun : uint8_t { SKIPPED, DONE };
    CrosstalkRun crosstalkRun;
    Crosstalk::Result crosstalk;

    bool crosstalkDone() const {
      return crosstalkRun == CrosstalkRun::DONE;
    }
    bool crosstalkSkipped() const {
      return crosstalkRun == CrosstalkRun::SKIPPED;
    }

    // Pairs of lines were found. The check is experimental (config.h): that is
    // INCONCLUSIVE, not FAIL, until it has been confirmed on a machine that is
    // known to be good.
    TestOutcome crosstalkOutcome() const {
      return crosstalkDone() && crosstalk.count > 0 ? TestOutcome::INCONCLUSIVE : TestOutcome::PASS;
    }
  };

  // The run, then its steps in this order. _checkTestInactive() and
  // _activateTest() return false when they aborted it.
  void _run();
  bool _runChecks(Results& results);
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
  bool _offersResetAgain() const;
  void _showFooter();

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
  // What the run found, kept for RIGHT's wait for RESET again: on the heap
  // with the screen.
  Results _results;
  bool _resetAgain;  // RIGHT asked for the reset step again: loop() runs it
};

#endif  // BUS_CHECK_CONSOLE_H
