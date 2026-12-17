#include "./AdvancedSignalController.h"

#include <Arduino.h>
#include <Model1LowLevel.h>

#include "../../BusScope.h"
#include "../../BusWalk.h"
#include "../../Buttons.h"
#include "../../ControlLines.h"
#include "../../CountOf.h"
#include "../../LineList.h"
#include "../../StatusLed.h"
#include "../../Texts.h"
#include "../../globals.h"

// Global instance
AdvancedSignalController AdvancedSignals;

namespace {

// The pin behind each line of the generator, in GeneratorLine order.
const ControlLine SIGGEN_CONTROL_LINES[] PROGMEM = {
    ControlLine::RAS, ControlLine::CAS, ControlLine::MUX,  ControlLine::RD, ControlLine::WR,
    ControlLine::IN,  ControlLine::OUT, ControlLine::WAIT, ControlLine::INT};
static_assert(countOf(SIGGEN_CONTROL_LINES) == SignalRules::GENERATOR_LINE_COUNT,
              "one pin for each line of the generator");

ControlLine siggenControlLine(SignalRules::GeneratorLine line) {
  return (ControlLine)pgm_read_byte(&SIGGEN_CONTROL_LINES[(uint8_t)line]);
}

// Put one control line into the state its setting asks for, without a glitch.
//
// The order of the two register writes is the point. A pin that becomes an
// output gets its level first and its direction second, so it never drives
// the level left in the latch by whoever used it last. A pin that becomes an
// input gets its direction first and its latch second, so it stops driving
// before anything changes, and its pull-up ends up as asked: off for a line
// that floats, on for INT* or WAIT* set HIGH, which are never driven HIGH
// (SignalRules::pinSettingOf). Most of these lines are active-low strobes: a
// LOW that nobody asked for is a memory or port access on the Model I.
void siggenApplyLine(ControlLine line, SignalRules::LineDrive drive) {
  const bool shared = line == ControlLine::INT || line == ControlLine::WAIT;
  switch (SignalRules::pinSettingOf(drive, shared)) {
    case SignalRules::PinSetting::INPUT_PLAIN:
      ControlLines::release(line);
      break;
    case SignalRules::PinSetting::INPUT_PULLED_UP:
      ControlLines::pullUp(line);
      break;
    case SignalRules::PinSetting::OUTPUT_LOW:
      ControlLines::drive(line, LOW);
      break;
    case SignalRules::PinSetting::OUTPUT_HIGH:
      ControlLines::drive(line, HIGH);
      break;
  }
}

// The walks by BusPattern, from WALK_ONE on (BusWalk.h).
const char SIGGEN_WALK_NAMES[6][7] PROGMEM = {"Walk1", "Sweep1", "Multi1",
                                              "Walk0", "Sweep0", "Multi0"};

// A bus setting as the menu and the log show it. The address bus is 16 bits
// wide and the data bus 8, and the fixed patterns are shown at that width.
const __FlashStringHelper* siggenPatternString(SignalRules::BusPattern pattern, bool sixteenBit) {
  if (BusWalk::isWalk(pattern)) {
    return (const __FlashStringHelper*)
        SIGGEN_WALK_NAMES[(uint8_t)pattern - (uint8_t)SignalRules::BusPattern::WALK_ONE];
  }
  switch (pattern) {
    case SignalRules::BusPattern::X00:
      return sixteenBit ? F("0x0000") : F("0x00");
    case SignalRules::BusPattern::X55:
      return sixteenBit ? F("0x5555") : F("0x55");
    case SignalRules::BusPattern::XAA:
      return sixteenBit ? F("0xAAAA") : F("0xAA");
    case SignalRules::BusPattern::XFF:
      return sixteenBit ? F("0xFFFF") : F("0xFF");
    case SignalRules::BusPattern::COUNT_UP:
      return F("Count");
    default:
      return F("Float");
  }
}

// A line setting as the menu and the log show it: the electrical state of
// the pin. Whether LOW is the line's active level is in its name ("RD*").
const __FlashStringHelper* siggenDriveString(SignalRules::LineDrive drive) {
  switch (drive) {
    case SignalRules::LineDrive::DRIVEN_LOW:
      return F("LOW");
    case SignalRules::LineDrive::DRIVEN_HIGH:
      return F("HIGH");
    default:
      return F("Float");
  }
}

// The refresh notice (on taking the bus) and the power-cycle notice (on
// giving it back) are each said once per power-up, by whichever screen
// changed TEST*.
bool siggenRefreshNoticeShown = false;
bool siggenPowerCycleNoticeShown = false;

// By count period (SignalRules::countPeriodMs). A table, not a switch: a
// switch that only returns addresses becomes a table of its own, in RAM
// (Texts.cpp).
const char SIGGEN_COUNT_PERIOD_NAMES[SignalRules::COUNT_PERIOD_COUNT][6] PROGMEM = {
    "100ms", "250ms", "500ms", "1s", "5s", "10s", "30s", "60s",
};

// The name of a count period; an index out of the list is the period it
// means, 1 s.
// Not inlined: three callers.
__attribute__((noinline)) const __FlashStringHelper* siggenDurationString(uint8_t index) {
  const uint8_t row =
      index < SignalRules::COUNT_PERIOD_COUNT ? index : SignalRules::DEFAULT_COUNT_PERIOD;
  return (const __FlashStringHelper*)SIGGEN_COUNT_PERIOD_NAMES[row];
}

}  // namespace

AdvancedSignalController::AdvancedSignalController() {
  _isActive = false;
  _testSignalActive = false;
  _addressCountDuration = SignalRules::DEFAULT_COUNT_PERIOD;  // 1 s
  _dataCountDuration = SignalRules::DEFAULT_COUNT_PERIOD;
  _resetModes();  // both buses and every line floating

  _lastAddressUpdate = 0;
  _lastDataUpdate = 0;
  _currentAddressValue = 0;
  _currentDataValue = 0;
}

void AdvancedSignalController::begin() {
  if (!_isActive) {
    // Stop the Model1 instance from controlling the signals
    enterLowLevelMode();
    _isActive = true;

    // TEST* as the library leaves it released, an input with its pull-up on,
    // which Model1.end() takes off: _setTestSignalActive() reads the line
    // before it asserts it, and on an Expansion Interface alone nothing else
    // pulls it up. Switched on here, it has long settled by then.
    releaseTestPin();

    // Bring the pins in line with the model, which says: nothing driven.
    // Model1.end() leaves every pin an input, TEST* too; WAIT* and INT* are
    // shared lines and float here until the operator sets them.
    _configureSignalDirections();

    // Reset timing when starting
    _lastAddressUpdate = 0;
    _lastDataUpdate = 0;

    logInfo(TX("SigGen: started, the harness drives the pins itself"));
  }
}

void AdvancedSignalController::end() {
  if (_isActive) {
    _isActive = false;

    // Let go of every pin before the library takes them back. The library
    // only undoes pin directions it set itself, so an address or data bus
    // that this controller switched to output would stay driven - against
    // the Z80, as soon as TEST* is released.
    const bool held = _testSignalActive;
    _releaseBus();
    _currentAddressValue = 0;
    _currentDataValue = 0;
    // Left with TEST* LOW: the release is logged as from TEST*'s row, and
    // the power-cycle caution where that row has not shown it yet. It is not
    // marked shown: the screen is closing, and the row still shows it once.
    if (held) {
      logInfo(TX("SigGen: TEST* = HIGH, bus released on leaving"));
      if (!siggenPowerCycleNoticeShown) {
        logWarn(TX("SigGen: %S"), Text::powerCycleNotice());
      }
    }

    // Restart Model1 to allow it to control signals again (begin(2), through
    // startLibrary(): see exitLowLevelMode()).
    exitLowLevelMode();
    StatusLed::off();  // the bus is the Z80's again

    logInfo(TX("SigGen: stopped, all lines released to the library"));
  }
}

void AdvancedSignalController::loop() {
  // Only while the controller runs and TEST* is LOW.
  if (!_isActive || !_testSignalActive) {
    return;
  }

  unsigned long currentTime = millis();
  bool updateNeeded = false;

  // Walk all sets the buses and the lines itself, a step per address step.
  if (isWalkingAll()) {
    if (currentTime - _lastAddressUpdate >= SignalRules::countPeriodMs(_addressCountDuration)) {
      _walkAllStep = (uint8_t)((_walkAllStep + 1) % BusWalk::walkAllLength(_revA()));
      _applyWalkAllStep();
      _lastAddressUpdate = currentTime;
      if (_walkAllStep == 0) {
        logInfo(TX("SigGen: walk all, lap done"));
      }
    }
    return;
  }

  // Address bus. A floating bus keeps its value and is not driven; the pins
  // are placed by _configureSignalDirections(). A fixed pattern has its value
  // from _setAddressPattern(), and only a count or a walk moves here.
  if (SignalRules::isMovingPattern(_addressPattern) &&
      currentTime - _lastAddressUpdate >= SignalRules::countPeriodMs(_addressCountDuration)) {
    // The counter steps over 0x37E0-0x37FF while WR* is asserted, and over
    // the keyboard's 0x3800-0x3BFF while the keyboard would drive against
    // the data bus; a walk leaves out the positions there.
    const bool writeAsserted = _writeAsserted();
    const bool keyboardFights = _keyboardFights();
    bool skipped;
    if (BusWalk::isWalk(_addressPattern)) {
      const uint8_t position = (uint8_t)_currentAddressValue;
      const uint8_t next =
          BusWalk::nextAddressPosition(_addressPattern, position, writeAsserted, keyboardFights);
      skipped = next != BusWalk::next(_addressPattern, BusWalk::ADDRESS_BITS, position);
      _currentAddressValue = next;
    } else {
      const uint16_t next =
          SignalRules::nextCountAddress(_currentAddressValue, writeAsserted, keyboardFights);
      skipped = next != (uint16_t)(_currentAddressValue + 1);
      _currentAddressValue = next;
    }
    if (skipped) {
      logWarn(TX("SigGen: address skipped to %04X"), currentAddressValue());
    }
    _lastAddressUpdate = currentTime;
    updateNeeded = true;
  }

  // Data bus, the same way, without rules. Its counter wraps from 0xFF to
  // 0x00.
  if (SignalRules::isMovingPattern(_dataPattern) &&
      currentTime - _lastDataUpdate >= SignalRules::countPeriodMs(_dataCountDuration)) {
    _currentDataValue = BusWalk::isWalk(_dataPattern)
                            ? BusWalk::next(_dataPattern, BusWalk::DATA_BITS, _currentDataValue)
                            : (uint8_t)(_currentDataValue + 1);
    _lastDataUpdate = currentTime;
    updateNeeded = true;
  }

  // Apply all signal states to Model1 if any changes occurred
  if (updateNeeded) {
    _applySignalsToModel1();
  }
}

// Configuration getters
bool AdvancedSignalController::isTestSignalActive() const {
  return _testSignalActive;
}

SignalRules::BusPattern AdvancedSignalController::addressPattern() const {
  return _addressPattern;
}

SignalRules::BusPattern AdvancedSignalController::dataPattern() const {
  return _dataPattern;
}

SignalRules::LineDrive AdvancedSignalController::lineDrive(SignalRules::GeneratorLine line) const {
  return _lineDrive[(uint8_t)line];
}

// The settings as a list.
bool AdvancedSignalController::isWalkingAll() const {
  return _walkAllStep != WALK_ALL_OFF_STEP;
}

uint8_t AdvancedSignalController::walkAllStep() const {
  return _walkAllStep;
}

// The name of the line Walk all asserts now: "A3", "D5", "RD*". `out` holds
// LineList::MAX_NAME_LENGTH characters and the end.
void AdvancedSignalController::walkAllLineName(char* out) const {
  const BusWalk::WalkAllStep step = BusWalk::walkAll(_walkAllStep, _revA());
  if (step.line != BusWalk::NO_LINE) {
    LineList::controlLineName((uint8_t)siggenControlLine((SignalRules::GeneratorLine)step.line),
                              out);
  } else if (_walkAllStep < BusWalk::ADDRESS_BITS) {
    LineList::addressLineName(_walkAllStep, out);
  } else {
    LineList::dataLineName((uint8_t)(_walkAllStep - BusWalk::ADDRESS_BITS), out);
  }
}

uint8_t AdvancedSignalController::option(SignalRules::GeneratorSetting setting) const {
  if (setting == SignalRules::GeneratorSetting::TEST) {
    return _testSignalActive ? SignalRules::TEST_ASSERTED : SignalRules::TEST_RELEASED;
  }
  if (setting == SignalRules::GeneratorSetting::WALK_ALL) {
    return isWalkingAll() ? SignalRules::WALK_ALL_ON : SignalRules::WALK_ALL_OFF;
  }
  if (setting == SignalRules::GeneratorSetting::ADDRESS) {
    return (uint8_t)_addressPattern;
  }
  if (setting == SignalRules::GeneratorSetting::ADDRESS_STEP) {
    return _addressCountDuration;
  }
  if (setting == SignalRules::GeneratorSetting::DATA) {
    return (uint8_t)_dataPattern;
  }
  if (setting == SignalRules::GeneratorSetting::DATA_STEP) {
    return _dataCountDuration;
  }
  return (uint8_t)lineDrive(SignalRules::lineOf(setting));
}

bool AdvancedSignalController::available(SignalRules::GeneratorSetting setting) const {
  return SignalRules::settingAvailable(setting, _testSignalActive, isWalkingAll());
}

SignalRules::SignalHazard AdvancedSignalController::hazardOf(SignalRules::GeneratorSetting setting,
                                                             uint8_t to) const {
  return SignalRules::choiceHazard(setting, option(setting), to, _dataPattern,
                                   lineDrive(SignalRules::GeneratorLine::RD),
                                   lineDrive(SignalRules::GeneratorLine::IN), _revA());
}

const __FlashStringHelper* AdvancedSignalController::who() {
  return F("signal generator");
}

const __FlashStringHelper* AdvancedSignalController::askAgain(
    SignalRules::SignalHazard hazard, SignalRules::GeneratorSetting setting) {
  if (hazard == SignalRules::SignalHazard::BOARD_DRIVES) {
    logWarn(TX("SigGen: Rev A drives %S, press again to drive"), settingName(setting));
    return F("Again: Rev A drives");
  }
  const bool isWrite = hazard == SignalRules::SignalHazard::WRITE_STROBE;
  logWarn(isWrite ? TX("SigGen: write strobe, press again to assert")
                  : TX("SigGen: data bus conflict, press again to drive"));
  return isWrite ? F("Again: write strobe") : F("Again: bus conflict");
}

Confirm AdvancedSignalController::confirmChoice(PendingChoice& pending, uint8_t item,
                                                SignalRules::GeneratorSetting setting,
                                                uint8_t option, ContentScreen& screen) const {
  const SignalRules::SignalHazard hazard = hazardOf(setting, option);
  if (hazard != SignalRules::SignalHazard::NONE && pending.waitsOn(item, option) &&
      !pressIsDeliberate()) {
    return Confirm::IGNORED;  // the stick that asked, still held: it does not answer
  }
  const bool answered = pending.answers(item, option, millis());
  pending.close();  // any press ends a pending question
  if (hazard == SignalRules::SignalHazard::NONE || answered) {
    return Confirm::CONFIRMED;
  }
  pending.arm(item, option, millis());
  notifyOnEveryPanel(screen, askAgain(hazard, setting), ConfirmWindow::WINDOW_MS);
  return Confirm::ASKED;
}

const __FlashStringHelper* AdvancedSignalController::choose(SignalRules::GeneratorSetting setting,
                                                            uint8_t to) {
  if (to >= SignalRules::optionCount(setting) || !available(setting)) {
    return nullptr;  // not an option of this setting, or not one to change now
  }
  if (setting == SignalRules::GeneratorSetting::TEST) {
    return _chooseTest(to == SignalRules::TEST_ASSERTED);
  }
  if (setting == SignalRules::GeneratorSetting::WALK_ALL) {
    _chooseWalkAll(to == SignalRules::WALK_ALL_ON);
    return nullptr;
  }
  // The option the setting is at, chosen again - the oscilloscope's pop-up
  // opens on it: it is set again, so that a walk starts over at its first
  // position and a step is counted from now. The log says so, not that the
  // setting changed (conventions 3.1: a setting is logged when it changes).
  const bool again = to == option(setting);
  if (setting == SignalRules::GeneratorSetting::ADDRESS) {
    _setAddressPattern((SignalRules::BusPattern)to, again);
  } else if (setting == SignalRules::GeneratorSetting::ADDRESS_STEP) {
    _setAddressCountDuration(to, again);
  } else if (setting == SignalRules::GeneratorSetting::DATA) {
    _setDataPattern((SignalRules::BusPattern)to, again);
  } else if (setting == SignalRules::GeneratorSetting::DATA_STEP) {
    _setDataCountDuration(to, again);
  } else {
    _setLineDrive(SignalRules::lineOf(setting), (SignalRules::LineDrive)to, again);
  }
  if (again) {
    logInfo(TX("SigGen: %S restarted, %S chosen again"), settingName(setting),
            optionName(setting, to));
  }
  return nullptr;
}

// Taking and giving back the bus comes with a notice, each once per
// power-up.
const __FlashStringHelper* AdvancedSignalController::_chooseTest(bool asserted) {
  if (asserted == _testSignalActive) {
    return nullptr;
  }
  // The Advanced menu does not open the generator on such a target; a screen
  // that offers TEST* anyway is refused here.
  if (asserted && busMustNotBeTaken(who())) {
    return busRefusedText();
  }
  // TEST* read LOW already, or did not go LOW: the bus is not taken, the row
  // still says HIGH, and the log says why.
  const __FlashStringHelper* refused = _setTestSignalActive(asserted);
  if (refused != nullptr) {
    return refused;
  }

  // The harness holds the bus here without refreshing DRAM
  // (docs/constraints.md, section 5). Say so the first time.
  if (_testSignalActive && !siggenRefreshNoticeShown) {
    siggenRefreshNoticeShown = true;
    logWarn(TX("SigGen: DRAM is not refreshed while TEST* is LOW"));
    return F("DRAM not refreshed");
  }
  // The bus is back with the Z80, and the Model I's memory is not what it
  // was. Say what to do about it the first time.
  if (!_testSignalActive && !siggenPowerCycleNoticeShown) {
    siggenPowerCycleNoticeShown = true;
    logWarn(TX("SigGen: %S"), Text::powerCycleNotice());
    return Text::powerCycleShort();
  }
  return nullptr;
}

// Walk all on, from whatever the settings were, or off.
void AdvancedSignalController::_chooseWalkAll(bool on) {
  if (on == isWalkingAll() || !_testSignalActive) {
    return;
  }
  // Every setting goes to Float: the walk sets everything, and stopping it
  // must not bring back a write strobe that was confirmed for something
  // else.
  _resetModes();
  if (on) {
    // The pins follow from the walk's first step, the lines' levels before
    // the bus (_applyWalkAllStep()).
    _walkAllStep = 0;
    _lastAddressUpdate = millis();
    _applyWalkAllStep();
    logInfo(TX("SigGen: walk all started, %u lines"),
            (unsigned int)BusWalk::walkAllLength(_revA()));
  } else {
    _configureSignalDirections();  // the buses float first, then the lines
    logInfo(TX("SigGen: walk all stopped, all lines float"));
  }
}

// A step of Walk all on the pins, in three stages (BusWalk.h): every line but
// the one this step asserts - a line that was asserted is let go before the
// bus changes -, then the bus, then the line this step asserts. Started from
// a read of the ROM, RD* goes HIGH before the data bus is driven.
void AdvancedSignalController::_applyWalkAllStep() {
  const bool revA = _revA();
  const BusWalk::WalkAllStep step = BusWalk::walkAll(_walkAllStep, revA);
  for (uint8_t i = 0; i < SignalRules::GENERATOR_LINE_COUNT; i++) {
    if (i != step.line) {
      siggenApplyLine(siggenControlLine((SignalRules::GeneratorLine)i),
                      BusWalk::walkAllDrive((SignalRules::GeneratorLine)i, _walkAllStep, revA));
    }
  }
  if (step.dataDriven) {
    Model1LowLevel::writeDataBus(step.data);
    Model1LowLevel::configWriteDataBus(0xFF);
  } else {
    ControlLines::floatDataBus();
  }
  _writeAddress(step.address);
  Model1LowLevel::configWriteAddressBus(0xFFFF);
  if (step.line != BusWalk::NO_LINE) {
    siggenApplyLine(
        siggenControlLine((SignalRules::GeneratorLine)step.line),
        BusWalk::walkAllDrive((SignalRules::GeneratorLine)step.line, _walkAllStep, revA));
  }
}

// A Rev A, by Board Rev or by what the last Bus Check saw: Walk all leaves
// RAS*, CAS* and MUX to such a board, which drives them under TEST*.
bool AdvancedSignalController::_revA() const {
  return Globals.getBoardRevision() == BoardRevision::REV_A ||
         HeldLines::revASeen(Globals.getHeldLines());
}

// Configuration setters
const __FlashStringHelper* AdvancedSignalController::_setTestSignalActive(bool active) {
  if (!active) {
    _releaseBus();
    StatusLed::off();
    logInfo(TX("SigGen: TEST* = HIGH, bus released, all lines float"));
    return nullptr;
  }

  // The two questions a BusScope asks (BusScope.h). TEST* LOW before the
  // harness drives it: something else holds the bus - another device, a
  // short to ground - and is not the harness's to fight or to pull up.
  if (Model1LowLevel::readTEST() == LOW) {
    releaseTestPin(false);  // the pull-up off; the pin stays an input
    reportBusRefused(who());
    return busRefusedText();
  }

  // Asserted once and kept, as the library asserts it: the latch LOW before
  // the pin is an output, so that it never drives HIGH on the way. Still
  // HIGH 5 us later, it is held there - a short to +5 V, a dead pin or
  // trace - and the Z80 has not been asked for its bus: it is let go again,
  // as the library lets it go, and nothing else is driven. The menu then
  // still offers TEST* and nothing else. Counted for the report first.
  countRawTakeover();
  assertTestPin();
  delayMicroseconds(5);
  if (Model1LowLevel::readTEST() != LOW) {
    releaseTestPin();
    reportTestStaysHigh(who());
    return F("TEST* stays HIGH");
  }

  // Start from a known state: every line floating.
  _resetModes();

  // Reset timing when activating
  _lastAddressUpdate = 0;
  _lastDataUpdate = 0;

  // The bus is taken first, then driven: the Model I's buffers switch off
  // with TEST*, so nothing is driven against them.
  _testSignalActive = true;
  _configureSignalDirections();
  StatusLed::working();  // the harness holds the bus, without DRAM refresh
  logInfo(TX("SigGen: TEST* = LOW, bus taken, all lines float"));
  return nullptr;
}

// Two blocks an address must not be in (docs/constraints.md, sections 14 and
// 24): 0x37E0-0x37FF while WR* is asserted, where the address alone issues a
// command to the Expansion Interface, and the keyboard's 0x3800-0x3BFF while
// RAS* is asserted and the data bus is driven, where the keyboard drives the
// data bus as well. Called before the pins are updated whenever WR*, RAS*,
// the data pattern or the address pattern changes; the counter applies the
// same rules per step. An address that floats is not on the bus: it is left
// as it is, and _setAddressPattern() guards it once a pattern drives it.
void AdvancedSignalController::_guardAddress() {
  if (!SignalRules::guardsAddress(_addressPattern)) {
    return;
  }
  const bool writeAsserted = _writeAsserted();
  const bool keyboardFights = _keyboardFights();
  const uint16_t before = currentAddressValue();
  if (BusWalk::isWalk(_addressPattern)) {
    // A walk goes on from the next position the rules allow.
    _currentAddressValue = BusWalk::allowedAddressPosition(
        _addressPattern, (uint8_t)_currentAddressValue, writeAsserted, keyboardFights);
  } else {
    _currentAddressValue =
        SignalRules::addressForDrive(_currentAddressValue, writeAsserted, keyboardFights);
  }
  if (currentAddressValue() != before) {
    logWarn(TX("SigGen: address moved from %04X to %04X"), before, currentAddressValue());
  }
}

// The two conditions of the address rules: WR* asserted, and the keyboard
// selected and driving against a driven data bus.
bool AdvancedSignalController::_writeAsserted() const {
  return lineDrive(SignalRules::GeneratorLine::WR) == SignalRules::LineDrive::DRIVEN_LOW;
}

bool AdvancedSignalController::_keyboardFights() const {
  return SignalRules::keyboardWouldFight(lineDrive(SignalRules::GeneratorLine::RAS), _dataPattern);
}

// Puts an address on the bus by a way on which no address that is on the
// pins for a moment - the library writes the low byte first - is one the
// rules keep off it (SignalRules::addressPath).
void AdvancedSignalController::_writeAddress(uint16_t address) {
  uint16_t path[3];
  const uint8_t steps = SignalRules::addressPath(Model1LowLevel::readAddressBus(), address,
                                                 _writeAsserted(), _keyboardFights(), path);
  for (uint8_t i = 0; i < steps; i++) {
    Model1LowLevel::writeAddressBus(path[i]);
  }
}

// Every line back to floating in the model, and Walk all off.
void AdvancedSignalController::_resetModes() {
  _walkAllStep = WALK_ALL_OFF_STEP;
  for (uint8_t i = 0; i < SignalRules::GENERATOR_LINE_COUNT; i++) {
    _lineDrive[i] = SignalRules::LineDrive::FLOATING;
  }
  _addressPattern = SignalRules::BusPattern::FLOATING;
  _dataPattern = SignalRules::BusPattern::FLOATING;
}

// Stop driving everything, then hand the bus back to the Z80. In that order:
// once TEST* is released the Model I's buffers drive the bus again. TEST* is
// released as the library releases it: an input, then its pull-up on - never
// driven HIGH.
void AdvancedSignalController::_releaseBus() {
  _resetModes();
  _lastAddressUpdate = 0;
  _lastDataUpdate = 0;

  _testSignalActive = false;
  _configureSignalDirections();
  releaseTestPin();
}

void AdvancedSignalController::_setAddressPattern(SignalRules::BusPattern pattern, bool again) {
  const uint16_t shown = currentAddressValue();  // under the pattern before
  _addressPattern = pattern;
  // A new pattern stays on its first value for a whole step. (Not 0: loop()
  // takes that for a step that is due.)
  _lastAddressUpdate = millis();
  if (SignalRules::isStaticPattern(pattern)) {
    // A static pattern: have its value in place before the pins drive it.
    _currentAddressValue = SignalRules::staticPatternValue(pattern);
  } else if (BusWalk::isWalk(pattern)) {
    _currentAddressValue = 0;  // the walk's first position
  } else {
    _currentAddressValue = shown;  // a count goes on from where the bus is
  }
  _guardAddress();
  // The pattern decides the bus direction (floating or driven), so the pins
  // have to follow every change of it.
  _configureSignalDirections();
  if (!again) {
    logInfo(TX("SigGen: Address = %S"), valueName(SignalRules::GeneratorSetting::ADDRESS));
  }
}

void AdvancedSignalController::_setAddressCountDuration(uint8_t index, bool again) {
  _addressCountDuration = index;
  _lastAddressUpdate = millis();  // the new step is counted from now
  if (!again) {
    logInfo(TX("SigGen: Addr Step = %S"), siggenDurationString(_addressCountDuration));
  }
}

void AdvancedSignalController::_setDataPattern(SignalRules::BusPattern pattern, bool again) {
  const uint8_t shown = currentDataValue();
  _dataPattern = pattern;
  _lastDataUpdate = millis();
  if (SignalRules::isStaticPattern(pattern)) {
    _currentDataValue = (uint8_t)SignalRules::staticPatternValue(pattern);
  } else if (BusWalk::isWalk(pattern)) {
    _currentDataValue = 0;
  } else {
    _currentDataValue = shown;
  }
  _guardAddress();
  _configureSignalDirections();
  if (!again) {
    logInfo(TX("SigGen: Data = %S"), valueName(SignalRules::GeneratorSetting::DATA));
  }
}

void AdvancedSignalController::_setDataCountDuration(uint8_t index, bool again) {
  _dataCountDuration = index;
  _lastDataUpdate = millis();
  if (!again) {
    logInfo(TX("SigGen: Data Step = %S"), siggenDurationString(_dataCountDuration));
  }
}

void AdvancedSignalController::_setLineDrive(SignalRules::GeneratorLine line,
                                             SignalRules::LineDrive drive, bool again) {
  _lineDrive[(uint8_t)line] = drive;
  if (line == SignalRules::GeneratorLine::WR || line == SignalRules::GeneratorLine::RAS) {
    _guardAddress();
  }
  _configureSignalDirections();
  _applySignalsToModel1();
  // Logged once the pin is there, in the words the menu row shows. A line
  // that needs the bus is only driven while TEST* is LOW; the menu does not
  // offer it otherwise.
  if (!again) {
    logInfo(TX("SigGen: %S = %S"), lineName(line), siggenDriveString(drive));
  }
}

// The names of the settings and their options, as the rows and the log
// show them.
const __FlashStringHelper* AdvancedSignalController::settingName(
    SignalRules::GeneratorSetting setting) {
  if (setting == SignalRules::GeneratorSetting::TEST) {
    return ControlLines::name(ControlLine::TEST);
  }
  if (setting == SignalRules::GeneratorSetting::WALK_ALL) {
    return F("Walk all");
  }
  if (setting == SignalRules::GeneratorSetting::ADDRESS) {
    return F("Addr");
  }
  if (setting == SignalRules::GeneratorSetting::ADDRESS_STEP) {
    return F("Addr Step");
  }
  if (setting == SignalRules::GeneratorSetting::DATA) {
    return F("Data");
  }
  if (setting == SignalRules::GeneratorSetting::DATA_STEP) {
    return F("Data Step");
  }
  return lineName(SignalRules::lineOf(setting));
}

const __FlashStringHelper* AdvancedSignalController::optionName(
    SignalRules::GeneratorSetting setting, uint8_t index) {
  if (setting == SignalRules::GeneratorSetting::TEST) {
    // LOW: the harness holds the Model I's bus.
    return index == SignalRules::TEST_ASSERTED ? F("LOW") : F("HIGH");
  }
  if (setting == SignalRules::GeneratorSetting::WALK_ALL) {
    return Text::onOff(index == SignalRules::WALK_ALL_ON);
  }
  if (setting == SignalRules::GeneratorSetting::ADDRESS ||
      setting == SignalRules::GeneratorSetting::DATA) {
    return siggenPatternString((SignalRules::BusPattern)index,
                               setting == SignalRules::GeneratorSetting::ADDRESS);
  }
  if (SignalRules::isStepSetting(setting)) {
    return siggenDurationString(index);
  }
  return siggenDriveString((SignalRules::LineDrive)index);
}

const __FlashStringHelper* AdvancedSignalController::valueName(
    SignalRules::GeneratorSetting setting) const {
  return optionName(setting, option(setting));
}

const __FlashStringHelper* AdvancedSignalController::lineName(SignalRules::GeneratorLine line) {
  return ControlLines::name(siggenControlLine(line));
}

// A walk keeps its position, and the value is computed from it (BusWalk.h).
uint16_t AdvancedSignalController::currentAddressValue() const {
  if (BusWalk::isWalk(_addressPattern)) {
    return BusWalk::value(_addressPattern, BusWalk::ADDRESS_BITS, (uint8_t)_currentAddressValue);
  }
  return _currentAddressValue;
}

uint8_t AdvancedSignalController::currentDataValue() const {
  if (BusWalk::isWalk(_dataPattern)) {
    return (uint8_t)BusWalk::value(_dataPattern, BusWalk::DATA_BITS, _currentDataValue);
  }
  return _currentDataValue;
}

void AdvancedSignalController::_applySignalsToModel1() {
  // Between mode changes only the bus values move (a count or a walk); the control
  // lines are placed by _configureSignalDirections(). A bus that is not
  // driven is not written either: on an input pin a write would switch
  // pull-ups on.
  if (_testSignalActive && _addressPattern != SignalRules::BusPattern::FLOATING) {
    _writeAddress(currentAddressValue());
  }
  if (_testSignalActive && _dataPattern != SignalRules::BusPattern::FLOATING) {
    Model1LowLevel::writeDataBus(currentDataValue());
  }
}

void AdvancedSignalController::_configureSignalDirections() {
  // The bus lines may only be driven while TEST* is asserted; without it the
  // Z80 owns them. WAIT* and INT* are requests to the Z80 and work either way.
  const bool ownsBus = _testSignalActive;

  // Walk all decides every pin itself. (Releasing TEST* ends it first.)
  if (ownsBus && isWalkingAll()) {
    _applyWalkAllStep();
    return;
  }

  // Address and data bus. Floating: direction first, then clear the latch so
  // no pull-up stays on. Driven: value first, then direction.
  if (!ownsBus || _addressPattern == SignalRules::BusPattern::FLOATING) {
    ControlLines::floatAddressBus();
  } else {
    _writeAddress(currentAddressValue());
    Model1LowLevel::configWriteAddressBus(0xFFFF);
  }

  if (!ownsBus || _dataPattern == SignalRules::BusPattern::FLOATING) {
    ControlLines::floatDataBus();
  } else {
    Model1LowLevel::writeDataBus(currentDataValue());
    Model1LowLevel::configWriteDataBus(0xFF);
  }

  // Control lines, in GeneratorLine order. WAIT* and INT* are the two that
  // may be driven without the bus.
  for (uint8_t i = 0; i < SignalRules::GENERATOR_LINE_COUNT; i++) {
    const SignalRules::GeneratorLine line = (SignalRules::GeneratorLine)i;
    const bool mayDrive = ownsBus || line == SignalRules::GeneratorLine::WAIT ||
                          line == SignalRules::GeneratorLine::INT;
    siggenApplyLine(siggenControlLine(line),
                    mayDrive ? _lineDrive[i] : SignalRules::LineDrive::FLOATING);
  }
}
