#include "./BusCheckConsole.h"

#include <Arduino.h>
#include <Model1LowLevel.h>

#include "../AutoForward.h"
#include "../Bits.h"
#include "../BusChecks.h"
#include "../BusIo.h"
#include "../BusLineCheck.h"
#include "../BusScope.h"
#include "../ConsoleAccess.h"
#include "../ConsoleStyle.h"
#include "../ControlLines.h"
#include "../Crosstalk.h"
#include "../LineList.h"
#include "../Presence.h"
#include "../ProbeEvidence.h"
#include "../RevisionHints.h"
#include "../ScreenFactory.h"
#include "../StatusLed.h"
#include "../Texts.h"
#include "../globals.h"
#include "../test_types.h"
#include "./HardwareDetectionConsole.h"
#include "./MainMenu.h"
#include "./diagnosis/DiagnosisConsole.h"

namespace {

// What the takeover gate and the ledger call this test.
const __FlashStringHelper* busCheckWho() {
  return F("bus check");
}

// The RESET button let go, after a press and in the check that waits for one.
PackedText busCheckResetReleased() {
  return TX("RESET released.");
}

}  // namespace

// What the RESET dialogue found (_verifyResetButton()).
struct BusCheckConsole::ResetButtonTestResult {
  // PASS: SYS_RES* went LOW on the press and HIGH on release.
  // FAIL: SYS_RES* was LOW from the start, or the release never came.
  // INCONCLUSIVE: nobody pressed RESET in time.
  TestOutcome outcome;
  bool pressSeen;  // a press was seen and SYS_RES* was still LOW 100 ms later
};

// What one run found.
struct BusCheckConsole::Results {
  BusChecks::StuckLines data;
  BusChecks::StuckLines address;
  BusChecks::ControlBusVerificationResult control;
  ResetButtonTestResult reset;
  bool resetRun;  // false with an Expansion Interface alone: `reset` is then a filler

  // The data lines as they were read, before what a Japanese board's pack
  // holds was taken out of `data` (RevisionHints.h), and of those held high
  // the ones that gave way when driven LOW: for the evidence, as below.
  BusChecks::StuckLines dataAsRead;
  uint8_t dataGaveWay;
  bool heldByPack;     // the board is set to a Japanese one and lines gave way: not counted
  bool looksLikePack;  // it is not set so, and all eight were held high and gave way

  // The control lines as they were read, before what a Rev A holds by
  // design was taken out of `control` (RevisionHints.h): for the evidence,
  // which is about what the lines do and not about what is forgiven.
  BusChecks::StuckLines controlAsRead;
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

BusCheckConsole::BusCheckConsole(bool onRequest) : ConsoleScreen() {
  _onRequest = onRequest;
  _ready = false;
  _aborted = false;
  _testHeldLow = false;
  _modelRunning = false;
  _plan = Target::busCheckPlan(Target::Kind::UNKNOWN);
  _failed = false;

  setTitleF(ScreenName::busCheck());

  clearButtonItems();
}

void BusCheckConsole::loop() {
  ConsoleScreen::loop();
  autoForwardIfDue(_autoForward, *this);  // last: the screen it asks for follows loop()
}

bool BusCheckConsole::open() {
  bool result = ConsoleScreen::open();

  enterLowLevelMode();

  return result;
}

void BusCheckConsole::close() {
  StatusLed::off();

  // Restart Model1 when leaving diagnostic screen (see exitLowLevelMode()).
  exitLowLevelMode();
  // The library has just made TEST* an input with its pull-up on. A line that
  // something holds LOW is not the harness's to pull up: the pull-up goes off
  // again. The bus stays refused (BusScope.h) until a Bus Check finds the line
  // free.
  if (_testHeldLow) {
    releaseTestPin(false);
  }

  ConsoleScreen::close();
}

// An abort is three steps: _beginAbort(), _logAbort() - with the verdict
// that opens the page - and, after the text that says why, _abortBusTests().
//
// testWasDriven: the pin is an output driving LOW, so the Z80 is held off its
// bus until the pin is released.

// The start of an abort, before its text: the LED and " FAIL" after the
// step's label, as soon as it has failed; then TEST* is let go - released as
// the library releases it, an input and then its pull-up, if the harness
// drives it, so the Z80 is not held off its bus while the text prints - and
// the text begins a clean page, which waits for a button: printed in the
// run's auto-clear, its first lines were cleared on a panel of twelve lines
// or fewer.
void BusCheckConsole::_beginAbort(bool testWasDriven) {
  StatusLed::show(TestOutcome::FAIL);
  printLineIn(*this, Ink::FAIL, TX(" FAIL"));
  if (testWasDriven) {
    releaseTestPin();
  } else {
    Model1LowLevel::configWriteTEST(INPUT);
  }
  Paging::newPage(*this);
  setPagingMode(PAGING_WAIT_BUTTON);
}

// The abort's verdict, right after _beginAbort(): its lines in the log, the
// menu mark and the evidence come before the text, whose page waits for a
// button on a small panel - and they would wait with it. TEST* is let go,
// so the log may be written. lowSamples: how many of the CONFIRM_LOOPS
// samples of the pin read LOW. Then the page opens with the verdict, in the
// form of every result (conventions 2.1): FAIL, which the menu keeps - a
// fault was measured - and that the run stopped.
void BusCheckConsole::_logAbort(bool testWasDriven, uint16_t lowSamples) {
  Globals.logger.errF(testWasDriven
                          ? F("Diag: TEST* pin does not read LOW when driven (%u of %u LOW)")
                          : F("Diag: TEST* LOW before the harness drives it (%u of %u LOW)"),
                      lowSamples, BusChecks::CONFIRM_LOOPS);
  logErr(TX("Diag: RESULT ABORTED"));
  Globals.setLastOutcome(TestArea::BUS_CHECK, TestOutcome::FAIL);  // as the LED shows it
  Globals.setBridgedLines(nullptr);                                // no crosstalk check ran

  // For the diagnosis: which of the two it was. Nothing else was asked.
  Probes::Findings findings;
  findings.clear();
  ProbeEvidence::ofTestAtRest(!testWasDriven, findings);
  if (testWasDriven) {
    findings.note(Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_HIGH), false);
  }
  Globals.recordEvidence(findings, busCheckWho(), TestArea::BUS_CHECK);

  printVerdict(*this, TestOutcome::FAIL);
  printLine(*this, TX("Bus tests aborted."));
}

// The end of a run that could not take the bus: the message's last lines and
// no automatic continuation.
//
// Returning to the screen loop matters. An endless loop here once left the
// buttons dead with only a power cycle as the way out, and it was reachable
// without any action, because the welcome screen forwards here by itself. The
// auto-forward timer is not armed either: it would show the error for five
// seconds and then move on to hardware detection, which takes the bus that
// has just failed its check. After an abort the next screen is the main menu,
// or Diagnosis where it opened this one (see actionTaken), where the
// diagnostic can be run again.
void BusCheckConsole::_abortBusTests(bool testWasDriven) {
  println();
  printWrappedIn(*this, Ink::TEXT, TX("Fix, then run Bus Check from the main menu."));
  println();
  printPrompt(*this, Text::pressForWayBack());

  _autoForward.cancel();
  _aborted = true;
  _testHeldLow = !testWasDriven;  // TEST* was let go in _beginAbort()
}

// What the three bus checks found, for the log. Called with the bus given
// back. A bus is one line when nothing is stuck, and names its lines when
// something is - the names the screen shows.
void BusCheckConsole::_logBusResults(const Results& results) {
  BusChecks::logStuckLines(F("data"), results.data, 8, LineList::dataLineName);
  BusChecks::logStuckLines(F("address"), results.address, 16, LineList::addressLineName);
  BusChecks::logStuckLines(F("control"), results.control.lines, ControlLines::COUNT,
                           LineList::controlLineName);
  if (results.heldAsRevA) {
    // The masks above are what is counted, without the three; these are
    // what was read, which the ledger keeps.
    logInfo(TX("Diag: RAS*, CAS*, MUX held by the board, as a Rev A does - not "
               "counted (read high=%04X low=%04X)"),
            results.controlAsRead.stuckHigh, results.controlAsRead.stuckLow);
  }
  if (results.looksLikeRevA) {
    logWarn(TX(
        "Diag: RAS*, CAS* HIGH and MUX LOW is what a Rev A holds - set Board Rev if this is one"));
  }
  if (results.heldByPack) {
    // As for a Rev A: the mask above is what is counted, these are what was
    // read and what gave way.
    logInfo(TX("Diag: data held HIGH by the board's 4.7k pack - not counted (read stuckHigh=%04X "
               "gaveWay=%02X)"),
            results.dataAsRead.stuckHigh, results.dataGaveWay);
  }
  if (results.looksLikePack) {
    logWarn(
        TX("Diag: D0-D7 held HIGH but give way to LOW, as on a Japanese board - set Board Rev "
           "if this is one"));
  }
  if (results.control.intLow) {
    logWarn(TX("Diag: INT* reads LOW - %S"), Globals.getTarget() == Target::Kind::MODEL_I
                                                 ? F("held, and Target has no Expansion Interface")
                                                 : F("normal with an Expansion Interface"));
  }
  if (results.control.intAckLow) {
    logWarn(TX("Diag: INT_ACK* reads LOW while the bus is held - expected HIGH"));
  }

  // The pairs of lines that follow each other, by name as on the screen.
  if (results.crosstalkSkipped()) {
    logWarn(TX("Diag: crosstalk not run, lines are stuck"));
  } else if (results.crosstalkDone()) {
    const Crosstalk::Result& crosstalk = results.crosstalk;
    for (uint8_t i = 0; i < crosstalk.count; i++) {
      char a[LineList::MAX_NAME_LENGTH + 1];
      char b[LineList::MAX_NAME_LENGTH + 1];
      Crosstalk::lineName(crosstalk.pairs[i].a, a);
      Crosstalk::lineName(crosstalk.pairs[i].b, b);
      logWarn(TX("Diag: crosstalk %s - %s"), a, b);
    }
    // Not judged: the lines LOW at rest and those left out. A pair found is
    // a warning.
    const uint16_t control = (uint16_t)(crosstalk.idleLow.control | crosstalk.leftOut);
    logByOutcome(crosstalk.count == 0 ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE,
                 TX("Diag: crosstalk pairs=%u more=%S notJudged data=%02X address=%04X "
                    "control=%03X"),
                 crosstalk.count, Text::yesNo(crosstalk.more), crosstalk.idleLow.data,
                 crosstalk.idleLow.address, control);
  }

  // Whether the bus went back to the Z80, with what was read.
  logByOutcome(results.testRelease, TX("Diag: TEST* release %S (%u of %u LOW)"),
               Text::outcomeWord(results.testRelease), results.releaseLowSamples,
               BusChecks::CONFIRM_LOOPS);
}

// One step of the run on screen: its label - the short one where the line
// would not fit (printStep()) - then " done" when it returns. _beginStep()
// returns the columns the label took, for _endStep().
uint8_t BusCheckConsole::_beginStep(PackedText label, PackedText shortLabel, uint8_t progress) {
  const uint8_t used = printStep(*this, label, shortLabel, TX(" done"));
  setProgressValue(progress);
  return used;
}

void BusCheckConsole::_endStep(uint8_t used, uint8_t progress) {
  printStepResult(*this, used, TX(" done"));
  setProgressValue(progress);
}

void BusCheckConsole::_printSectionTitle(PackedText title) {
  setTextInk(*this);
  printLine(*this, title);
}

void BusCheckConsole::_printPass() {
  printLineIn(*this, Ink::PASS, TX("  PASS"));
}

void BusCheckConsole::_printFinding(uint16_t ink, PackedText verdict, PackedText explanation) {
  printWrappedIn(*this, ink, verdict, 2);
  printWrappedIn(*this, Ink::TEXT, explanation, 2);
}

// A bus's section of the results: its title, and the lines found stuck HIGH
// and LOW, in the ink of a failure. False when none is: the caller says what
// that means.
bool BusCheckConsole::_printBusSection(PackedText title, const BusLineCheck::StuckLines& lines,
                                       uint8_t width, LineList::Namer namer) {
  _printSectionTitle(title);
  if (!lines.any()) {
    return false;
  }
  setInk(*this, Ink::FAIL);
  _printLineList(F("  Stuck HIGH: "), lines.stuckHigh, width, namer);
  _printLineList(F("  Stuck LOW: "), lines.stuckLow, width, namer);
  return true;
}

// Prints `label` and the names of the lines in `mask`, each with its own
// name ("A1, A2, A12"). A list too long for the display continues on indented
// lines and is cut between names. Prints nothing for an empty mask.
void BusCheckConsole::_printLineList(const __FlashStringHelper* label, uint16_t mask, uint8_t width,
                                     LineList::Namer namer) {
  if (mask == 0) {
    return;
  }
  // Characters per display line, at most what the buffer has room for.
  char text[BusChecks::LIST_COLUMNS + LineList::MAX_NAME_LENGTH + 2];
  const uint16_t displayColumns = _getContentWidth() / 6;
  const uint8_t columns =
      displayColumns < BusChecks::LIST_COLUMNS ? (uint8_t)displayColumns : BusChecks::LIST_COLUMNS;
  const uint8_t indent = 4;
  const uint8_t labelLength = (uint8_t)strlen_P((PGM_P)label);

  print(label);
  uint8_t room = columns > labelLength ? (uint8_t)(columns - labelLength) : 0;
  uint8_t from = 0;
  while (from < width) {
    from = LineList::format(namer, mask, width, from, room, text);
    println(text);
    if (from < width) {
      printText(*this, TX("    "));
      room = columns > indent ? (uint8_t)(columns - indent) : 0;
    }
  }
}

// Buttons count once the run has said what it found: a press before it,
// in the moment before the screen has said what it is, would skip it.
void BusCheckConsole::_executeOnce() {
  _run();
  // However the run ends, a button leads where its prompt says
  // (actionTaken()): the footer says it too (conventions 2.4).
  showOneHint(*this, _detectionFollows() ? F("Any:Detect") : Hint::anyBack());
  _ready = true;
}

// On a panel 128 pixels high or lower the intro is one line, and the
// refusal on the outward connector four more - the refusal, what to do, and
// the way back in two: the five a page that can wait holds there
// (Paging::pageLines()).
void BusCheckConsole::_run() {
  Paging::newPage(*this);
  setTextSize(1);
  printLineIn(*this, Ink::TEXT, TX("Checking the bus."));

  setProgressValue(0);
  if (busMustNotBeTaken(busCheckWho())) {
    // Every step of this check drives a line. No result, in the log and the
    // menu's mark, before the text: the refusal every test shows here, which
    // stands for a SKIPPED on the screen (conventions 2.1).
    logErr(TX("Diag: RESULT SKIPPED bus must not be taken"));
    Globals.setLastOutcome(TestArea::BUS_CHECK, NoVerdict::SKIPPED);
    Globals.setBridgedLines(nullptr);
    printBusRefused(*this);
    printPrompt(*this, Text::pressForWayBack());
    _aborted = true;  // the next screen is the main menu, or Diagnosis
    return;
  }
  // What the check does on this target. An Expansion Interface alone has no
  // RESET to press: it says so below.
  _plan = Target::busCheckPlan(Globals.getTarget());
  if (_plan.resetButton) {
    setInk(*this, Ink::PROMPT);
    if (isSmallDisplay()) {
      printLine(*this, TX("Press RESET if asked."));
    } else {
      printWrapped(*this, TX("Then: press RESET on the Model I when asked to."));
      println();
    }
  }
  StatusLed::working();
  logInfo(TX("Diag: START from=%S target=%S board=%S"), _onRequest ? F("menu") : F("boot"),
          Globals.getTargetString(), Globals.getBoardRevisionString());

  // While the checks run, a full page is cleared and the run goes on: this
  // screen holds the Model I's bus without DRAM refresh and must not stop
  // there for a button.
  const ConsolePagingMode pagingAtEntry = getPagingMode();
  setAutoClearPaging(*this);

  if (_plan.listenForZ80) {
    _listenForModel1();
  } else {
    printWrappedIn(*this, Ink::TEXT,
                   TX("Expansion Interface alone: no Z80 to listen for, no RESET to "
                      "press; INT*, WAIT* and TEST* are read with the harness's pull-ups."));
    logInfo(TX("Diag: target %S, without the Model I's steps"), Globals.getTargetString());
  }
  if (!_checkTestInactive() || !_activateTest()) {
    return;  // aborted: the reason is on screen and in the log, TEST* is let go
  }

  // DRAM is not refreshed while this screen holds the bus, so nothing is
  // logged in between: what the checks found is logged once the bus is back.
  Results results;
  _runBusChecks(results);
  _releaseTest(results);
  _logBusResults(results);
  _recordHeldLines(results);
  _runResetButtonCheck(results);

  // The results are read, not watched. Run from the menu, a full page waits
  // for a button. At boot it waits as long as the boot chain allows, and
  // moves on by itself - unless something failed: then it waits for a
  // button there too.
  setPagingMode(_onRequest || _overallOf(results) == TestOutcome::FAIL ? PAGING_WAIT_BUTTON
                                                                       : pagingAtEntry);
  _recordEvidence(results);
  // The verdict before the pages - LED, menu mark and the RESULT line: a
  // full page waits for a button, and they would wait with it. Nothing is
  // logged while the results print, so the log's order is as it was. Then
  // the results' page opens with the verdict and what it found, and each
  // check's section follows (conventions 2.1, RESULT first).
  const TestOutcome overall = _announceOverall(results);
  _printOverall(results, overall);
  _printResults(results);
  _finish(overall);
}

// The lines found held, for the screens that would drive them (HeldLines.h).
// What a Rev A holds is left out, set or not: `control` no longer has it when
// the board is set to Rev A, and looksLikeRevA says it is exactly those three.
// What a Japanese board's pack holds is left out only when the board is set
// to one, when `data` no longer has it: a line that merely gives way to a
// LOW drive may be held by an output, which a RAM suite would write against.
// And the lines found following each other, for the ledger to say
// (BridgedLines.h): not run where lines are stuck.
void BusCheckConsole::_recordHeldLines(const Results& results) {
  Globals.setHeldLines(HeldLines::of(
      results.address.stuckHigh, results.address.stuckLow, (uint8_t)results.data.stuckHigh,
      (uint8_t)results.data.stuckLow, results.control.lines.stuckHigh,
      results.control.lines.stuckLow, results.looksLikeRevA));
  Globals.setBridgedLines(results.crosstalkDone() ? &results.crosstalk : nullptr);
}

// Whether the start goes on to hardware detection from here: not after an
// abort, not where Target says so, and not when Bus Check found a line held
// that detection would drive for as long as it runs.
bool BusCheckConsole::_detectionFollows() const {
  return !_onRequest && !_aborted &&
         Target::hardwareDetectionFollows(Globals.getTarget(), _failed) &&
         HeldLines::drivenHeld(Globals.getHeldLines(), false).bus == HeldLines::Bus::NONE;
}

// What INT* low means here. With an Expansion Interface it asks for its
// clock's interrupt; Target saying there is none makes it a line held LOW,
// which Diagnosis counts (_recordEvidence).
PackedText BusCheckConsole::_intLowText() {
  return Globals.getTarget() == Target::Kind::MODEL_I
             ? TX("INT* is LOW and Target says there is no Expansion Interface: held LOW, and "
                  "Diagnosis counts it.")
             : TX("INT* is LOW: normal with an Expansion Interface attached. Without one, it is "
                  "held LOW.");
}

// What the run found, line by line, for the diagnosis.
void BusCheckConsole::_recordEvidence(const Results& results) {
  Probes::Findings findings;
  findings.clear();
  ProbeEvidence::ofTestReleased(results.testRelease, findings);
  const ProbeEvidence::BusCheck found = {(uint8_t)results.dataAsRead.stuckHigh,
                                         (uint8_t)results.dataAsRead.stuckLow,
                                         results.address.stuckHigh,
                                         results.address.stuckLow,
                                         results.controlAsRead.stuckHigh,
                                         results.controlAsRead.stuckLow,
                                         results.control.intLow,
                                         results.control.intAckLow,
                                         _plan.judgeIntAck};
  // INT* low is held against the machine only where Target says there is
  // no Expansion Interface: an interface that asks reads the same. The
  // Rev G table, the one for a Model I alone, has a class for it (J4). A
  // target not set stays as before: it may be either.
  ProbeEvidence::ofBusCheck(found, Globals.getTarget() == Target::Kind::MODEL_I, findings);
  // SYS_RES* low from the start, with no press seen, is a line held low.
  if (results.resetRun) {
    ProbeEvidence::ofSysRes(results.reset.outcome == TestOutcome::FAIL && !results.reset.pressSeen,
                            findings);
  }
  // As far as they hold for this board: not the data lines a Japanese
  // board's pack holds high.
  ProbeEvidence::keepForBoard(Globals.getBoardRevision(), Globals.getHasLowerCaseMod(), findings);
  Globals.recordEvidence(findings, busCheckWho(), TestArea::BUS_CHECK);
}

// Before anything is driven: is a Model I running at the other end? The two
// lines are inputs here - open() has stopped the library - and stay inputs.
// The answer does not decide what is tested. It is what the texts further
// down start from when lines are stuck: a machine that is off reads like a
// board full of faults.
void BusCheckConsole::_listenForModel1() {
  setInk(*this, Ink::STEP);
  const PackedText silent = TX(" no activity");
  const uint8_t used =
      printStep(*this, TX("Listening for the Model I..."), TX("Model I..."), silent);

  ControlLines::release(ControlLine::RAS);
  ControlLines::release(ControlLine::RD);
  BusListener listener;
  const Presence::Activity activity = Presence::listen(listener, Presence::SAMPLES);
  _modelRunning = Presence::running(activity);

  // The log line after the screen's text, where it has always come: the
  // bench's bus-check-test-held-after-takeover times its fault from it.
  if (_modelRunning) {
    printStepResult(*this, used, TX(" running"));
  } else {
    setInk(*this, Ink::WARN);
    printStepResult(*this, used, silent);
    printWrapped(*this,
                 TX("Nothing moves on RAS* or RD*: the Model I is off, not connected, held in "
                    "reset, or its CPU does not run. The checks go on."),
                 2);
  }
  logByOutcome(_modelRunning ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE,
               TX("Diag: Model I %S (RAS* edges=%u RD* edges=%u in %u samples)"),
               _modelRunning ? F("running") : F("not seen"), activity.rasEdges, activity.rdEdges,
               activity.samples);
  if (!_modelRunning) {
    return;
  }
  // Lines that move are not a CPU that works. The ROM's keyboard scan is:
  // for the diagnosis, which has nothing else to say about the Z80.
  if (heardKeyboardScan(listener, F("Diag"))) {
    Globals.noteMachineRan(Text::keyboardScanOnBus());
  }
}

// TEST* must not be asserted before the harness asserts it. False when it
// is: the run has been aborted.
bool BusCheckConsole::_checkTestInactive() {
  setInk(*this, Ink::STEP);
  const PackedText high = TX(" OK (HIGH)");
  const uint8_t used = printStep(*this, TX("Checking TEST*..."), TX("TEST*..."), high);

  // First, whether TEST* is already LOW (it should not be). The line's
  // pull-up is on the main board; without one the Mega's own stands in, or
  // the line would read whatever it likes.
  releaseTestPin(_plan.sharedPullUps);
  delay(BusChecks::SETTLE_DELAY);

  // Confirm across many samples rather than deciding on one read. This is a
  // floating input when no Model I is attached, so a single sample makes the
  // outcome a coin toss.
  const uint16_t lowSamples = BusChecks::testLowSamples();
  if (lowSamples >= BusChecks::CONFIRM_LOOPS) {
    _beginAbort(false);
    _logAbort(false, lowSamples);
    printWrappedIn(*this, Ink::FAIL,
                   TX("TEST* reads LOW before the harness drives it: the bus cannot be taken."));
    println();
    setTextInk(*this);
    if (_modelRunning) {
      // With TEST* LOW at the Model I its CPU would be off the bus and
      // nothing would have moved: the LOW is on the harness's side.
      printWrapped(*this, TX("The Model I runs, so its own TEST* is not LOW: the harness's pin "
                             "does not reach it. Check TEST* on the cable and the shield."));
    } else {
      printWrapped(*this, Text::isModelIOn());
      printLine(*this, TX("Other causes:"));
      printWrapped(*this, TX("- Expansion device holds TEST*"));
      printWrapped(*this, TX("- TEST* shorted to GND"));
    }
    _abortBusTests(false);  // the pin was never driven
    return false;
  }
  printStepResult(*this, used, high);
  setProgressValue(2);
  return true;
}

// Asserts TEST* and reads the pin back. False when it does not read LOW: the
// run has been aborted. On true the harness holds the bus.
bool BusCheckConsole::_activateTest() {
  setInk(*this, Ink::STEP);
  const PackedText low = TX(" OK (pin LOW)");
  const uint8_t used =
      printStep(*this, TX("Taking the bus (TEST* LOW)..."), TX("Taking bus..."), low);
  // TEST*, which takes the Model I's bus, asserted as the library asserts it:
  // the latch LOW, then the pin an output, so that it never drives HIGH.
  // Counted for the report first, outside the hold.
  countRawTakeover();
  assertTestPin();
  delay(BusChecks::SETTLE_DELAY);

  // Read the pin back. This is the harness reading its own output: it shows
  // that the pin went LOW, which a short to +5 V or a dead pin would prevent.
  // It cannot show that the line reaches the Z80 or that the Z80 let go of
  // the bus (BUSACK is not on the connector), and the text does not claim so.
  const uint16_t lowSamples = BusChecks::testLowSamples();
  if (lowSamples < BusChecks::TEST_ACTIVE_SAMPLES) {
    _beginAbort(true);
    _logAbort(true, lowSamples);
    printWrappedIn(*this, Ink::FAIL, TX("The TEST* pin does not read LOW when driven LOW."));
    println();
    printLineIn(*this, Ink::TEXT, TX("Possible causes:"));
    printWrapped(*this, TX("- TEST* shorted to +5V"));
    printWrapped(*this, TX("- Mega pin 47 or shield trace"));
    _abortBusTests(true);  // the pin drives LOW: release the Z80
    return false;
  }
  printStepResult(*this, used, low);
  setProgressValue(5);
  return true;
}

// The checks that need the bus. TEST* is asserted.
void BusCheckConsole::_runBusChecks(Results& results) {
  setInk(*this, Ink::STEP);
  uint8_t used = _beginStep(TX("Testing data bus..."), TX("Data bus..."), 10);
  results.data = BusChecks::verifyDataBus();
  // A Japanese board holds D0-D7 high through its 4.7k pack (RevisionHints.h):
  // each line held high is driven LOW for a moment. On a board set to one,
  // the lines that give way are the pack's and not counted. On any other they
  // stay stuck lines, and all eight giving way is a reason to ask whether the
  // setting is right - where a main board may be on the cable.
  results.dataAsRead = results.data;
  results.dataGaveWay = BusChecks::dataGivingWay((uint8_t)results.data.stuckHigh);
  results.heldByPack = RevisionHints::forgivePullUpPack(
      Globals.getBoardRevision(), results.data.stuckHigh, results.dataGaveWay);
  const Target::Kind target = Globals.getTarget();
  results.looksLikePack =
      familyOf(Globals.getBoardRevision()) != BoardFamily::JAPANESE &&
      (Target::hasModelI(target) || target == Target::Kind::UNKNOWN) &&
      RevisionHints::showsPullUpPack(results.data.stuckHigh, results.dataGaveWay);
  _endStep(used, 25);

  used = _beginStep(TX("Testing address bus..."), TX("Address bus..."), 30);
  results.address = BusChecks::verifyAddressBus();
  _endStep(used, 45);

  used = _beginStep(TX("Testing control signals..."), TX("Control bus..."), 50);
  results.control = BusChecks::verifyControlBus(_plan);
  // A Rev A keeps driving RAS* and CAS* high and MUX low with TEST* held
  // (docs/constraints.md, section 19). On a board set to Rev A that is how
  // it is built and no fault; on any other it is three stuck lines, and a
  // reason to ask whether the setting is right.
  results.controlAsRead = results.control.lines;
  const bool setToRevA = Globals.getBoardRevision() == BoardRevision::REV_A;
  results.heldAsRevA = setToRevA && RevisionHints::forgiveRevA(results.control.lines.stuckHigh,
                                                               results.control.lines.stuckLow);
  results.looksLikeRevA =
      !setToRevA && RevisionHints::showsRevAPattern(results.control.lines.stuckHigh,
                                                    results.control.lines.stuckLow);
  _endStep(used, 65);

  // Lines that follow each other. Experimental (config.h): not yet proven on
  // a machine that is known to be good.
  results.crosstalk.count = 0;
  results.crosstalk.more = false;
  if (results.data.any() || results.address.any() || results.control.lines.any()) {
    results.crosstalkRun = Results::CrosstalkRun::SKIPPED;
  } else {
    used = _beginStep(TX("Testing crosstalk..."), TX("Crosstalk..."), 70);
    BusChecks::verifyCrosstalk(_plan, results.crosstalk);
    results.crosstalkRun = Results::CrosstalkRun::DONE;
    _endStep(used, 85);
  }
}

// The bus tests are done, so the bus goes back to the Z80 here - before
// everything that waits on the operator. The reset-button test only
// reads SYS_RES*, which needs no bus, and with the bus released a press
// of RESET restarts the Model I instead of acting on a halted Z80. The
// results that follow can wait at a paging prompt for as long as they
// like. DRAM is not refreshed while this screen holds the bus.
//
// Then it is checked that the bus did go back: the pin is made an input and
// the line is read. The Model I pulls TEST* up (R58, 4.7k), so a line that
// has been released reads HIGH every time. The rule is that of the check
// before the run (outcomeOfReleasedLine): LOW every time is a FAIL - the Z80
// is still held off its bus - and a line that reads both levels floats, which
// is what the pin does with no Model I attached: INCONCLUSIVE.
void BusCheckConsole::_releaseTest(Results& results) {
  const PackedText released = TX(" OK (released)");
  const uint8_t used = printStep(*this, TX("Releasing TEST*..."), TX("Releasing..."), released);
  // TEST* released as the library releases it: the pin an input, then its
  // pull-up on. It never drives HIGH.
  releaseTestPin();
  delay(BusChecks::SETTLE_DELAY);

  // No pull-up: what is read is the line, not the Mega - unless there is no
  // main board to pull it up, where the Mega's own has to.
  releaseTestPin(_plan.sharedPullUps);
  delay(BusChecks::SETTLE_DELAY);
  results.releaseLowSamples = BusChecks::testLowSamples();
  results.testRelease = outcomeOfReleasedLine(results.releaseLowSamples, BusChecks::CONFIRM_LOOPS);

  if (results.testRelease == TestOutcome::FAIL) {
    // Something holds the line LOW. The pin stays an input: driving it HIGH
    // against that would be a short. The next screen is the main menu (or
    // Diagnosis), as after an abort, because nothing that takes the bus can
    // work.
    _aborted = true;
    _testHeldLow = true;
    printLineIn(*this, Ink::FAIL, TX(" FAIL"));
    setInk(*this, Ink::STEP);
    return;
  }

  // Back to how the library leaves the line while it is idle: an input with
  // its pull-up on.
  Model1LowLevel::writeTEST(HIGH);
  printStepResult(*this, used,
                  results.testRelease == TestOutcome::PASS ? released : TX(" ? (floating)"));
}

// The one check that needs the operator, and no bus.
void BusCheckConsole::_runResetButtonCheck(Results& results) {
  results.resetRun = _plan.resetButton;
  if (!results.resetRun) {
    // No button to press. Neither a pass nor a fault: it does not count.
    results.reset.outcome = TestOutcome::PASS;
    results.reset.pressSeen = false;
    logInfo(TX("Diag: reset not run, no Model I"));
    return;
  }
  printStep(*this, TX("Testing reset button..."), TX("Reset button..."), nullptr);
  setProgressValue(87);    // Starting reset button test
  StatusLed::attention();  // the operator is asked to press RESET
  results.reset = _verifyResetButton();
  println();

  // FAIL has two causes, and the result says which: without a press that
  // was seen, SYS_RES* was LOW from the start.
  const unsigned int waitMs = (unsigned int)BusChecks::RESET_WAIT_MS;
  switch (results.reset.outcome) {
    case TestOutcome::PASS:
      logInfo(TX("Diag: reset PASS"));
      break;
    case TestOutcome::INCONCLUSIVE:
      logWarn(TX("Diag: reset INCONCLUSIVE, no press within %u ms"), waitMs);
      break;
    case TestOutcome::FAIL:
      Globals.logger.errF(results.reset.pressSeen
                              ? F("Diag: reset FAIL, not released within %u ms")
                              : F("Diag: reset FAIL, SYS_RES* LOW from the start for %u ms"),
                          waitMs);
      break;
  }
}

// Asks the operator to press RESET and watches SYS_RES*. It only reads the
// line, so it needs no bus; it prompts and reports on this screen.
BusCheckConsole::ResetButtonTestResult BusCheckConsole::_verifyResetButton() {
  ResetButtonTestResult result;
  result.outcome = TestOutcome::INCONCLUSIVE;  // until a press is seen through to its release
  result.pressSeen = false;

  // SYS_RES* is an input of the harness: it is only watched.
  delay(BusChecks::SETTLE_DELAY);

  // SYS_RES* is HIGH at rest.
  if (Model1LowLevel::readSYS_RES() == LOW) {
    // Already LOW: the operator is given time to let go of RESET.
    setInk(*this, Ink::WARN);
    println();
    printWrapped(*this, TX("SYS_RES* is already LOW. Release the RESET button."));
    println();

    if (!BusChecks::waitForSysRes(HIGH, BusChecks::RESET_WAIT_MS, 100)) {
      // Signal stuck low after 5 seconds - this is the failure case
      printWrappedIn(*this, Ink::FAIL, TX("SYS_RES* stuck LOW."));
      result.outcome = TestOutcome::FAIL;
      return result;
    }
    printWrappedIn(*this, Ink::PASS, busCheckResetReleased());

    println();  // Add some spacing before continuing
  }

  // Prompt user to press reset button
  setInk(*this, Ink::PROMPT);
  println();
  printWrapped(*this, TX("Press and release RESET on the Model I."));
  println();
  // The request goes on, in its ink, and so does the countdown after it.
  printText(*this, TX("Waiting for RESET: "));

  // SYS_RES was HIGH when this wait begins (or the function returned above),
  // so LOW now means it went from HIGH to LOW - the button was pressed.
  const bool pressed =
      BusChecks::waitForSysRes(LOW, BusChecks::RESET_WAIT_MS, BusChecks::RESET_PRESS_POLL_MS, this);
  println();
  if (!pressed) {
    setInk(*this, Ink::WARN);
    println();
    printWrapped(*this, TX("RESET: timeout."));
    // Timed out: the outcome stays INCONCLUSIVE - not a hardware issue.
    return result;
  }

  setInk(*this, Ink::PASS);
  printText(*this, TX("RESET pressed."));
  println();

  // Wait a moment to confirm the signal stays low
  delay(100);
  if (Model1LowLevel::readSYS_RES() == LOW) {
    result.pressSeen = true;
  }

  // Ask user to release button
  printWrappedIn(*this, Ink::PROMPT, TX("Release the RESET button."));

  // Wait for button release (signal goes back HIGH)
  if (BusChecks::waitForSysRes(HIGH, BusChecks::RESET_WAIT_MS, 50)) {
    printWrappedIn(*this, Ink::PASS, busCheckResetReleased());
    result.outcome = TestOutcome::PASS;
  } else if (result.pressSeen) {
    // The press was seen and SYS_RES stayed asserted, but the button was
    // never released. That is a stuck button or a stuck signal - a real
    // hardware issue, not the "operator did nothing" case.
    printWrappedIn(*this, Ink::FAIL, TX("RESET not released."));
    result.outcome = TestOutcome::FAIL;
  }

  return result;
}

// A section per check, and what the run did not check: under the verdict.
void BusCheckConsole::_printResults(const Results& results) {
  setProgressValue(95);

  if (!_printBusSection(TX("Data Bus Results:"), results.data, 8, LineList::dataLineName)) {
    _printPass();
  }
  if (results.heldByPack) {
    setTextInk(*this);
    printWrapped(*this,
                 TX("Held HIGH by the board's 4.7k pack, as on a Japanese board: not counted."), 2);
  }
  if (results.looksLikePack) {
    setInk(*this, Ink::WARN);
    printWrapped(*this,
                 TX("D0-D7 held HIGH that give way when driven LOW is what a Japanese board's "
                    "4.7k pack does. If this is one, set Board Rev: it is then no fault."),
                 2);
  }

  if (!_printBusSection(TX("Address Bus Results:"), results.address, 16,
                        LineList::addressLineName)) {
    _printPass();
  }

  if (_printBusSection(TX("Control Bus Results:"), results.control.lines, ControlLines::COUNT,
                       LineList::controlLineName)) {
    // Not part of the failure, but worth knowing next to it.
    setInk(*this, Ink::WARN);
    if (results.control.intLow) {
      printWrapped(*this, _intLowText(), 2);
    }
    if (results.control.intAckLow) {
      printWrapped(*this, TX("INT_ACK* is LOW (expected HIGH)"), 2);
    }
  } else if (results.control.intLow || results.control.intAckLow) {
    if (results.control.intLow) {
      _printFinding(Ink::WARN, TX("INCONCLUSIVE (INT* is LOW)"), _intLowText());
    }
    if (results.control.intAckLow) {
      _printFinding(Ink::WARN, TX("INCONCLUSIVE (INT_ACK* is LOW)"),
                    TX("INT_ACK* should read HIGH while the Z80 is off its bus. Check the line "
                       "for a short to GND, then the gate that drives it (Z73 on US boards)."));
    }
  } else {
    _printPass();
  }
  if (results.heldAsRevA) {
    setTextInk(*this);
    printWrapped(*this,
                 TX("RAS*, CAS* and MUX are held by the board, as a Rev A does: not counted."), 2);
  }
  if (results.looksLikeRevA) {
    setInk(*this, Ink::WARN);
    printWrapped(*this,
                 TX("RAS*, CAS* HIGH and MUX LOW is what a Rev A board holds. If this is "
                    "one, set Board Rev: it is then no fault."),
                 2);
  }

  if (results.crosstalkDone()) {
    _printSectionTitle(TX("Crosstalk Results:"));
    const Crosstalk::Result& crosstalk = results.crosstalk;
    if (crosstalk.count == 0) {
      _printPass();
    } else {
      printWrappedIn(*this, Ink::WARN, TX("INCONCLUSIVE (lines follow)"), 2);
      for (uint8_t i = 0; i < crosstalk.count; i++) {
        char name[LineList::MAX_NAME_LENGTH + 1];
        printText(*this, TX("    "));
        Crosstalk::lineName(crosstalk.pairs[i].a, name);
        print(name);
        print(F(" - "));
        Crosstalk::lineName(crosstalk.pairs[i].b, name);
        println(name);
      }
      if (crosstalk.more) {
        printLine(*this, TX("    and more"));
      }
      setTextInk(*this);
      printWrapped(*this,
                   TX("The two lines of a pair went LOW together, every time one of them was "
                      "pulled LOW: they may be bridged. This check is experimental. Confirm it "
                      "on a machine that is known to be good."),
                   2);
    }
    // Lines that were LOW before anything was pulled cannot show that they
    // follow another, and were left out.
    setTextInk(*this);
    const __FlashStringHelper* notJudged = F("  Not judged, LOW: ");
    _printLineList(notJudged, crosstalk.idleLow.data, 8, LineList::dataLineName);
    _printLineList(notJudged, crosstalk.idleLow.address, 16, LineList::addressLineName);
    _printLineList(notJudged, crosstalk.idleLow.control, ControlLines::COUNT,
                   LineList::controlLineName);
    // Lines that nothing holds on this target, whatever they read: INT_ACK*
    // on an Expansion Interface alone.
    _printLineList(F("  Not judged: "), crosstalk.leftOut, ControlLines::COUNT,
                   LineList::controlLineName);
  }

  _printSectionTitle(TX("TEST* Release:"));
  if (results.testRelease == TestOutcome::FAIL) {
    _printFinding(Ink::FAIL, TX("FAIL (still LOW)"),
                  TX("TEST* reads LOW after the harness let go of it: the Z80 is still held off "
                     "its bus. Check TEST* for a short to GND and for an expansion device that "
                     "holds it."));
  } else if (results.testRelease == TestOutcome::INCONCLUSIVE) {
    _printFinding(Ink::WARN, TX("INCONCLUSIVE (floating)"),
                  TX("TEST* read both HIGH and LOW once it was let go: nothing pulls it up."));
    printWrapped(*this, Text::isModelIOn(), 2);
  } else {
    _printPass();
  }

  _printSectionTitle(TX("Reset Button Test:"));
  if (!results.resetRun) {
    printWrappedIn(*this, Ink::TEXT, TX("not run (no Model I)"), 2);
  } else if (results.reset.outcome == TestOutcome::FAIL && results.reset.pressSeen) {
    // The press was seen, the release was not.
    _printFinding(Ink::FAIL, TX("FAIL (not released)"),
                  TX("RESET held over 5 s, or SYS_RES* is stuck. Re-run and release promptly."));
  } else if (results.reset.outcome == TestOutcome::FAIL) {
    // SYS_RES* was LOW before the prompt and stayed LOW.
    _printFinding(Ink::FAIL, TX("FAIL (SYS_RES* LOW)"),
                  TX("SYS_RES* stayed LOW for 5 s from before the prompt: RESET is held, or its "
                     "switch or line is stuck."));
  } else if (results.reset.outcome == TestOutcome::INCONCLUSIVE) {
    // Inconclusive: timeout, but not a hardware issue
    _printFinding(Ink::WARN, TX("INCONCLUSIVE (timeout)"), TX("RESET was not pressed within 5 s."));
  } else {
    // Test completed successfully
    _printPass();
    printWrappedIn(*this, Ink::TEXT, TX("SYS_RES* went LOW on the press, HIGH on release."), 2);
  }

  // What this run did not check, so that a PASS is not read as more than it is.
  printLineIn(*this, Ink::TEXT, TX("Not checked:"));
  if (results.crosstalkDone()) {
    // Neither of the two is pulled LOW, so nothing shows one following the
    // other.
    printWrapped(*this, TX("A bridge between WR* and OUT*"), 2);
  } else {
    printWrapped(*this, TX("Crosstalk (not run: lines are stuck)"), 2);
  }
}

// The bus check's verdict: one FAIL fails it, otherwise one INCONCLUSIVE
// makes it inconclusive.
TestOutcome BusCheckConsole::_overallOf(const Results& results) {
  return busCheckOverall(outcomeOf(results.data.any()), outcomeOf(results.address.any()),
                         results.control.outcome(), results.crosstalkOutcome(), results.testRelease,
                         results.reset.outcome);
}

// How many of the checks are inconclusive.
uint8_t BusCheckConsole::_inconclusiveCount(const Results& results) {
  return (uint8_t)((results.reset.outcome == TestOutcome::INCONCLUSIVE ? 1 : 0) +
                   (results.control.outcome() == TestOutcome::INCONCLUSIVE ? 1 : 0) +
                   (results.crosstalkOutcome() == TestOutcome::INCONCLUSIVE ? 1 : 0) +
                   (results.testRelease == TestOutcome::INCONCLUSIVE ? 1 : 0));
}

// How many lines are stuck, of the data, address and control buses: what a
// Rev A holds by design is not counted when the board is set to one.
uint8_t BusCheckConsole::_stuckLineCount(const Results& results) {
  const BusChecks::StuckLines& control = results.control.lines;
  return (uint8_t)(bitCount(results.data.stuckHigh | results.data.stuckLow) +
                   bitCount(results.address.stuckHigh | results.address.stuckLow) +
                   bitCount(control.stuckHigh | control.stuckLow));
}

// The verdict where it is kept and looked for: the LED, the menu's mark and
// the one line a captured log is searched for, with what decided it - the
// stuck lines, TEST*'s release and the reset check (`none` where there is no
// Model I to press RESET on).
TestOutcome BusCheckConsole::_announceOverall(const Results& results) {
  const TestOutcome overall = _overallOf(results);
  keepOutcome(TestArea::BUS_CHECK, overall);
  _failed = overall == TestOutcome::FAIL;
  const uint8_t inconclusiveCount = _inconclusiveCount(results);
  logByOutcome(overall, TX("Diag: RESULT %S inconclusive=%u stuck=%u release=%S reset=%S"),
               Text::outcomeWord(overall), inconclusiveCount, _stuckLineCount(results),
               Text::outcomeWord(results.testRelease),
               results.resetRun ? Text::outcomeWord(results.reset.outcome) : F("none"));
  return overall;
}

// The verdict, at the top of the results' page, and what it found: each of
// the sections below has the detail, and on a small panel they are pages
// further on - so nothing here points at them (conventions 2.1).
void BusCheckConsole::_printOverall(const Results& results, TestOutcome overall) {
  setProgressValue(90);  // All tests complete, starting results
  Paging::newPage(*this);

  // Three states, not two. A test that timed out has not been shown to be
  // good - it has not been shown to be anything. Folded into PASS, the
  // screen would say that no faults were found directly beneath its own
  // "INCONCLUSIVE" line.
  printVerdict(*this, overall);
  if (overall == TestOutcome::PASS) {
    printWrapped(*this, results.resetRun
                            ? TX("No faults in the data, address, control and reset checks, and "
                                 "TEST* was released.")
                            : TX("No faults in the data, address and control checks, and TEST* "
                                 "was released."));
  } else if (overall == TestOutcome::INCONCLUSIVE) {
    // The checks that could not decide, by name (_inconclusiveCount()): the
    // reset test, which needs an operator to press a button within the
    // timeout; the control bus when INT* reads LOW, which is normal with an
    // Expansion Interface and a fault without one, or when INT_ACK* does;
    // the experimental crosstalk check when it finds a pair; and the release
    // of TEST* when the line floats.
    printWrapped(*this, TX("No faults found. Inconclusive:"));
    if (results.reset.outcome == TestOutcome::INCONCLUSIVE) {
      printWrapped(*this, TX("RESET not pressed"), 2);
    }
    if (results.control.intLow) {
      printWrapped(*this, TX("INT* is LOW"), 2);
    }
    if (results.control.intAckLow) {
      printWrapped(*this, TX("INT_ACK* is LOW"), 2);
    }
    if (results.crosstalkOutcome() == TestOutcome::INCONCLUSIVE) {
      printWrapped(*this, TX("Crosstalk pairs"), 2);
    }
    if (results.testRelease == TestOutcome::INCONCLUSIVE) {
      printWrapped(*this, TX("TEST* floats"), 2);
    }
    printWrapped(*this, TX("To re-run: Bus Check in the main menu."));
  } else {
    // The next step depends on how much is wrong: one line points at that
    // line, several at something they share.
    const uint8_t stuckLines = _stuckLineCount(results);
    if (stuckLines > 1 && !_plan.listenForZ80) {
      printWrapped(*this, TX("Several lines are stuck: first make sure the Expansion Interface "
                             "has its power and the connector is seated."));
    } else if (stuckLines > 1 && !_modelRunning) {
      printWrapped(*this,
                   TX("Several lines are stuck, and nothing moved on the bus before the "
                      "checks: first make sure the Model I is on and the connector seated."));
    } else if (stuckLines > 1) {
      // The machine was seen running: it is on, and at least part of the
      // cable carries signals.
      printWrapped(*this, TX("Several lines are stuck although the Model I runs. Check the "
                             "connector and the cable for the lines below, then the shield."));
    } else if (stuckLines == 1) {
      _printOneStuck(results);
    } else if (results.testRelease == TestOutcome::FAIL) {
      printWrapped(*this, TX("TEST* stays LOW after its release."));
    } else if (results.reset.pressSeen) {
      printWrapped(*this, TX("RESET was not released."));
    } else {
      printWrapped(*this, TX("SYS_RES* was LOW from the start."));
    }
  }
  println();
}

// The one stuck line by name, at its level: "D3 is stuck LOW: check its
// buffer and trace." Put together in RAM and wrapped between its words.
void BusCheckConsole::_printOneStuck(const Results& results) {
  const bool data = results.data.any();
  const bool address = !data && results.address.any();
  const BusChecks::StuckLines& lines =
      data ? results.data : (address ? results.address : results.control.lines);
  char name[LineList::MAX_NAME_LENGTH + 1];
  const bool high = LineList::nameFirstStuck(
      data ? LineList::dataLineName
           : (address ? LineList::addressLineName : LineList::controlLineName),
      lines.stuckHigh, lines.stuckLow, name);
  char text[LineList::MAX_NAME_LENGTH + 44];
  snprintf_P(text, sizeof(text), PSTR("%s is stuck %S: check its buffer and trace."), name,
             high ? PSTR("HIGH") : PSTR("LOW"));
  printWrappedRam(*this, text);
}

// Where the run leads: back to the menu it was started from, or on to
// hardware detection during boot.
void BusCheckConsole::_finish(TestOutcome overall) {
  setProgressValue(100);  // All tests complete

  // Where a button leads from here: see actionTaken.
  println();
  printPrompt(*this, _detectionFollows() ? TX("Press any button for HW Detection.")
                                         : Text::pressForWayBack());
  println();

  // Run on request, the result stays until the operator leaves. The same
  // when TEST* was not released. And a FAIL stays on screen until the
  // operator has seen it. At the start, PASS and INCONCLUSIVE move on by
  // themselves: an unattended boot is normally inconclusive, because nobody
  // pressed RESET.
  if (_onRequest || _aborted || overall == TestOutcome::FAIL) {
    return;
  }

  announceAutoForward(*this);
  _autoForward.arm(millis(), BOOT_AUTO_FORWARD_MS);
}

Screen* BusCheckConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (!_ready) {
    return nullptr;
  }
  if (action & BUTTON_ANY) {
    // After an abort the bus is not usable, and hardware detection would
    // take it straight away and store what it read. Go to the menu instead;
    // nothing is locked, and the diagnostic can be run again from there.
    // Nor is hardware detection the next step where there is no Model I to
    // ask, where lines are held on a cable with nothing found on it, or
    // where it would drive a line found held: from the menu it asks first.
    if (!_detectionFollows()) {
      if (Screen* back = backToDiagnosis()) {
        return back;
      }
      return makeScreen<MainMenu>();
    }
    return makeScreen<HardwareDetectionConsole>();
  }

  return nullptr;
}
