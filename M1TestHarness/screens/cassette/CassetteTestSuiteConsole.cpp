#include "./CassetteTestSuiteConsole.h"

#include <Arduino.h>
#include <M1Shield.h>

#include "../../BusScope.h"
#include "../../Buttons.h"
#include "../../CassetteChecks.h"
#include "../../ConsoleAccess.h"
#include "../../ConsoleFit.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../FlashList.h"
#include "../../ScreenFactory.h"
#include "../../StatusLed.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../test_types.h"
#include "./CassetteMenu.h"

namespace {

// The detail of a step that waits on the output levels, or on the motor
// relay, which did not pass.
const char CASSETTE_NEEDS_LEVELS[] PROGMEM = "not run: needs the output levels";
const char CASSETTE_NEEDS_RELAY[] PROGMEM = "not run: needs the motor relay";

// A step that gave no answer, on its line and under "Did not pass:".
const char CASSETTE_NO_ANSWER[] PROGMEM = "NO ANSWER";

// The steps, as the console names them.
constexpr char CASSETTE_STEP_NAMES[] PROGMEM =
    "Motor relay\0"
    "Contacts at rest\0"
    "Output levels\0"
    "Input flip-flop\0"
    "Output at rest\0"
    "Output held\0"
    "Crosstalk\0"
    "Relay pattern\0"
    "Input pulse rates\0"
    "Input levels\0"
    "Endurance\0";

// A small relay has switched within 10 ms of the port being written.
constexpr uint8_t CASSETTE_RELAY_SETTLE_MS = 60;

// The contacts have a 0.1 uF capacitor across them. Against the pull-up of
// a pin that is a time constant of about 3.5 ms.
constexpr uint8_t CASSETTE_CONTACT_SETTLE_MS = 25;

// The output is a resistor ladder of about 1 kOhm: it has settled long
// before this. A reading is the mean of several conversions.
constexpr uint8_t CASSETTE_OUTPUT_SETTLE_MS = 5;
constexpr uint8_t CASSETTE_OUTPUT_SAMPLES = 8;

// What sets the input flip-flop: twenty pulses at 1 kHz, the rate of the
// pulses the ROM itself writes to tape.
constexpr uint8_t CASSETTE_INPUT_PULSES = 20;
constexpr uint16_t CASSETTE_INPUT_HALF_PERIOD_US = 500;

constexpr uint8_t CASSETTE_ENDURANCE_CYCLES = 100;

// A line under "Did not pass:", "  Input pulse rates: NO ANSWER": the
// longest the name and the word take there (ConsoleFit::notPassedLine()).
static_assert(FlashList::longest(CASSETTE_STEP_NAMES) == ConsoleFit::CASSETTE_STEP_NAME &&
                  sizeof(CASSETTE_NO_ANSWER) - 1 == ConsoleFit::CASSETTE_STEP_WORD,
              "ConsoleFit has the longest step name and word");

}  // namespace

CassetteTestSuiteConsole::CassetteTestSuiteConsole() : ConsoleScreen() {
  static_assert(FlashList::entries(CASSETTE_STEP_NAMES) == STEP_COUNT, "a name for every step");

  setTitleF(ScreenName::cassTests());
  _phase = Phase::INTRO;
  _relayStep = CassetteChecks::Step::NO_ANSWER;
  _outputStep = CassetteChecks::Step::NO_ANSWER;
  _inputStep = CassetteChecks::Step::NO_ANSWER;

  // Set button navigation
  const __FlashStringHelper* buttons[] = {Hint::back(), F("RT:Start")};
  setButtonItemsF(buttons, countOf(buttons));
}

Screen* CassetteTestSuiteConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    return makeScreen<CassetteMenu>();
  }

  // RIGHT starts the tests, once, as it starts the RAM suites: a button's
  // press, the stick at rest. The run takes the bus and clicks the relay, so
  // UP pressed to look back over the introduction, or the stick pushed by
  // the way, starts nothing. loop() runs them.
  if ((action & RIGHT_ANY) && _phase == Phase::GATE && pressIsDeliberate()) {
    _phase = Phase::START_REQUESTED;
  }
  return nullptr;
}

// The introduction, and nothing else: the screen then waits in the main loop
// like every other, where every button is seen and the library keeps
// running. A loop of its own here would have neither.
void CassetteTestSuiteConsole::_executeOnce() {
  _showConnectionInstructions();
  _phase = Phase::GATE;
}

void CassetteTestSuiteConsole::loop() {
  ConsoleScreen::loop();

  if (_phase != Phase::START_REQUESTED) {
    return;
  }
  _phase = Phase::DONE;

  Paging::newPage(*this);
  showOneHint(*this, Hint::holdToStop());  // MENU is looked at between the steps
  _runAllTests();
  showOneHint(*this, Hint::back());
}

// A result stays on the LED for as long as the screen is open.
void CassetteTestSuiteConsole::close() {
  closeLedOff(*this);
}

void CassetteTestSuiteConsole::_showConnectionInstructions() {
  printWrappedIn(*this, Ink::TEXT,
                 TX("Tests the Model I's cassette port through its cable: the motor relay, "
                    "the three levels of the output, and the input."));
  println();
  printLine(*this, TX("Needs:"));
  printWrapped(*this, TX("- The cassette cable from the Model I's own socket, not an Expansion "
                         "Interface's, to the shield"));
  printWrapped(*this, TX("- No recorder on that cable"));
  println();

  printWrappedIn(*this, Ink::WARN,
                 TX("Takes the Model I's bus for some seconds. The motor relay clicks."));
  // Experimental: said before the run as after it, by the result (one text,
  // stored once).
  printWrapped(*this, TX("Experimental: the limits come from the circuit and are not yet "
                         "confirmed on machines."));
  printWrapped(*this, Text::powerCycleNotice());
  println();

  printPrompt(*this,
              TX("Press RIGHT to start, MENU to go back. While it runs: hold MENU to stop."));
  setTextInk(*this);
}

// ---------------------------------------------------------------------------
// The run
// ---------------------------------------------------------------------------

void CassetteTestSuiteConsole::_runAllTests() {
  // Experimental, as the result screen says: a captured RESULT is read with
  // that in mind.
  logInfo(TX("Cassette: START steps=%u experimental=1"), STEP_COUNT);
  const unsigned long startedAt = millis();

  BusScope bus;
  if (!bus.acquire(F("cassette tests"))) {
    showBusRefused(*this, F("Cassette"), TestArea::CASSETTE);  // no verdict: no mark
    return;
  }
  StatusLed::working();
  cueInTitle(*this, Hint::holdToStop());  // where there is no footer to say it

  // What the latch of port 0xFF holds besides the cassette bits - the video
  // mode - is read once, so that the writes of the steps keep it.
  Globals.cassette.update();

  // The lines of the steps are progress: nothing waits for a button while
  // the bus is held.
  setAutoClearPaging(*this);

  CassetteChecks::Step steps[STEP_COUNT];
  uint8_t done = 0;
  for (; done < STEP_COUNT && !menuHeld(); done++) {
    setProgressValue((uint8_t)((done * 100U) / STEP_COUNT));
    const __FlashStringHelper* name =
        (const __FlashStringHelper*)FlashList::nth(CASSETTE_STEP_NAMES, done);
    setInk(*this, Ink::STEP);
    print(name);
    printText(*this, TX("... "));

    char detail[DETAIL_SIZE];
    detail[0] = '\0';
    steps[done] = _runStep(done, detail);

    // The name and "... ": the word goes under them where the two do not fit.
    const __FlashStringHelper* verdict =
        _printStepResult(steps[done], (uint8_t)(strlen_P((PGM_P)name) + 4));
    if (detail[0] != '\0') {
      setTextInk(*this);
      printWrappedRam(*this, detail, 2);
    }

    // One line per step, as it ends, with what the screen shows. The bus is
    // held with DRAM refresh running, so the line costs nothing but its 9 ms.
    // At the level of the step: a step without an answer is a warning.
    const TestOutcome level = steps[done] == CassetteChecks::Step::FAIL ? TestOutcome::FAIL
                              : steps[done] == CassetteChecks::Step::NO_ANSWER
                                  ? TestOutcome::INCONCLUSIVE
                                  : TestOutcome::PASS;
    logByOutcome(level, TX("Cassette: %S %S: %s"), name, verdict, detail);
  }

  _restoreIdle();
  bus.release();
  cueInTitle(*this, ScreenName::cassTests());
  const unsigned long elapsedMs = millis() - startedAt;

  // MENU was held: the steps that ran are on the screen, and there is no
  // verdict over a part of the run.
  if (done < STEP_COUNT) {
    println();
    printNoVerdict(*this, Text::aborted());
    printWrapped(*this, Sentence()
                            .add(TX("Stopped before step "))
                            .add((uint8_t)(done + 1))
                            .add(TX(" of "))
                            .add(STEP_COUNT)
                            .add(F(".")));
    printPrompt(*this, Text::pressMenuForBack());
    keepNoOutcome(TestArea::CASSETTE, NoVerdict::ABORTED);  // no verdict: no mark
    logWarn(TX("Cassette: RESULT ABORTED step=%u ms=%lu"), (unsigned int)(done + 1), elapsedMs);
    // The press that stopped the run must not also leave the screen.
    waitForMenuRelease();
    return;
  }
  setProgressValue(100);

  // The result is read, not watched: a full page of it waits for a button.
  setPagingMode(PAGING_WAIT_BUTTON);
  uint8_t passed = 0;
  uint8_t failed = 0;
  uint8_t noAnswer = 0;
  for (uint8_t i = 0; i < STEP_COUNT; i++) {
    passed = (uint8_t)(passed + (steps[i] == CassetteChecks::Step::PASS ? 1 : 0));
    failed = (uint8_t)(failed + (steps[i] == CassetteChecks::Step::FAIL ? 1 : 0));
    noAnswer = (uint8_t)(noAnswer + (steps[i] == CassetteChecks::Step::NO_ANSWER ? 1 : 0));
  }
  const TestOutcome outcome = CassetteChecks::overall(
      steps, STEP_COUNT, CassetteChecks::anyLoopAnswered(_relayStep, _outputStep, _inputStep));

  // The verdict before the text - the LED, the menu's mark and the one line
  // a captured log is searched for: a full page waits for a button, and they
  // would wait with it.
  keepOutcome(TestArea::CASSETTE, outcome);
  logByOutcome(outcome, TX("Cassette: RESULT %S passed=%u failed=%u noAnswer=%u ms=%lu"),
               Text::outcomeWord(outcome), passed, failed, noAnswer, elapsedMs);

  // Then the results' page, the verdict first (conventions 2.1). The steps'
  // lines were progress, which most panels' pages have cleared by now: a
  // FAIL names here the steps that did not pass.
  Paging::newPage(*this);
  printVerdict(*this, outcome);
  printText(*this, TX("Passed "));
  print(passed);
  printText(*this, TX(", failed "));
  print(failed);
  print(F(", "));
  breakForValue(*this, ConsoleFit::CASSETTE_COUNTS_LEAD, ConsoleFit::CASSETTE_COUNTS_REST);
  printText(*this, TX("no answer "));
  println(noAnswer);

  if (outcome == TestOutcome::INCONCLUSIVE) {
    printWrapped(*this, TX("Nothing came back through the cable. Is it plugged into the Model "
                           "I's own socket and the shield, and the Model I on?"));
  } else if (outcome == TestOutcome::FAIL) {
    _printNotPassed(steps);
    if (noAnswer != 0) {
      printWrapped(*this, TX("Where a step has no answer, check that line of the cable first."));
    }
  }
  printWrappedIn(*this, Ink::WARN,
                 TX("Experimental: the limits come from the circuit and are not yet "
                    "confirmed on machines."));
  printWrapped(*this, Text::powerCycleNotice());
  println();
  printPrompt(*this, Text::pressMenuForBack());
}

// Under a FAIL, each step that did not pass (CassetteChecks::listed()), by
// name and in the ink of its word: "  Output levels: FAIL" where the line
// has room, else the word under the name, "    NO ANSWER" - never "NO" at
// the end of one line and "ANSWER" on the next (ConsoleFit::fitsOnLine()).
void CassetteTestSuiteConsole::_printNotPassed(const CassetteChecks::Step* steps) {
  printLine(*this, TX("Did not pass:"));
  const uint8_t columns = consoleColumns();
  for (uint8_t i = 0; i < STEP_COUNT; i++) {
    if (!CassetteChecks::listed(steps[i])) {
      continue;
    }
    const bool fault = steps[i] == CassetteChecks::Step::FAIL;
    const char* name = FlashList::nth(CASSETTE_STEP_NAMES, i);
    const __FlashStringHelper* said = fault ? Text::outcomeWord(TestOutcome::FAIL)
                                            : (const __FlashStringHelper*)CASSETTE_NO_ANSWER;
    setInk(*this, fault ? Ink::FAIL : Ink::WARN);
    print(F("  "));
    print((const __FlashStringHelper*)name);
    print(':');
    if (ConsoleFit::fitsOnLine(
            columns,
            ConsoleFit::notPassedLine((uint8_t)strlen_P(name), (uint8_t)strlen_P((PGM_P)said)))) {
      print(' ');
    } else {
      println();
      print(F("    "));
    }
    println(said);
  }
  setTextInk(*this);
}

CassetteChecks::Step CassetteTestSuiteConsole::_runStep(uint8_t index, char* detail) {
  switch (index) {
    case 0:
      return _testMotorRelay(detail);
    case 1:
      return _testContactsAtRest(detail);
    case 2:
      return _testOutputLevels(detail);
    case 3:
      return _testInputFlipFlop(detail);
    case 4:
      return _testOutputAtRest(detail);
    case 5:
      return _testOutputHeld(detail);
    case 6:
      return _testCrosstalk(detail);
    case 7:
      return _testRelayPattern(detail);
    case 8:
      return _testInputPulseRates(detail);
    case 9:
      return _testInputLevels(detail);
    default:
      return _testEndurance(detail);
  }
}

// What a step found, ending its line after the `used` columns of the step's
// name - or under it, where the two do not fit (breakForValue()): "Motor
// relay..." over "NO ANSWER" on 21 columns. A step that only drives outputs
// says so: nothing came back that could be judged. Returns the word, for the
// log.
const __FlashStringHelper* CassetteTestSuiteConsole::_printStepResult(CassetteChecks::Step result,
                                                                      uint8_t used) {
  const __FlashStringHelper* text = F("DONE (no check)");
  uint16_t ink = Ink::TEXT;
  switch (result) {
    case CassetteChecks::Step::PASS:
      text = Text::outcomeWord(TestOutcome::PASS);
      ink = Ink::PASS;
      break;
    case CassetteChecks::Step::FAIL:
      text = Text::outcomeWord(TestOutcome::FAIL);
      ink = Ink::FAIL;
      break;
    case CassetteChecks::Step::NO_ANSWER:
      text = (const __FlashStringHelper*)CASSETTE_NO_ANSWER;
      ink = Ink::WARN;
      break;
    case CassetteChecks::Step::NO_CHECK:
      break;
  }
  setInk(*this, ink);
  breakForValue(*this, used, (uint8_t)strlen_P((PGM_P)text));
  println(text);
  return text;
}

// ---------------------------------------------------------------------------
// What the steps share
// ---------------------------------------------------------------------------

// WARNING - CR1 and CR2 must never both be outputs.
//
// The library says so itself (M1Shield.h): "WARNING: Incorrect usage can
// damage your Arduino! CR1 and CR2 may be connected together on some
// systems." They are: the two pins go to the two contacts of the Model I's
// cassette motor relay, with no series resistor on the shield. When the relay
// is closed the two Mega pins are joined, and two outputs at opposite levels
// are then a direct short from one pin to the other.
//
// So CR2 is never an output in this file, and it is made an input before
// CR1 becomes one. These two functions are the only place the directions
// change. See docs/constraints.md, section 12.
void CassetteTestSuiteConsole::_driveOnlyCR1(bool level) {
  M1Shield.setCR2Mode(false);  // CR2 to input first
  M1Shield.writeCR1(level);    // the level before the direction
  M1Shield.setCR1Mode(true);
}

// Both inputs, pull-ups off.
void CassetteTestSuiteConsole::_releaseCR() {
  M1Shield.setCR1Mode(false);
  M1Shield.setCR2Mode(false);
  M1Shield.writeCR1(false);
  M1Shield.writeCR2(false);
}

// Both inputs, pull-ups on, settled: each reads HIGH unless something holds
// it LOW.
void CassetteTestSuiteConsole::_pullUpContacts() {
  _releaseCR();
  M1Shield.writeCR1(true);
  M1Shield.writeCR2(true);
  delay(CASSETTE_CONTACT_SETTLE_MS);
}

// What a step that builds on a loop says when the loop did not pass
// (CassetteChecks::canBuildOn()): `why` as its detail, and the loop's answer
// (CassetteChecks::withoutLoop()). The step runs nothing.
CassetteChecks::Step CassetteTestSuiteConsole::_withoutLoop(CassetteChecks::Step loop,
                                                            const char* why, char* detail) {
  static_assert(
      sizeof(CASSETTE_NEEDS_LEVELS) <= DETAIL_SIZE && sizeof(CASSETTE_NEEDS_RELAY) <= DETAIL_SIZE,
      "the details fit");
  strcpy_P(detail, why);
  return CassetteChecks::withoutLoop(loop);
}

void CassetteTestSuiteConsole::_setRelay(bool on) {
  if (on) {
    Globals.cassette.activateRemote();
  } else {
    Globals.cassette.deactivateRemote();
  }
  delay(CASSETTE_RELAY_SETTLE_MS);
}

// Whether the contacts of the motor relay are joined: CR1 drives LOW, CR2 is
// an input with its pull-up on, and reads LOW when the relay connects them.
// A plain input would not do: the capacitor across the contacts couples the
// edge of CR1 onto a line that floats.
bool CassetteTestSuiteConsole::_relayClosed() {
  _driveOnlyCR1(false);
  M1Shield.writeCR2(true);  // the pull-up of an input
  delay(CASSETTE_CONTACT_SETTLE_MS);
  const bool closed = !M1Shield.readCR2();
  _releaseCR();
  return closed;
}

// The level of the cassette output, in counts.
uint16_t CassetteTestSuiteConsole::_readOutput() {
  uint16_t sum = 0;
  for (uint8_t i = 0; i < CASSETTE_OUTPUT_SAMPLES; i++) {
    sum = (uint16_t)(sum + M1Shield.readCassetteOut());
  }
  return (uint16_t)(sum / CASSETTE_OUTPUT_SAMPLES);
}

// Writes bits 0 and 1 of port 0xFF and reads the output. 00 is the level at
// rest, 0.46 V; 01 is 0.85 V; 10 is 0 V.
uint16_t CassetteTestSuiteConsole::_outputAt(bool bit0, bool bit1) {
  Globals.cassette.writeRaw(bit0, bit1);
  delay(CASSETTE_OUTPUT_SETTLE_MS);
  return _readOutput();
}

// Pulses on the Model I's cassette input. The pin has no PWM: a value below
// 128 is LOW and one from 128 is HIGH (docs/constraints.md, section 12).
void CassetteTestSuiteConsole::_pulseInput(uint8_t pulses, uint16_t halfPeriodUs) {
  for (uint8_t i = 0; i < pulses; i++) {
    M1Shield.writeCassetteIn(255);
    delayMicroseconds(halfPeriodUs);
    M1Shield.writeCassetteIn(0);
    delayMicroseconds(halfPeriodUs);
  }
}

// Holds the output at one level and reads it several times: at rest, or at
// the high level.
CassetteChecks::Step CassetteTestSuiteConsole::_steadyOutput(bool high, uint8_t readings,
                                                             uint8_t gapMs, char* detail) {
  if (!CassetteChecks::canBuildOn(_outputStep)) {
    return _withoutLoop(_outputStep, CASSETTE_NEEDS_LEVELS, detail);
  }

  uint16_t values[10];
  if (readings > countOf(values)) {
    readings = countOf(values);
  }
  _outputAt(high, false);
  for (uint8_t i = 0; i < readings; i++) {
    delay(gapMs);
    values[i] = _readOutput();
  }
  _outputAt(false, false);

  const CassetteChecks::Range range = CassetteChecks::rangeOf(values, readings);
  formatText(detail, DETAIL_SIZE, TX("%u to %u mV"), CassetteChecks::toMillivolts(range.lowest),
             CassetteChecks::toMillivolts(range.highest));
  static_assert(sizeof("65535 to 65535 mV") <= DETAIL_SIZE, "the detail at its longest");
  return CassetteChecks::steady(values, readings);
}

// Relay off, output at rest, input LOW, contacts let go.
void CassetteTestSuiteConsole::_restoreIdle() {
  _setRelay(false);
  Globals.cassette.writeRaw(false, false);
  M1Shield.writeCassetteIn(0);
  _releaseCR();
}

// ---------------------------------------------------------------------------
// The steps
// ---------------------------------------------------------------------------

// Port 0xFF bit 2 switches the relay, and its contacts are on CR1 and CR2:
// open, joined, open again.
CassetteChecks::Step CassetteTestSuiteConsole::_testMotorRelay(char* detail) {
  _setRelay(false);
  const bool closedWhenOff = _relayClosed();
  _setRelay(true);
  const bool closedWhenOn = _relayClosed();
  _setRelay(false);
  const bool closedWhenOffAgain = _relayClosed();

  const char* const closedWord = PSTR("closed");
  const char* const openWord = PSTR("open");
  formatText(detail, DETAIL_SIZE, TX("off: %S  on: %S  off: %S"),
             closedWhenOff ? closedWord : openWord, closedWhenOn ? closedWord : openWord,
             closedWhenOffAgain ? closedWord : openWord);
  static_assert(sizeof("off: closed  on: closed  off: closed") <= DETAIL_SIZE,
                "the detail at its longest");
  _relayStep = CassetteChecks::relay(closedWhenOff, closedWhenOn, closedWhenOffAgain);
  return _relayStep;
}

// With the relay off, neither contact is connected to anything: as inputs
// with their pull-ups on, both read HIGH. A LOW is a short to ground on that
// line. This looks at the shield's side only, and passes without a cable.
CassetteChecks::Step CassetteTestSuiteConsole::_testContactsAtRest(char* detail) {
  _pullUpContacts();
  const bool cr1 = M1Shield.readCR1();
  const bool cr2 = M1Shield.readCR2();
  _releaseCR();

  const char* const highWord = PSTR("HIGH");
  const char* const lowWord = PSTR("LOW");
  formatText(detail, DETAIL_SIZE, TX("CR1: %S  CR2: %S"), cr1 ? highWord : lowWord,
             cr2 ? highWord : lowWord);
  static_assert(sizeof("CR1: HIGH  CR2: HIGH") <= DETAIL_SIZE, "the detail at its longest");
  return cr1 && cr2 ? CassetteChecks::Step::PASS : CassetteChecks::Step::FAIL;
}

// The three voltages of the output, by the two bits that make them.
CassetteChecks::Step CassetteTestSuiteConsole::_testOutputLevels(char* detail) {
  const uint16_t low = _outputAt(false, true);
  const uint16_t idle = _outputAt(false, false);
  const uint16_t high = _outputAt(true, false);
  _outputAt(false, false);

  formatText(detail, DETAIL_SIZE, TX("%u, %u, %u mV (0, 460, 850)"),
             CassetteChecks::toMillivolts(low), CassetteChecks::toMillivolts(idle),
             CassetteChecks::toMillivolts(high));
  static_assert(sizeof("65535, 65535, 65535 mV (0, 460, 850)") <= DETAIL_SIZE,
                "the detail at its longest");
  _outputStep = CassetteChecks::outputLevels(low, idle, high);
  return _outputStep;
}

// Pulses on the input set the flip-flop behind bit 7 of port 0xFF, and a
// write to the port clears it. Cassette::readRaw() reads the bit and then
// writes the port: every reading is also a clearing.
CassetteChecks::Step CassetteTestSuiteConsole::_testInputFlipFlop(char* detail) {
  M1Shield.writeCassetteIn(0);
  delay(CASSETTE_OUTPUT_SETTLE_MS);
  Globals.cassette.readRaw();  // whatever was there
  delay(CASSETTE_OUTPUT_SETTLE_MS);
  const bool setWhenQuiet = Globals.cassette.readRaw();
  _pulseInput(CASSETTE_INPUT_PULSES, CASSETTE_INPUT_HALF_PERIOD_US);
  const bool setAfterPulses = Globals.cassette.readRaw();
  delay(CASSETTE_OUTPUT_SETTLE_MS);
  const bool setAfterClear = Globals.cassette.readRaw();

  formatText(detail, DETAIL_SIZE, TX("quiet: %u  pulses: %u  cleared: %u"), setWhenQuiet ? 1 : 0,
             setAfterPulses ? 1 : 0, setAfterClear ? 1 : 0);
  static_assert(sizeof("quiet: 1  pulses: 1  cleared: 1") <= DETAIL_SIZE,
                "the detail at its longest");
  _inputStep = CassetteChecks::inputLatch(setWhenQuiet, setAfterPulses, setAfterClear);
  return _inputStep;
}

// The output at rest, read five times in a tenth of a second.
CassetteChecks::Step CassetteTestSuiteConsole::_testOutputAtRest(char* detail) {
  return _steadyOutput(false, 5, 20, detail);
}

// The output at its high level for a second.
CassetteChecks::Step CassetteTestSuiteConsole::_testOutputHeld(char* detail) {
  return _steadyOutput(true, 10, 100, detail);
}

// The paths must not move each other: the output stays where it is while a
// contact is toggled and while the input is pulsed, and the contacts stay
// HIGH while the input is pulsed.
CassetteChecks::Step CassetteTestSuiteConsole::_testCrosstalk(char* detail) {
  if (!CassetteChecks::canBuildOn(_outputStep)) {
    return _withoutLoop(_outputStep, CASSETTE_NEEDS_LEVELS, detail);
  }
  const uint16_t rest = _outputAt(false, false);
  uint8_t outputMoved = 0;
  uint8_t contactLow = 0;

  for (uint8_t i = 0; i < 10; i++) {
    _driveOnlyCR1(i % 2 == 0);
    delay(10);
    outputMoved = (uint8_t)(outputMoved + (CassetteChecks::moved(rest, _readOutput()) ? 1 : 0));
  }

  _pullUpContacts();
  for (uint8_t i = 0; i < 5; i++) {
    _pulseInput(CASSETTE_INPUT_PULSES, CASSETTE_INPUT_HALF_PERIOD_US);
    outputMoved = (uint8_t)(outputMoved + (CassetteChecks::moved(rest, _readOutput()) ? 1 : 0));
    contactLow = (uint8_t)(contactLow + (M1Shield.readCR1() && M1Shield.readCR2() ? 0 : 1));
  }
  _releaseCR();
  Globals.cassette.readRaw();  // the pulses set the flip-flop

  formatText(detail, DETAIL_SIZE, TX("output moved: %u  contact LOW: %u"), outputMoved, contactLow);
  static_assert(sizeof("output moved: 255  contact LOW: 255") <= DETAIL_SIZE,
                "the detail at its longest");
  return outputMoved == 0 && contactLow == 0 ? CassetteChecks::Step::PASS
                                             : CassetteChecks::Step::FAIL;
}

// Eight levels through the closed relay: CR1 sends them, CR2 has to read
// them back.
CassetteChecks::Step CassetteTestSuiteConsole::_testRelayPattern(char* detail) {
  if (!CassetteChecks::canBuildOn(_relayStep)) {
    return _withoutLoop(_relayStep, CASSETTE_NEEDS_RELAY, detail);
  }
  _setRelay(true);
  uint8_t received = 0;
  for (uint8_t bit = 0; bit < 8; bit++) {
    _driveOnlyCR1((CassetteChecks::RELAY_PATTERN & (uint8_t)(0x80 >> bit)) != 0);
    M1Shield.writeCR2(true);  // the pull-up of an input
    delay(5);
    received = (uint8_t)((received << 1) | (M1Shield.readCR2() ? 1 : 0));
  }
  _releaseCR();
  _setRelay(false);

  formatText(detail, DETAIL_SIZE, TX("sent 0x%02X  got 0x%02X"), CassetteChecks::RELAY_PATTERN,
             received);
  static_assert(sizeof("sent 0xFF  got 0xFF") <= DETAIL_SIZE, "the detail at its longest");
  return CassetteChecks::wrongBits(CassetteChecks::RELAY_PATTERN, received) == 0
             ? CassetteChecks::Step::PASS
             : CassetteChecks::Step::FAIL;
}

// Pulses on the input at five rates, and a square wave on CR1 at three.
// Nothing comes back from either that says how fast is fast enough.
//
// After each rate the flip-flop is read (and so cleared): a 1 or a 0 per
// rate, slowest last, for the log. Not judged until the limits are known
// from a machine that works (TODO.md, "Unfinished features": Cassette test
// suite).
CassetteChecks::Step CassetteTestSuiteConsole::_testInputPulseRates(char* detail) {
  static const uint16_t halfPeriodsUs[] PROGMEM = {100, 250, 500, 1000, 2000};
  char set[countOf(halfPeriodsUs) + 1];
  Globals.cassette.readRaw();  // whatever was there
  for (uint8_t i = 0; i < countOf(halfPeriodsUs); i++) {
    _pulseInput(10, pgm_read_word(&halfPeriodsUs[i]));
    delay(5);
    set[i] = Globals.cassette.readRaw() ? '1' : '0';
  }
  set[countOf(halfPeriodsUs)] = '\0';

  // Half a period of 100, 50 and 20 ms: 5, 10 and 25 Hz, four periods each.
  static const uint8_t halfPeriodsMs[] PROGMEM = {100, 50, 20};
  for (uint8_t i = 0; i < countOf(halfPeriodsMs); i++) {
    for (uint8_t edge = 0; edge < 8; edge++) {
      _driveOnlyCR1(edge % 2 == 0);
      delay(pgm_read_byte(&halfPeriodsMs[i]));
    }
  }
  _releaseCR();

  // A digit a rate: "rates set 01111; CR1 5, 10, 25 Hz", 33 characters.
  formatText(detail, DETAIL_SIZE, TX("rates set %s; CR1 5, 10, 25 Hz"), set);
  static_assert(sizeof("rates set ; CR1 5, 10, 25 Hz") + countOf(halfPeriodsUs) <= DETAIL_SIZE,
                "the detail at its longest");
  return CassetteChecks::Step::NO_CHECK;
}

// The five values the input was written with since this suite was first
// written. The pin makes two levels of them: LOW below 128, HIGH from 128.
// After each the flip-flop is read, as after the pulse rates: an edge may
// have set it.
CassetteChecks::Step CassetteTestSuiteConsole::_testInputLevels(char* detail) {
  static const uint8_t values[] PROGMEM = {0, 64, 128, 192, 255};
  char set[countOf(values) + 1];
  Globals.cassette.readRaw();  // whatever was there
  for (uint8_t i = 0; i < countOf(values); i++) {
    M1Shield.writeCassetteIn(pgm_read_byte(&values[i]));
    delay(20);
    set[i] = Globals.cassette.readRaw() ? '1' : '0';
  }
  set[countOf(values)] = '\0';
  M1Shield.writeCassetteIn(0);
  Globals.cassette.readRaw();  // the last edge, cleared

  formatText(detail, DETAIL_SIZE, TX("LOW below 128, HIGH from 128; set %s"), set);
  static_assert(sizeof("LOW below 128, HIGH from 128; set ") + countOf(values) <= DETAIL_SIZE,
                "the detail at its longest");
  return CassetteChecks::Step::NO_CHECK;
}

// A hundred steps from rest to the high level and back: every one has to be
// a step.
CassetteChecks::Step CassetteTestSuiteConsole::_testEndurance(char* detail) {
  if (!CassetteChecks::canBuildOn(_outputStep)) {
    return _withoutLoop(_outputStep, CASSETTE_NEEDS_LEVELS, detail);
  }
  uint8_t wrong = 0;
  for (uint8_t i = 0; i < CASSETTE_ENDURANCE_CYCLES; i++) {
    const uint16_t high = _outputAt(true, false);
    const uint16_t idle = _outputAt(false, false);
    wrong = (uint8_t)(wrong + (high >= idle + CassetteChecks::MIN_STEP ? 0 : 1));
  }

  formatText(detail, DETAIL_SIZE, TX("%u cycles, %u wrong"), CASSETTE_ENDURANCE_CYCLES, wrong);
  static_assert(sizeof("255 cycles, 255 wrong") <= DETAIL_SIZE, "the detail at its longest");
  return wrong == 0 ? CassetteChecks::Step::PASS : CassetteChecks::Step::FAIL;
}
