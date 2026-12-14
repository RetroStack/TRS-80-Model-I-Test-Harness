#include "./BusCheckConsole.h"

#include <Arduino.h>
#include <Model1LowLevel.h>

#include "../AutoForward.h"
#include "../Bits.h"
#include "../BusIo.h"
#include "../BusLineCheck.h"
#include "../BusScope.h"
#include "../ConsoleStyle.h"
#include "../ControlLines.h"
#include "../Crosstalk.h"
#include "../LineList.h"
#include "../Presence.h"
#include "../ProbeEvidence.h"
#include "../RevisionHints.h"
#include "../ScreenFactory.h"
#include "../SeenWorking.h"
#include "../StatusLed.h"
#include "../Texts.h"
#include "../config.h"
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

// The checks themselves, and what they measure with. They are in a namespace
// of their own because the Arduino IDE compiles every screen as one
// translation unit, where a file-scope name is visible to every screen after
// it (docs/constraints.md, section 11).
namespace BusChecks {

// The constants of the line checks (BusLineCheck.h), by the names the rest
// of this file uses.
constexpr uint16_t SETTLE_DELAY = BusLineCheck::SETTLE_MS;
constexpr uint16_t CONFIRM_DELAY = BusLineCheck::CONFIRM_MS;
constexpr uint16_t CONFIRM_LOOPS = BusLineCheck::CONFIRM_LOOPS;

// How many of the CONFIRM_LOOPS samples must read LOW for the TEST* pin to
// count as driven LOW: nine in ten. The pin is the harness's own output, so a
// healthy one gives all of them; the margin is kept from the original check.
constexpr uint16_t TEST_ACTIVE_SAMPLES = CONFIRM_LOOPS / 10 * 9;
static_assert(TEST_ACTIVE_SAMPLES == 180, "nine in ten of the confirmation samples");

// How long the reset-button test waits at each of its three steps: for a
// button that is already down to be let go, for the press, and for the
// release. The texts of this file that name the time say "5 s"; change them
// together with this value.
constexpr unsigned long RESET_WAIT_MS = 5000;
static_assert(RESET_WAIT_MS == 5000, "the reset-button texts say 5 s");

// How often the wait for the press reads SYS_RES*. A tap of RESET is short:
// on a Rev G the button discharges C57, R65 charges it again, and SYS_RES*
// stays LOW for the press and some 30 to 42 ms more (netlists/revg.md). A
// tap of 50 ms is LOW for less than a poll of 100 ms, which missed it now
// and then, and the step said "RESET: timeout". The countdown counts
// seconds, whatever the poll.
constexpr uint8_t RESET_PRESS_POLL_MS = 5;

// The Mega's pins, as the line checks of BusLineCheck.h ask them.
struct MegaPins {
  // Held high: the bus floats, and the line reads HIGH anyway.
  bool dataReadsHigh(uint8_t line) {
    return (Model1LowLevel::readDataBus() & (uint8_t)(1 << line)) != 0;
  }
  bool addressReadsHigh(uint8_t line) {
    return (Model1LowLevel::readAddressBus() & (uint16_t)(1UL << line)) != 0;
  }
  // Control lines by their position in ControlLine (ControlLine.h).
  bool controlReadsHigh(uint8_t line) {
    return ControlLines::read((ControlLine)line) == HIGH;
  }
  bool controlReadsLow(uint8_t line) {
    return ControlLines::read((ControlLine)line) == LOW;
  }

  // Held low. The line is driven HIGH only for the few microseconds it takes
  // to read it back, then released. A line that cannot be pulled HIGH is
  // shorted to ground or held low by another driver, and holding the pin
  // HIGH against that for the whole confirmation (about 210 ms per line, at
  // every boot) would keep it at its short-circuit current. Pulsed, the pin
  // is driven for about half a percent of the time and the verdict is the
  // same. Level before direction, so the pin never drives its old latch
  // value.
  bool dataLowWhenDriven(uint8_t line) {
    const uint8_t mask = (uint8_t)(1 << line);
    Model1LowLevel::writeDataBus(mask);
    Model1LowLevel::configWriteDataBus(mask);
    delayMicroseconds(BusLineCheck::DRIVE_PULSE_US);
    const bool low = (Model1LowLevel::readDataBus() & mask) == 0;
    ControlLines::floatDataBus();
    return low;
  }
  bool addressLowWhenDriven(uint8_t line) {
    const uint16_t mask = (uint16_t)(1UL << line);
    Model1LowLevel::writeAddressBus(mask);
    Model1LowLevel::configWriteAddressBus(mask);
    delayMicroseconds(BusLineCheck::DRIVE_PULSE_US);
    const bool low = (Model1LowLevel::readAddressBus() & mask) == 0;
    ControlLines::floatAddressBus();
    return low;
  }
  // Held high: whether the line follows when it is driven LOW, alone and for
  // as long as a sample of the stuck-low test drives HIGH. A resistor that
  // holds it high gives way, and so does a TTL output that drives it HIGH; a
  // short to +5 V does not (RevisionHints.h). No strobe is active. Level
  // before direction: the latch LOW, then the one pin an output.
  bool dataGivesWay(uint8_t line) {
    const uint8_t mask = (uint8_t)(1 << line);
    Model1LowLevel::writeDataBus(0x00);
    Model1LowLevel::configWriteDataBus(mask);
    delayMicroseconds(BusLineCheck::DRIVE_PULSE_US);
    const bool low = (Model1LowLevel::readDataBus() & mask) == 0;
    ControlLines::floatDataBus();
    return low;
  }
  // HIGH is the level at which the six strobes are inactive, so the pulse
  // starts no bus cycle. MUX is active HIGH, but it only selects which half
  // of an address the DRAM is given, and moves nothing while RAS* and CAS*
  // are inactive.
  bool controlLowWhenDriven(uint8_t line) {
    const ControlLine controlLine = (ControlLine)line;
    ControlLines::drive(controlLine, HIGH);
    delayMicroseconds(BusLineCheck::DRIVE_PULSE_US);
    const bool low = ControlLines::read(controlLine) == LOW;
    ControlLines::release(controlLine);
    return low;
  }

  void floatDataBus() {
    ControlLines::floatDataBus();
  }
  void floatAddressBus() {
    ControlLines::floatAddressBus();
  }
  void releaseBusControl() {
    ControlLines::releaseBusControl();
  }
  void releaseWithPullUp(ControlLine line, bool on) {
    ControlLines::releaseWithPullUp(line, on);
  }
  void releaseDrivenControlLines();
  void pause(uint16_t ms) {
    delay(ms);
  }
};

static uint8_t controlLineName(uint8_t line, char* out) {
  strcpy_P(out, (PGM_P)ControlLines::name((ControlLine)line));
  return (uint8_t)strlen(out);
}

// How many of CONFIRM_LOOPS samples of the TEST* pin, CONFIRM_DELAY ms apart,
// read LOW.
static uint16_t testLowSamples() {
  uint16_t low = 0;
  for (uint16_t i = 0; i < CONFIRM_LOOPS; i++) {
    delay(CONFIRM_DELAY);
    if (Model1LowLevel::readTEST() == LOW) {
      low++;
    }
  }
  return low;
}

typedef BusLineCheck::StuckLines StuckLines;
typedef BusLineCheck::ControlResult ControlBusVerificationResult;

struct ResetButtonTestResult {
  // PASS: SYS_RES* went LOW on the press and HIGH on release.
  // FAIL: SYS_RES* was LOW from the start, or the release never came.
  // INCONCLUSIVE: nobody pressed RESET in time.
  TestOutcome outcome;
  bool pressSeen;  // a press was seen and SYS_RES* was still LOW 100 ms later
};

static StuckLines verifyDataBus() {
  MegaPins pins;
  return BusLineCheck::dataBus(pins);
}

static StuckLines verifyAddressBus() {
  MegaPins pins;
  return BusLineCheck::addressBus(pins);
}

// Of the data lines held high, those that give way when driven LOW: one line
// at a time, each once. TEST* is asserted.
static uint8_t dataGivingWay(uint8_t stuckHigh) {
  MegaPins pins;
  uint8_t gaveWay = 0;
  for (uint8_t line = 0; line < 8; line++) {
    if (((stuckHigh >> line) & 1) != 0 && pins.dataGivesWay(line)) {
      gaveWay = (uint8_t)(gaveWay | (1 << line));
    }
  }
  return gaveWay;
}

// Lets go of every control line this file drives: RAS to OUT, INT and WAIT.
static void releaseDrivenControlLines() {
  ControlLines::releaseBusControl();
  ControlLines::release(ControlLine::INT);
  ControlLines::release(ControlLine::WAIT);
}

void MegaPins::releaseDrivenControlLines() {
  BusChecks::releaseDrivenControlLines();
}

// ---------------------------------------------------------------------------
// Lines that follow each other (Crosstalk.h), on the pins
// ---------------------------------------------------------------------------

// How long a line is held LOW before the bus is read, and how long the
// pull-ups are given to bring everything back up once it is let go. A pull-up
// of 20 to 50 kOhm against the capacitance of the bus and the cable has a
// time constant of some 15 microseconds; a driven line follows its pin within
// nanoseconds.
constexpr uint16_t CROSSTALK_PULL_US = 20;
constexpr uint16_t CROSSTALK_RELEASE_US = 300;

// The bus as Crosstalk::run() uses it. TEST* is asserted by the caller.
//
// While it runs, the address and data lines read all ones except for the one
// line that is pulled, and WR* and OUT* are HIGH: no address near the floppy
// controller can come about, and nothing is written. Unless a write strobe
// is bridged to the line being pulled - then the fault writes, once, what the
// pull-ups hold on the bus.
struct CrosstalkBus {
  void prepare() {
    Model1LowLevel::configWriteDataBus(0x00);
    Model1LowLevel::writeDataBus(0xFF);
    Model1LowLevel::configWriteAddressBus(0x0000);
    Model1LowLevel::writeAddressBus(0xFFFF);
    // Every control line but TEST*. For SYS_RES* and INT_ACK*, which the
    // harness only reads, the two calls do nothing (ControlLines.h).
    for (uint8_t i = 0; i < ControlLines::COUNT; i++) {
      const ControlLine line = (ControlLine)i;
      if (line != ControlLine::TEST) {
        ControlLines::pullUp(line);
      }
    }
    delay(SETTLE_DELAY);
  }

  Crosstalk::Levels read() const {
    Crosstalk::Levels levels;
    levels.data = Model1LowLevel::readDataBus();
    levels.address = Model1LowLevel::readAddressBus();
    levels.control = 0;
    for (uint8_t i = 0; i < ControlLines::COUNT; i++) {
      if (ControlLines::read((ControlLine)i) == HIGH) {
        levels.control |= (uint16_t)(1U << i);
      }
    }
    return levels;
  }

  // Level before direction: the line's pull-up goes off and then the pin
  // drives LOW. The pull-ups of the other lines stay on.
  void pull(uint8_t line) {
    if (line < Crosstalk::ADDRESS_FIRST) {
      const uint8_t mask = (uint8_t)(1U << line);
      Model1LowLevel::writeDataBus((uint8_t)~mask);
      Model1LowLevel::configWriteDataBus(mask);
    } else if (line < Crosstalk::CONTROL_FIRST) {
      const uint16_t mask = (uint16_t)(1U << (line - Crosstalk::ADDRESS_FIRST));
      Model1LowLevel::writeAddressBus((uint16_t)~mask);
      Model1LowLevel::configWriteAddressBus(mask);
    } else {
      ControlLines::drive((ControlLine)(line - Crosstalk::CONTROL_FIRST), LOW);
    }
    delayMicroseconds(CROSSTALK_PULL_US);
  }

  // Direction before level: the pin lets go, then its pull-up comes on. It
  // never drives HIGH.
  void release(uint8_t line) {
    if (line < Crosstalk::ADDRESS_FIRST) {
      Model1LowLevel::configWriteDataBus(0x00);
      Model1LowLevel::writeDataBus(0xFF);
    } else if (line < Crosstalk::CONTROL_FIRST) {
      Model1LowLevel::configWriteAddressBus(0x0000);
      Model1LowLevel::writeAddressBus(0xFFFF);
    } else {
      ControlLines::pullUp((ControlLine)(line - Crosstalk::CONTROL_FIRST));
    }
    delayMicroseconds(CROSSTALK_RELEASE_US);
  }

  void finish() {
    ControlLines::floatDataBus();
    ControlLines::floatAddressBus();
    releaseDrivenControlLines();
    delay(SETTLE_DELAY);
  }
};

static void verifyCrosstalk(const Target::BusCheckPlan& plan, Crosstalk::Result& result) {
  CrosstalkBus bus;
  // Rev A keeps driving RAS*, CAS* and MUX: they are not pulled there. A line
  // that the bus check does not judge, because nothing holds it on this
  // target, is not judged here either.
  Crosstalk::run(bus, Globals.getBoardRevision() == BoardRevision::REV_A,
                 Crosstalk::linesNothingHolds(plan.judgeIntAck), result);
}

// The name of a line by its number in Crosstalk.h.
static uint8_t crosstalkLineName(uint8_t line, char* out) {
  if (line < Crosstalk::ADDRESS_FIRST) {
    return LineList::dataLineName(line, out);
  }
  if (line < Crosstalk::CONTROL_FIRST) {
    return LineList::addressLineName((uint8_t)(line - Crosstalk::ADDRESS_FIRST), out);
  }
  return controlLineName((uint8_t)(line - Crosstalk::CONTROL_FIRST), out);
}

static ControlBusVerificationResult verifyControlBus(const Target::BusCheckPlan& plan) {
  MegaPins pins;
  return BusLineCheck::controlBus(pins, plan);
}

// Polls SYS_RES* every pollMs until it reads `level`; gives up after
// timeoutMs. True when the level was seen.
//
// With `countdown`, the seconds that are left are printed there as they
// pass, on one line: "5 4 3 2 1". A notification is not drawn on the
// smallest panels and does not count; this is text, and it does.
static bool waitForSysRes(uint8_t level, unsigned long timeoutMs, uint8_t pollMs,
                          Print* countdown = nullptr) {
  const unsigned long start = millis();
  unsigned long printedSeconds = 0;  // how many seconds have been counted off
  while ((millis() - start) < timeoutMs) {
    if (Model1LowLevel::readSYS_RES() == level) {
      return true;
    }
    const unsigned long elapsed = millis() - start;
    if (countdown != nullptr && elapsed >= printedSeconds * 1000UL) {
      countdown->print((timeoutMs - printedSeconds * 1000UL + 999) / 1000);
      countdown->print(' ');
      printedSeconds++;
    }
    delay(pollMs);
  }
  return false;
}

// Asks the operator to press RESET and watches SYS_RES*. It only reads the
// line, so it needs no bus; `console` is where it prompts and reports.
static ResetButtonTestResult verifyResetButton(ConsoleScreen& console) {
  ResetButtonTestResult result;
  result.outcome = TestOutcome::INCONCLUSIVE;  // until a press is seen through to its release
  result.pressSeen = false;

  // SYS_RES is read-only, so we just monitor it
  delay(SETTLE_DELAY);

  // Check initial state - SYS_RES should be inactive (HIGH) normally
  if (Model1LowLevel::readSYS_RES() == LOW) {
    // SYS_RES is already active - give user time to release button
    setInk(console, Ink::WARN);
    console.println();
    printWrapped(console, TX("SYS_RES* is already LOW. Release the RESET button."));
    console.println();

    if (!waitForSysRes(HIGH, RESET_WAIT_MS, 100)) {
      // Signal stuck low after 5 seconds - this is the failure case
      printWrappedIn(console, Ink::FAIL, TX("SYS_RES* stuck LOW."));
      result.outcome = TestOutcome::FAIL;
      return result;
    }
    printWrappedIn(console, Ink::PASS, busCheckResetReleased());

    console.println();  // Add some spacing before continuing
  }

  // Prompt user to press reset button
  setInk(console, Ink::PROMPT);
  console.println();
  printWrapped(console, TX("Press and release RESET on the Model I."));
  console.println();
  setInk(console, Ink::YELLOW);
  printText(console, TX("Waiting for RESET: "));

  // SYS_RES was HIGH when this wait begins (or the function returned above),
  // so LOW now means it went from HIGH to LOW - the button was pressed.
  const bool pressed = waitForSysRes(LOW, RESET_WAIT_MS, RESET_PRESS_POLL_MS, &console);
  console.println();
  if (!pressed) {
    setInk(console, Ink::WARN);
    console.println();
    printWrapped(console, TX("RESET: timeout."));
    // Timed out: the outcome stays INCONCLUSIVE - not a hardware issue.
    return result;
  }

  setInk(console, Ink::PASS);
  printText(console, TX("RESET pressed."));
  console.println();

  // Wait a moment to confirm the signal stays low
  delay(100);
  if (Model1LowLevel::readSYS_RES() == LOW) {
    result.pressSeen = true;
  }

  // Ask user to release button
  printWrappedIn(console, Ink::PROMPT, TX("Release the RESET button."));

  // Wait for button release (signal goes back HIGH)
  if (waitForSysRes(HIGH, RESET_WAIT_MS, 50)) {
    printWrappedIn(console, Ink::PASS, busCheckResetReleased());
    result.outcome = TestOutcome::PASS;
  } else if (result.pressSeen) {
    // The press was seen and SYS_RES stayed asserted, but the button was
    // never released. That is a stuck button or a stuck signal - a real
    // hardware issue, not the "operator did nothing" case.
    printWrappedIn(console, Ink::FAIL, TX("RESET not released."));
    result.outcome = TestOutcome::FAIL;
  }

  return result;
}

}  // namespace BusChecks

// What one run found.
struct BusCheckConsole::Results {
  BusChecks::StuckLines data;
  BusChecks::StuckLines address;
  BusChecks::ControlBusVerificationResult control;
  BusChecks::ResetButtonTestResult reset;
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

BusCheckConsole::BusCheckConsole(bool launchedFromMenu) : ConsoleScreen() {
  _launchedFromMenu = launchedFromMenu;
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
  autoForwardIfDue(_autoForward, *this);  // may delete this screen: keep it last
}

bool BusCheckConsole::open() {
  // Call parent implementation
  bool result = ConsoleScreen::open();

  // Stop Model1 to allow low-level access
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
    Model1LowLevel::configWriteTEST(INPUT);
    Model1LowLevel::writeTEST(LOW);
  }

  // Call parent implementation
  ConsoleScreen::close();
}

// An abort is three steps: _beginAbort(), _logAbort() and, after the text
// that says why, _abortBusTests().
//
// testWasDriven: the pin is an output driving LOW, so the Z80 is held off its
// bus until the pin is released.
// The start of an abort, before its text: TEST* is let go - released as the
// library releases it, an input and then its pull-up, if the harness drives
// it, so the Z80 is not held off its bus while the text prints - and the text
// begins a clean page, which waits for a button: printed in the run's
// auto-clear, its first lines were cleared on a panel of twelve lines or
// fewer.
void BusCheckConsole::_beginAbort(bool testWasDriven) {
  Model1LowLevel::configWriteTEST(INPUT);
  if (testWasDriven) {
    Model1LowLevel::writeTEST(HIGH);
  }
  Paging::newPage(*this);
  setPagingMode(PAGING_WAIT_BUTTON);
}

// The abort's verdict, right after _beginAbort(): its lines in the log, the
// menu mark and the evidence come before the text, whose page waits for a
// button on a small panel - and they would wait with it. TEST* is let go,
// so the log may be written. lowSamples: how many of the CONFIRM_LOOPS
// samples of the pin read LOW.
void BusCheckConsole::_logAbort(bool testWasDriven, uint16_t lowSamples) {
  Globals.logger.errF(testWasDriven
                          ? F("Diag: TEST* pin does not read LOW when driven (%u of %u LOW)")
                          : F("Diag: TEST* LOW before the harness drives it (%u of %u LOW)"),
                      lowSamples, BusChecks::CONFIRM_LOOPS);
  logErr(TX("Diag: RESULT ABORTED"));
  Globals.setLastOutcome(TestArea::BUS_CHECK, TestOutcome::FAIL);  // as the LED shows it

  // For the diagnosis: which of the two it was. Nothing else was asked.
  Probes::Findings findings;
  findings.clear();
  ProbeEvidence::ofTestAtRest(!testWasDriven, findings);
  if (testWasDriven) {
    findings.note(Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_HIGH), false);
  }
  Globals.recordEvidence(findings, busCheckWho(), TestArea::BUS_CHECK);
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
  printLineIn(*this, Ink::FAIL, TX("*** BUS TESTS ABORTED ***"));
  printWrappedIn(*this, Ink::TEXT, TX("Fix, then run Bus Check from the main menu."));
  println();
  printWrappedIn(*this, Ink::YELLOW, Text::pressForWayBack());

  _autoForward.cancel();
  _aborted = true;
  _testHeldLow = !testWasDriven;  // TEST* was let go in _beginAbort()
}

namespace BusChecks {

// One bus in the log: its masks, and when a line is stuck the names of the
// lines, as the screen shows them.
static void logStuckLines(const __FlashStringHelper* bus, const StuckLines& lines, uint8_t width,
                          LineList::Namer namer) {
  if (!lines.any()) {
    logInfo(TX("Diag: %S stuckHigh=0000 stuckLow=0000"), bus);
    return;
  }
  logErr(TX("Diag: %S stuckHigh=%04X stuckLow=%04X"), bus, lines.stuckHigh, lines.stuckLow);

  const uint8_t columns = 60;
  char text[columns + LineList::MAX_NAME_LENGTH + 2];
  for (uint8_t level = 0; level < 2; level++) {
    const uint16_t mask = level == 0 ? lines.stuckHigh : lines.stuckLow;
    for (uint8_t from = 0; mask != 0 && from < width;) {
      from = LineList::format(namer, mask, width, from, columns, text);
      logErr(TX("Diag: %S stuck %S: %s"), bus, level == 0 ? F("HIGH") : F("LOW"), text);
    }
  }
}

}  // namespace BusChecks

// What the three bus checks found, for the log. Called with the bus given
// back. A bus is one line when nothing is stuck, and names its lines when
// something is - the names the screen shows.
void BusCheckConsole::_logBusResults(const Results& results) {
  BusChecks::logStuckLines(F("data"), results.data, 8, LineList::dataLineName);
  BusChecks::logStuckLines(F("address"), results.address, 16, LineList::addressLineName);
  BusChecks::logStuckLines(F("control"), results.control.lines, ControlLines::COUNT,
                           BusChecks::controlLineName);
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
      BusChecks::crosstalkLineName(crosstalk.pairs[i].a, a);
      BusChecks::crosstalkLineName(crosstalk.pairs[i].b, b);
      logWarn(TX("Diag: crosstalk %s - %s"), a, b);
    }
    // Not judged: the lines LOW at rest and those left out.
    const __FlashStringHelper* summary =
        F("Diag: crosstalk pairs=%u more=%S notJudged data=%02X address=%04X control=%03X");
    const __FlashStringHelper* more = crosstalk.more ? F("Yes") : F("No");
    const uint16_t control = (uint16_t)(crosstalk.idleLow.control | crosstalk.leftOut);
    if (crosstalk.count == 0) {
      Globals.logger.infoF(summary, crosstalk.count, more, crosstalk.idleLow.data,
                           crosstalk.idleLow.address, control);
    } else {
      Globals.logger.warnF(summary, crosstalk.count, more, crosstalk.idleLow.data,
                           crosstalk.idleLow.address, control);
    }
  }

  // Whether the bus went back to the Z80, with what was read.
  const __FlashStringHelper* format = F("Diag: TEST* release %S (%u of %u LOW)");
  const __FlashStringHelper* verdict = Text::outcomeWord(results.testRelease);
  logByOutcome(results.testRelease, format, verdict, results.releaseLowSamples,
               BusChecks::CONFIRM_LOOPS);
}

// One step of the run on screen: its label, then " done" when it returns.
void BusCheckConsole::_beginStep(PackedText label, uint8_t progress) {
  printText(*this, label);
  setProgressValue(progress);
}

void BusCheckConsole::_endStep(uint8_t progress) {
  printLine(*this, TX(" done"));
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
  setInk(*this, ink);
  printLine(*this, verdict);
  printWrappedIn(*this, Ink::TEXT, explanation, 2);
}

// Prints `label` and the names of the lines in `mask`, each with its own
// name ("A1, A2, A12"). A list too long for the display continues on indented
// lines and is cut between names. Prints nothing for an empty mask.
void BusCheckConsole::_printLineList(const __FlashStringHelper* label, uint16_t mask, uint8_t width,
                                     LineList::Namer namer) {
  if (mask == 0) {
    return;
  }
  // Characters per display line, and the room the buffer has for one.
  const uint8_t maxColumns = 60;
  char text[maxColumns + LineList::MAX_NAME_LENGTH + 2];
  const uint16_t displayColumns = _getContentWidth() / 6;
  const uint8_t columns = displayColumns < maxColumns ? (uint8_t)displayColumns : maxColumns;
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
  _ready = true;
}

// On a panel 128 pixels high or lower the intro is two lines, and the
// refusal on the outward connector three more: the five a page that can
// wait holds there (Paging::pageLines()).
void BusCheckConsole::_run() {
  const bool small = isSmallDisplay();
  Paging::newPage(*this);
  setTextSize(1);
  printLineIn(*this, Ink::TEXT, TX("Running Bus Check..."));
  if (small) {
    printLine(*this, TX("Press RESET if asked."));
  } else {
    printWrapped(*this, TX("Then: press RESET on the Model I when asked to."));
    println();
  }

  setProgressValue(0);
  if (busMustNotBeTaken(busCheckWho())) {
    // Every step of this check drives a line. No result, in the log and the
    // menu's mark before the text.
    logErr(TX("Diag: RESULT SKIPPED bus must not be taken"));
    Globals.clearLastOutcome(TestArea::BUS_CHECK);
    if (small) {
      printLineIn(*this, Ink::FAIL, TX("Not run: EI outward."));
    } else {
      printWrappedIn(*this, Ink::FAIL,
                     TX("Not run: the target is the outward connector of an Expansion "
                        "Interface, where the harness must not drive the bus. Target in the "
                        "main menu says what is on the cable."));
      println();
    }
    printWrappedIn(*this, Ink::YELLOW, Text::pressForWayBack());
    _aborted = true;  // the next screen is the main menu, or Diagnosis
    return;
  }
  StatusLed::working();
  logInfo(TX("Diag: START from=%S target=%S board=%S"), _launchedFromMenu ? F("menu") : F("boot"),
          Globals.getTargetString(), Globals.getBoardRevisionString());

  // While the checks run, a full page is cleared and the run goes on: this
  // screen holds the Model I's bus without DRAM refresh and must not stop
  // there for a button.
  const ConsolePagingMode pagingAtEntry = getPagingMode();
  setAutoClearPaging(*this);

  _plan = Target::busCheckPlan(Globals.getTarget());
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
  setPagingMode(_launchedFromMenu || _overallOf(results) == TestOutcome::FAIL ? PAGING_WAIT_BUTTON
                                                                              : pagingAtEntry);
  _recordEvidence(results);
  // The verdict before the pages - LED, menu mark and the RESULT line: a
  // full page waits for a button, and they would wait with it. Nothing is
  // logged while the results print, so the log's order is as it was.
  const TestOutcome overall = _announceOverall(results);
  _printResults(results);
  _printOverall(results, overall);
  _finish(overall);
}

// The lines found held, for the screens that would drive them (HeldLines.h).
// What a Rev A holds is left out, set or not: `control` no longer has it when
// the board is set to Rev A, and looksLikeRevA says it is exactly those three.
// What a Japanese board's pack holds is left out only when the board is set
// to one, when `data` no longer has it: a line that merely gives way to a
// LOW drive may be held by an output, which a RAM suite would write against.
void BusCheckConsole::_recordHeldLines(const Results& results) {
  Globals.setHeldLines(HeldLines::of(
      results.address.stuckHigh, results.address.stuckLow, (uint8_t)results.data.stuckHigh,
      (uint8_t)results.data.stuckLow, results.control.lines.stuckHigh,
      results.control.lines.stuckLow, results.looksLikeRevA));
}

// Whether the start goes on to hardware detection from here: not after an
// abort, not where Target says so, and not when Bus Check found a line held
// that detection would drive for as long as it runs.
bool BusCheckConsole::_detectionFollows() const {
  return !_launchedFromMenu && !_aborted &&
         Target::hardwareDetectionFollows(Globals.getTarget(), _failed) &&
         HeldLines::drivenHeld(Globals.getHeldLines(), false).bus == HeldLines::Bus::NONE;
}

// What INT* low means here. With an Expansion Interface it asks for its
// clock's interrupt; Target saying there is none makes it a line held low,
// which Diagnosis counts (_recordEvidence).
PackedText BusCheckConsole::_intLowText() const {
  return Globals.getTarget() == Target::Kind::MODEL_I
             ? TX("INT* is LOW and Target says there is no Expansion Interface: held low, and "
                  "Diagnosis counts it.")
             : TX("INT* is LOW: normal with an Expansion Interface attached. Without one, it is "
                  "held low.");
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
  printText(*this, TX("Listening for the Model I..."));

  ControlLines::release(ControlLine::RAS);
  ControlLines::release(ControlLine::RD);
  BusListener listener;
  const Presence::Activity activity = Presence::listen(listener, Presence::SAMPLES);
  _modelRunning = Presence::running(activity);

  const __FlashStringHelper* format =
      F("Diag: Model I %S (RAS* edges=%u RD* edges=%u in %u samples)");
  if (_modelRunning) {
    printLine(*this, TX(" running"));
    Globals.logger.infoF(format, F("running"), activity.rasEdges, activity.rdEdges,
                         activity.samples);
    // Lines that move are not a CPU that works. The ROM's keyboard scan is:
    // for the diagnosis, which has nothing else to say about the Z80.
    const SeenWorking::Scan scan =
        SeenWorking::listenForKeyboardScan(listener, SeenWorking::SCAN_SAMPLES);
    logInfo(TX("Diag: keyboard scan %S (reads=%u elsewhere=%u in %u samples)"),
            SeenWorking::romScansKeyboard(scan) ? F("heard") : F("not heard"), scan.reads,
            scan.strays, SeenWorking::SCAN_SAMPLES);
    if (SeenWorking::romScansKeyboard(scan)) {
      Globals.noteMachineRan(Text::keyboardScanOnBus());
    }
    return;
  }
  printLineIn(*this, Ink::WARN, TX(" no activity"));
  printWrapped(*this,
               TX("Nothing moves on RAS* or RD*: the Model I is off, not connected, held in "
                  "reset, or its CPU does not run. The checks go on."),
               2);
  Globals.logger.warnF(format, F("not seen"), activity.rasEdges, activity.rdEdges,
                       activity.samples);
}

// TEST* must not be asserted before the harness asserts it. False when it
// is: the run has been aborted.
bool BusCheckConsole::_checkTestInactive() {
  setInk(*this, Ink::STEP);
  printText(*this, TX("Checking TEST*..."));

  // First, check if TEST signal is already active (it shouldn't be). The
  // line's pull-up is on the main board; without one the Mega's own stands
  // in, or the line would read whatever it likes.
  Model1LowLevel::configWriteTEST(INPUT);
  Model1LowLevel::writeTEST(_plan.sharedPullUps ? HIGH : LOW);
  delay(BusChecks::SETTLE_DELAY);

  // Confirm across many samples rather than deciding on one read. This is a
  // floating input when no Model I is attached, so a single sample makes the
  // outcome a coin toss.
  const uint16_t lowSamples = BusChecks::testLowSamples();
  if (lowSamples >= BusChecks::CONFIRM_LOOPS) {
    StatusLed::show(TestOutcome::FAIL);
    printLineIn(*this, Ink::FAIL, TX(" FAILED"));
    _beginAbort(false);
    _logAbort(false, lowSamples);
    setInk(*this, Ink::FAIL);
    printWrapped(
        *this,
        TX("ABORTED: TEST* reads LOW before the harness drives it. The bus cannot be taken."));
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
  printLine(*this, TX(" OK (HIGH)"));
  setProgressValue(2);
  return true;
}

// Asserts TEST* and reads the pin back. False when it does not read LOW: the
// run has been aborted. On true the harness holds the bus.
bool BusCheckConsole::_activateTest() {
  setInk(*this, Ink::STEP);
  printText(*this, TX("Taking the bus (TEST* LOW)..."));
  // Activate TEST signal (active low - BUSREQ) as the library does: the
  // latch LOW, then the pin an output, so that it never drives HIGH.
  Model1LowLevel::writeTEST(LOW);
  Model1LowLevel::configWriteTEST(OUTPUT);
  delay(BusChecks::SETTLE_DELAY);

  // Read the pin back. This is the harness reading its own output: it shows
  // that the pin went LOW, which a short to +5 V or a dead pin would prevent.
  // It cannot show that the line reaches the Z80 or that the Z80 let go of
  // the bus (BUSACK is not on the connector), and the text does not claim so.
  const uint16_t lowSamples = BusChecks::testLowSamples();
  if (lowSamples < BusChecks::TEST_ACTIVE_SAMPLES) {
    StatusLed::show(TestOutcome::FAIL);
    printLineIn(*this, Ink::FAIL, TX(" FAILED"));
    _beginAbort(true);
    _logAbort(true, lowSamples);
    printWrappedIn(*this, Ink::FAIL,
                   TX("ABORTED: the TEST* pin does not read LOW when driven LOW."));
    println();
    printLineIn(*this, Ink::TEXT, TX("Possible causes:"));
    printWrapped(*this, TX("- TEST* shorted to +5V"));
    printWrapped(*this, TX("- Mega pin 47 or shield trace"));
    _abortBusTests(true);  // the pin drives LOW: release the Z80
    return false;
  }
  printLine(*this, TX(" OK (pin LOW)"));
  setProgressValue(5);
  return true;
}

// The checks that need the bus. TEST* is asserted.
void BusCheckConsole::_runBusChecks(Results& results) {
  setInk(*this, Ink::STEP);
  _beginStep(TX("Testing data bus..."), 10);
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
  _endStep(25);

  _beginStep(TX("Testing address bus..."), 30);
  results.address = BusChecks::verifyAddressBus();
  _endStep(45);

  _beginStep(TX("Testing control signals..."), 50);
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
  _endStep(65);

  // Lines that follow each other. Experimental (config.h): not yet proven on
  // a machine that is known to be good.
  results.crosstalk.count = 0;
  results.crosstalk.more = false;
  if (results.data.any() || results.address.any() || results.control.lines.any()) {
    results.crosstalkRun = Results::CrosstalkRun::SKIPPED;
  } else {
    _beginStep(TX("Testing crosstalk..."), 70);
    BusChecks::verifyCrosstalk(_plan, results.crosstalk);
    results.crosstalkRun = Results::CrosstalkRun::DONE;
    _endStep(85);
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
  printText(*this, TX("Releasing TEST*..."));
  // Deactivate TEST signal (release BUSREQ) as the library does: the pin an
  // input, then its pull-up on. It never drives HIGH.
  Model1LowLevel::configWriteTEST(INPUT);
  Model1LowLevel::writeTEST(HIGH);
  delay(BusChecks::SETTLE_DELAY);

  // No pull-up: what is read is the line, not the Mega - unless there is no
  // main board to pull it up, where the Mega's own has to.
  Model1LowLevel::writeTEST(_plan.sharedPullUps ? HIGH : LOW);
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
    printLineIn(*this, Ink::FAIL, TX(" FAILED"));
    setInk(*this, Ink::STEP);
    return;
  }

  // Back to how the library leaves the line while it is idle: an input with
  // its pull-up on.
  Model1LowLevel::writeTEST(HIGH);
  printLine(*this,
            results.testRelease == TestOutcome::PASS ? TX(" OK (released)") : TX(" ? (floating)"));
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
  printText(*this, TX("Testing reset button..."));
  setProgressValue(87);    // Starting reset button test
  StatusLed::attention();  // the operator is asked to press RESET
  results.reset = BusChecks::verifyResetButton(*this);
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

// A section per check, and what the run did not check.
void BusCheckConsole::_printResults(const Results& results) {
  setProgressValue(90);  // All tests complete, starting results
  Paging::newPage(*this);

  // The labels of the three buses' lists.
  const __FlashStringHelper* stuckHigh = F("  Stuck HIGH: ");
  const __FlashStringHelper* stuckLow = F("  Stuck LOW: ");
  _printSectionTitle(TX("Data Bus Results:"));
  if (results.data.any()) {
    setInk(*this, Ink::FAIL);
    _printLineList(stuckHigh, results.data.stuckHigh, 8, LineList::dataLineName);
    _printLineList(stuckLow, results.data.stuckLow, 8, LineList::dataLineName);
  } else {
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

  _printSectionTitle(TX("Address Bus Results:"));
  if (results.address.any()) {
    setInk(*this, Ink::FAIL);
    _printLineList(stuckHigh, results.address.stuckHigh, 16, LineList::addressLineName);
    _printLineList(stuckLow, results.address.stuckLow, 16, LineList::addressLineName);
  } else {
    _printPass();
  }

  _printSectionTitle(TX("Control Bus Results:"));
  if (results.control.lines.any()) {
    setInk(*this, Ink::FAIL);
    _printLineList(stuckHigh, results.control.lines.stuckHigh, ControlLines::COUNT,
                   BusChecks::controlLineName);
    _printLineList(stuckLow, results.control.lines.stuckLow, ControlLines::COUNT,
                   BusChecks::controlLineName);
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
      printLineIn(*this, Ink::WARN, TX("  INCONCLUSIVE (INT* is LOW)"));
      printWrappedIn(*this, Ink::TEXT, _intLowText(), 2);
    }
    if (results.control.intAckLow) {
      _printFinding(Ink::WARN, TX("  INCONCLUSIVE (INT_ACK* is LOW)"),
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
      printLineIn(*this, Ink::WARN, TX("  INCONCLUSIVE (lines follow)"));
      for (uint8_t i = 0; i < crosstalk.count; i++) {
        char name[LineList::MAX_NAME_LENGTH + 1];
        printText(*this, TX("    "));
        BusChecks::crosstalkLineName(crosstalk.pairs[i].a, name);
        print(name);
        print(F(" - "));
        BusChecks::crosstalkLineName(crosstalk.pairs[i].b, name);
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
                   BusChecks::controlLineName);
    // Lines that nothing holds on this target, whatever they read: INT_ACK*
    // on an Expansion Interface alone.
    _printLineList(F("  Not judged: "), crosstalk.leftOut, ControlLines::COUNT,
                   BusChecks::controlLineName);
  }

  _printSectionTitle(TX("TEST* Release:"));
  if (results.testRelease == TestOutcome::FAIL) {
    _printFinding(Ink::FAIL, TX("  FAIL (still LOW)"),
                  TX("TEST* reads LOW after the harness let go of it: the Z80 is still held off "
                     "its bus. Check TEST* for a short to GND and for an expansion device that "
                     "holds it."));
  } else if (results.testRelease == TestOutcome::INCONCLUSIVE) {
    _printFinding(Ink::WARN, TX("  INCONCLUSIVE (floating)"),
                  TX("TEST* read both HIGH and LOW once it was let go: nothing pulls it up."));
    printWrapped(*this, Text::isModelIOn(), 2);
  } else {
    _printPass();
  }

  _printSectionTitle(TX("Reset Button Test:"));
  if (!results.resetRun) {
    printLineIn(*this, Ink::TEXT, TX("  not run (no Model I)"));
  } else if (results.reset.outcome == TestOutcome::FAIL && results.reset.pressSeen) {
    // The press was seen, the release was not.
    _printFinding(Ink::FAIL, TX("  FAIL (not released)"),
                  TX("RESET held over 5 s, or SYS_RES* is stuck. Re-run and release promptly."));
  } else if (results.reset.outcome == TestOutcome::FAIL) {
    // SYS_RES* was LOW before the prompt and stayed LOW.
    _printFinding(Ink::FAIL, TX("  FAIL (SYS_RES* LOW)"),
                  TX("SYS_RES* stayed LOW for 5 s from before the prompt: RESET is held, or its "
                     "switch or line is stuck."));
  } else if (results.reset.outcome == TestOutcome::INCONCLUSIVE) {
    // Inconclusive: timeout, but not a hardware issue
    _printFinding(Ink::WARN, TX("  INCONCLUSIVE (timeout)"),
                  TX("RESET was not pressed within 5 s."));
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

// The verdict of the run: printed, shown on the LED and returned.
// The bus check's verdict: one FAIL fails it, otherwise one INCONCLUSIVE
// makes it inconclusive.
TestOutcome BusCheckConsole::_overallOf(const Results& results) const {
  return busCheckOverall(outcomeOf(results.data.any()), outcomeOf(results.address.any()),
                         results.control.outcome(), results.crosstalkOutcome(), results.testRelease,
                         results.reset.outcome);
}

// How many of the checks are inconclusive.
uint8_t BusCheckConsole::_inconclusiveCount(const Results& results) const {
  return (uint8_t)((results.reset.outcome == TestOutcome::INCONCLUSIVE ? 1 : 0) +
                   (results.control.outcome() == TestOutcome::INCONCLUSIVE ? 1 : 0) +
                   (results.crosstalkOutcome() == TestOutcome::INCONCLUSIVE ? 1 : 0) +
                   (results.testRelease == TestOutcome::INCONCLUSIVE ? 1 : 0));
}

// How many lines are stuck, of the data, address and control buses: what a
// Rev A holds by design is not counted when the board is set to one.
uint8_t BusCheckConsole::_stuckLineCount(const Results& results) const {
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
  StatusLed::show(overall);
  Globals.setLastOutcome(TestArea::BUS_CHECK, overall);
  _failed = overall == TestOutcome::FAIL;
  const uint8_t inconclusiveCount = _inconclusiveCount(results);
  const __FlashStringHelper* format =
      F("Diag: RESULT %S inconclusive=%u stuck=%u release=%S reset=%S");
  logByOutcome(overall, format, Text::outcomeWord(overall), inconclusiveCount,
               _stuckLineCount(results), Text::outcomeWord(results.testRelease),
               results.resetRun ? Text::outcomeWord(results.reset.outcome) : F("none"));
  return overall;
}

void BusCheckConsole::_printOverall(const Results& results, TestOutcome overall) {
  println();
  setProgressValue(95);  // Final results processing

  // Three states, not two. A test that timed out has not been shown to be
  // good - it has not been shown to be anything. Folded into PASS, the
  // screen would say that no faults were found directly beneath its own
  // "INCONCLUSIVE" line.
  //
  // Four results can be inconclusive: the reset test, which needs an
  // operator to press a button within the timeout; the control bus when INT*
  // reads LOW, which is normal with an Expansion Interface and a fault without
  // one, or when INT_ACK* does; the experimental crosstalk check when it
  // finds a pair; and the release of TEST* when the line floats.
  const uint8_t inconclusiveCount = _inconclusiveCount(results);

  printVerdict(*this, overall);
  if (overall == TestOutcome::PASS) {
    printWrapped(*this, results.resetRun
                            ? F("No faults in the data, address, control and reset checks, and "
                                "TEST* was released.")
                            : F("No faults in the data, address and control checks, and TEST* "
                                "was released."));
  } else if (overall == TestOutcome::INCONCLUSIVE) {
    printLine(*this, TX("No faults found;"));
    print(inconclusiveCount);
    printLine(*this,
              inconclusiveCount == 1 ? TX(" check inconclusive.") : TX(" checks inconclusive."));
    printWrapped(*this,
                 TX("See the INCONCLUSIVE entries above. To re-run: Bus Check in the main menu."));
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
                             "connector and the cable for the lines above, then the shield."));
    } else if (stuckLines == 1) {
      printWrapped(*this, TX("One line is stuck. Check its buffer and trace (see above)."));
    } else if (results.testRelease == TestOutcome::FAIL) {
      printLine(*this, TX("See TEST* Release above."));
    } else {
      printLine(*this, TX("See Reset Button Test above."));
    }
  }
  println();
}

// Where the run leads: back to the menu it was started from, or on to
// hardware detection during boot.
void BusCheckConsole::_finish(TestOutcome overall) {
  setProgressValue(100);  // All tests complete

  // Where a button leads from here: see actionTaken.
  const bool goesBack = !_detectionFollows();
  setInk(*this, Ink::GREEN);
  if (goesBack) {
    printWrapped(*this, Text::pressForWayBack());
  } else {
    printWrapped(*this, TX("Press any button for HW Detection."));
  }
  println();

  // Run on request, the result stays until the operator leaves. The same
  // when TEST* was not released. And a FAIL stays on screen until the
  // operator has seen it. At the start, PASS and INCONCLUSIVE move on by
  // themselves: an unattended boot is normally inconclusive, because nobody
  // pressed RESET.
  if (_launchedFromMenu || _aborted || overall == TestOutcome::FAIL) {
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
