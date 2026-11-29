#include "./AdvancedSignalController.h"

#include <Arduino.h>
#include <Model1LowLevel.h>

#include "../../BusScope.h"
#include "../../ControlLines.h"
#include "../../CountOf.h"
#include "../../StatusLed.h"
#include "../../globals.h"

using SignalRules::BusPattern;
using SignalRules::LineDrive;

// Global instance
AdvancedSignalController AdvancedSignals;

namespace {

// The pin behind each line of the generator, in GeneratorLine order.
const ControlLine SIGGEN_CONTROL_LINES[] PROGMEM = {
    ControlLine::RAS, ControlLine::CAS, ControlLine::MUX,  ControlLine::RD, ControlLine::WR,
    ControlLine::IN,  ControlLine::OUT, ControlLine::WAIT, ControlLine::INT};
static_assert(countOf(SIGGEN_CONTROL_LINES) == GENERATOR_LINE_COUNT,
              "one pin for each line of the generator");

ControlLine siggenControlLine(GeneratorLine line) {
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
void siggenApplyLine(ControlLine line, LineDrive drive) {
  const bool shared = line == ControlLine::INT || line == ControlLine::WAIT;
  switch (SignalRules::pinSettingOf(drive, shared)) {
    case SignalRules::PinSetting::INPUT_PLAIN:
      ControlLines::config(line, INPUT);
      ControlLines::write(line, LOW);
      break;
    case SignalRules::PinSetting::INPUT_PULLED_UP:
      ControlLines::config(line, INPUT);
      ControlLines::write(line, HIGH);
      break;
    case SignalRules::PinSetting::OUTPUT_LOW:
      ControlLines::write(line, LOW);
      ControlLines::config(line, OUTPUT);
      break;
    case SignalRules::PinSetting::OUTPUT_HIGH:
      ControlLines::write(line, HIGH);
      ControlLines::config(line, OUTPUT);
      break;
  }
}

// A bus setting as the menu and the log show it. The address bus is 16 bits
// wide and the data bus 8, and the fixed patterns are shown at that width.
const __FlashStringHelper* siggenPatternString(BusPattern pattern, bool sixteenBit) {
  switch (pattern) {
    case BusPattern::X00:
      return sixteenBit ? F("0x0000") : F("0x00");
    case BusPattern::X55:
      return sixteenBit ? F("0x5555") : F("0x55");
    case BusPattern::XAA:
      return sixteenBit ? F("0xAAAA") : F("0xAA");
    case BusPattern::XFF:
      return sixteenBit ? F("0xFFFF") : F("0xFF");
    case BusPattern::COUNT_UP:
      return F("Count");
    default:
      return F("Float");
  }
}

// A line setting as the menu and the log show it: the electrical state of
// the pin. Whether LOW is the line's active level is in its name ("RD*").
const __FlashStringHelper* siggenDriveString(LineDrive drive) {
  switch (drive) {
    case LineDrive::DRIVEN_LOW:
      return F("LOW");
    case LineDrive::DRIVEN_HIGH:
      return F("HIGH");
    default:
      return F("Float");
  }
}

// By count period (SignalRules::countPeriodMs). A table, not a switch: a
// switch that only returns addresses becomes a table of its own, in RAM
// (Texts.cpp).
const char COUNT_PERIOD_NAMES[SignalRules::COUNT_PERIOD_COUNT][4] PROGMEM = {
    "1s", "5s", "10s", "30s", "60s",
};

// The count period of a bus, "Off" unless the bus counts.
const __FlashStringHelper* siggenDurationString(BusPattern pattern, uint8_t index) {
  if (pattern != BusPattern::COUNT_UP) {
    return F("Off");
  }
  const uint8_t row = index < SignalRules::COUNT_PERIOD_COUNT ? index : 0;
  return (const __FlashStringHelper*)COUNT_PERIOD_NAMES[row];
}

}  // namespace

AdvancedSignalController::AdvancedSignalController() {
  _isActive = false;
  _testSignalActive = false;
  _addressCountDuration = 0;  // 1 s
  _dataCountDuration = 0;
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

    // Bring the pins in line with the model, which says: nothing driven.
    // Model1.end() leaves WAIT* and INT* as outputs driving HIGH; they are
    // shared lines and float here until the operator sets them.
    _configureSignalDirections();

    // Reset timing when starting
    _lastAddressUpdate = 0;
    _lastDataUpdate = 0;

    Globals.logger.infoF(F("SigGen: started, the harness drives the pins itself"));
  }
}

void AdvancedSignalController::end() {
  if (_isActive) {
    _isActive = false;

    // Let go of every pin before the library takes them back. The library
    // only undoes pin directions it set itself, so an address or data bus
    // that this controller switched to output would stay driven - against
    // the Z80, as soon as TEST* is released.
    _releaseBus();
    _currentAddressValue = 0;
    _currentDataValue = 0;

    // Restart Model1 to allow it to control signals again (never begin(2):
    // see exitLowLevelMode()).
    exitLowLevelMode();
    StatusLed::off();  // the bus is the Z80's again

    Globals.logger.infoF(F("SigGen: stopped, all lines released to the library"));
  }
}

void AdvancedSignalController::loop() {
  // Only process if controller is active and test signal is active
  if (!_isActive || !_testSignalActive) {
    return;
  }

  unsigned long currentTime = millis();
  bool updateNeeded = false;

  // Address bus. A floating bus keeps its value and is not driven; the pins
  // are placed by _configureSignalDirections().
  if (_addressPattern == BusPattern::COUNT_UP) {
    if (currentTime - _lastAddressUpdate >= SignalRules::countPeriodMs(_addressCountDuration)) {
      // The counter steps over 0x37E0-0x37FF while WR* is asserted, and over
      // the keyboard's 0x3800-0x3BFF while the keyboard would drive against
      // the data bus.
      const bool writeAsserted = lineDrive(GeneratorLine::WR) == LineDrive::DRIVEN_LOW;
      const bool keyboardFights =
          SignalRules::keyboardWouldFight(lineDrive(GeneratorLine::RAS), _dataPattern);
      const uint16_t next =
          SignalRules::nextCountAddress(_currentAddressValue, writeAsserted, keyboardFights);
      if (next != (uint16_t)(_currentAddressValue + 1)) {
        Globals.logger.warnF(F("SigGen: address count skipped to %04X"), next);
      }
      _currentAddressValue = next;
      _lastAddressUpdate = currentTime;
      updateNeeded = true;
    }
  } else if (_addressPattern != BusPattern::FLOATING) {
    // Static address pattern
    const uint16_t newAddressValue = SignalRules::staticPatternValue(_addressPattern);
    if (_currentAddressValue != newAddressValue) {
      _currentAddressValue = newAddressValue;
      updateNeeded = true;
    }
  }

  // Data bus, the same way. Its counter wraps from 0xFF to 0x00.
  if (_dataPattern == BusPattern::COUNT_UP) {
    if (currentTime - _lastDataUpdate >= SignalRules::countPeriodMs(_dataCountDuration)) {
      _currentDataValue = (uint8_t)(_currentDataValue + 1);
      _lastDataUpdate = currentTime;
      updateNeeded = true;
    }
  } else if (_dataPattern != BusPattern::FLOATING) {
    // Static data pattern
    const uint8_t newDataValue = (uint8_t)SignalRules::staticPatternValue(_dataPattern);
    if (_currentDataValue != newDataValue) {
      _currentDataValue = newDataValue;
      updateNeeded = true;
    }
  }

  // Apply all signal states to Model1 if any changes occurred
  if (updateNeeded || _lastAddressUpdate == 0) {  // Also apply on first run
    _applySignalsToModel1();
  }
}

// Configuration getters
bool AdvancedSignalController::isTestSignalActive() const {
  return _testSignalActive;
}

BusPattern AdvancedSignalController::addressPattern() const {
  return _addressPattern;
}

BusPattern AdvancedSignalController::dataPattern() const {
  return _dataPattern;
}

LineDrive AdvancedSignalController::lineDrive(GeneratorLine line) const {
  return _lineDrive[(uint8_t)line];
}

// Configuration setters
void AdvancedSignalController::setTestSignalActive(bool active) {
  if (!active) {
    _releaseBus();
    StatusLed::off();
    Globals.logger.infoF(F("SigGen: TEST* = HIGH, bus released, all lines float"));
    return;
  }

  // TEST* has to go LOW before anything is driven: a pin that stays HIGH has
  // not asked the Z80 for its bus (BusScope.h). The menu then still offers
  // TEST* and nothing else.
  if (!testPinGoesLow()) {
    reportTestStaysHigh(F("signal generator"));
    return;
  }

  // Start from a known state: every line floating.
  _resetModes();

  // Reset timing when activating
  _lastAddressUpdate = 0;
  _lastDataUpdate = 0;

  // Take the bus first, then start driving: the Model I's buffers switch off
  // with TEST*, so nothing is driven against them.
  _testSignalActive = true;
  Model1LowLevel::writeTEST(LOW);
  _configureSignalDirections();
  StatusLed::working();  // the harness holds the bus, without DRAM refresh
  Globals.logger.infoF(F("SigGen: TEST* = LOW, bus taken, all lines float"));
}

SignalRules::SignalHazard AdvancedSignalController::hazardOfNextDataPress() const {
  return SignalRules::dataPressHazard(_dataPattern, lineDrive(GeneratorLine::RD),
                                      lineDrive(GeneratorLine::IN));
}

SignalRules::SignalHazard AdvancedSignalController::hazardOfNextPress(GeneratorLine line) const {
  switch (line) {
    case GeneratorLine::RD:
    case GeneratorLine::IN:
      return SignalRules::readStrobePressHazard(lineDrive(line), _dataPattern);
    case GeneratorLine::WR:
    case GeneratorLine::OUT:
      return SignalRules::writeStrobePressHazard(lineDrive(line));
    default:
      return SignalRules::SignalHazard::None;
  }
}

// Two blocks an address must not be in (docs/constraints.md, sections 14 and
// 24): 0x37E0-0x37FF while WR* is asserted, where the address alone issues a
// command to the Expansion Interface, and the keyboard's 0x3800-0x3BFF while
// RAS* is asserted and the data bus is driven, where the keyboard drives the
// data bus as well. Called before the pins are updated whenever WR*, RAS*,
// the data pattern or the address pattern changes; the counter applies the
// same rules per step.
void AdvancedSignalController::_guardAddress() {
  const bool writeAsserted = lineDrive(GeneratorLine::WR) == LineDrive::DRIVEN_LOW;
  const bool keyboardFights =
      SignalRules::keyboardWouldFight(lineDrive(GeneratorLine::RAS), _dataPattern);
  const uint16_t safe =
      SignalRules::addressForDrive(_currentAddressValue, writeAsserted, keyboardFights);
  if (safe != _currentAddressValue) {
    Globals.logger.warnF(F("SigGen: address moved from %04X to %04X"), _currentAddressValue, safe);
    _currentAddressValue = safe;
  }
}

// Every line back to floating in the model.
void AdvancedSignalController::_resetModes() {
  for (uint8_t i = 0; i < GENERATOR_LINE_COUNT; i++) {
    _lineDrive[i] = LineDrive::FLOATING;
  }
  _addressPattern = BusPattern::FLOATING;
  _dataPattern = BusPattern::FLOATING;
}

// Stop driving everything, then hand the bus back to the Z80. In that order:
// once TEST* is released the Model I's buffers drive the bus again.
void AdvancedSignalController::_releaseBus() {
  _resetModes();
  _lastAddressUpdate = 0;
  _lastDataUpdate = 0;

  _testSignalActive = false;
  _configureSignalDirections();
  Model1LowLevel::writeTEST(HIGH);
}

void AdvancedSignalController::setAddressPattern(BusPattern pattern) {
  _addressPattern = pattern;
  if (SignalRules::isStaticPattern(pattern)) {
    // A static pattern: have its value in place before the pins drive it.
    _currentAddressValue = SignalRules::staticPatternValue(pattern);
  }
  _guardAddress();
  // The pattern decides the bus direction (floating or driven), so the pins
  // have to follow every change of it.
  _configureSignalDirections();
  Globals.logger.infoF(F("SigGen: Address = %S"), getAddressPatternString());
}

void AdvancedSignalController::setAddressCountDuration(uint8_t index) {
  _addressCountDuration = index;
  Globals.logger.infoF(F("SigGen: Addr Step = %S"),
                       siggenDurationString(BusPattern::COUNT_UP, _addressCountDuration));
}

void AdvancedSignalController::setDataPattern(BusPattern pattern) {
  _dataPattern = pattern;
  if (SignalRules::isStaticPattern(pattern)) {
    _currentDataValue = (uint8_t)SignalRules::staticPatternValue(pattern);
  }
  _guardAddress();
  _configureSignalDirections();
  Globals.logger.infoF(F("SigGen: Data = %S"), getDataPatternString());
}

void AdvancedSignalController::setDataCountDuration(uint8_t index) {
  _dataCountDuration = index;
  Globals.logger.infoF(F("SigGen: Data Step = %S"),
                       siggenDurationString(BusPattern::COUNT_UP, _dataCountDuration));
}

void AdvancedSignalController::setLineDrive(GeneratorLine line, LineDrive drive) {
  _lineDrive[(uint8_t)line] = drive;
  if (line == GeneratorLine::WR || line == GeneratorLine::RAS) {
    _guardAddress();
  }
  _configureSignalDirections();
  _applySignalsToModel1();
  // Logged once the pin is there, in the words the menu row shows. A line
  // that needs the bus is only driven while TEST* is LOW; the menu does not
  // offer it otherwise.
  Globals.logger.infoF(F("SigGen: %S = %S"), lineName(line), getLineDriveString(line));
}

// A press on a menu row.
void AdvancedSignalController::toggleTestSignal() {
  setTestSignalActive(!_testSignalActive);
}

void AdvancedSignalController::toggleAddressPattern() {
  setAddressPattern(SignalRules::nextBusPattern(_addressPattern));
}

void AdvancedSignalController::toggleAddressCountDuration() {
  setAddressCountDuration(SignalRules::nextCountPeriod(_addressCountDuration));
}

void AdvancedSignalController::toggleDataPattern() {
  setDataPattern(SignalRules::nextBusPattern(_dataPattern));
}

void AdvancedSignalController::toggleDataCountDuration() {
  setDataCountDuration(SignalRules::nextCountPeriod(_dataCountDuration));
}

void AdvancedSignalController::toggleLineDrive(GeneratorLine line) {
  setLineDrive(line, SignalRules::nextLineDrive(lineDrive(line)));
}

// The value shown beside a menu row.
const __FlashStringHelper* AdvancedSignalController::getAddressPatternString() const {
  return siggenPatternString(_addressPattern, true);
}

const __FlashStringHelper* AdvancedSignalController::getAddressCountDurationString() const {
  return siggenDurationString(_addressPattern, _addressCountDuration);
}

const __FlashStringHelper* AdvancedSignalController::getDataPatternString() const {
  return siggenPatternString(_dataPattern, false);
}

const __FlashStringHelper* AdvancedSignalController::getDataCountDurationString() const {
  return siggenDurationString(_dataPattern, _dataCountDuration);
}

const __FlashStringHelper* AdvancedSignalController::getLineDriveString(GeneratorLine line) const {
  return siggenDriveString(lineDrive(line));
}

const __FlashStringHelper* AdvancedSignalController::lineName(GeneratorLine line) {
  return ControlLines::name(siggenControlLine(line));
}

uint16_t AdvancedSignalController::currentAddressValue() const {
  return _currentAddressValue;
}

uint8_t AdvancedSignalController::currentDataValue() const {
  return _currentDataValue;
}

void AdvancedSignalController::_applySignalsToModel1() {
  // Between mode changes only the bus values move (Count mode); the control
  // lines are placed by _configureSignalDirections(). A bus that is not
  // driven is not written either: on an input pin a write would switch
  // pull-ups on.
  if (_testSignalActive && _addressPattern != BusPattern::FLOATING) {
    Model1LowLevel::writeAddressBus(_currentAddressValue);
  }
  if (_testSignalActive && _dataPattern != BusPattern::FLOATING) {
    Model1LowLevel::writeDataBus(_currentDataValue);
  }
}

void AdvancedSignalController::_configureSignalDirections() {
  // The bus lines may only be driven while TEST* is asserted; without it the
  // Z80 owns them. WAIT* and INT* are requests to the Z80 and work either way.
  const bool ownsBus = _testSignalActive;

  // Address and data bus. Floating: direction first, then clear the latch so
  // no pull-up stays on. Driven: value first, then direction.
  if (!ownsBus || _addressPattern == BusPattern::FLOATING) {
    Model1LowLevel::configWriteAddressBus(0x0000);
    Model1LowLevel::writeAddressBus(0x0000);
  } else {
    Model1LowLevel::writeAddressBus(_currentAddressValue);
    Model1LowLevel::configWriteAddressBus(0xFFFF);
  }

  if (!ownsBus || _dataPattern == BusPattern::FLOATING) {
    Model1LowLevel::configWriteDataBus(0x00);
    Model1LowLevel::writeDataBus(0x00);
  } else {
    Model1LowLevel::writeDataBus(_currentDataValue);
    Model1LowLevel::configWriteDataBus(0xFF);
  }

  // Control lines, in GeneratorLine order. WAIT* and INT* are the two that
  // may be driven without the bus.
  for (uint8_t i = 0; i < GENERATOR_LINE_COUNT; i++) {
    const GeneratorLine line = (GeneratorLine)i;
    const bool mayDrive = ownsBus || line == GeneratorLine::WAIT || line == GeneratorLine::INT;
    siggenApplyLine(siggenControlLine(line), mayDrive ? _lineDrive[i] : LineDrive::FLOATING);
  }
}
