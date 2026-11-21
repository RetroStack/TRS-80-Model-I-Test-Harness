#include "./AdvancedSignalController.h"

#include <Arduino.h>
#include <Model1LowLevel.h>

#include "../../BusScope.h"
#include "../../globals.h"

using SignalRules::BusPattern;
using SignalRules::LineDrive;

// Global instance
AdvancedSignalController AdvancedSignals;

namespace {

// Put one control line into the state its mode asks for, without a glitch.
//   0: input, pull-up off (floating)   1: output LOW   2: output HIGH
//
// The order of the two register writes is the point. A pin that becomes an
// output gets its level first and its direction second, so it never drives
// the level left in the latch by whoever used it last. A pin that becomes an
// input gets its direction first and its latch cleared second, so it stops
// driving before anything changes and its pull-up ends up off. Most of these
// lines are active-low strobes: a LOW that nobody asked for is a memory or
// port access on the Model I.
inline void siggenApplyLine(uint8_t mode, void (*config)(uint8_t), void (*write)(uint8_t)) {
  if (mode == 0) {
    config(INPUT);
    write(LOW);
  } else {
    write(mode == 2 ? HIGH : LOW);
    config(OUTPUT);
  }
}

}  // namespace

AdvancedSignalController::AdvancedSignalController() {
  // Initialize state variables
  _isActive = false;
  _testSignalActive = false;
  _addressMode = 0;           // Default to 0x00
  _addressCountDuration = 0;  // Default to 1s
  _dataMode = 0;              // Default to 0x00
  _dataCountDuration = 0;     // Default to 1s

  // Initialize individual signal modes - default to floating (0) when test signal is active
  _rasSignalMode = 0;  // 0=floating, 1=off/low, 2=on/high
  _casSignalMode = 0;
  _muxSignalMode = 0;
  _readSignalMode = 0;
  _writeSignalMode = 0;
  _inSignalMode = 0;
  _outSignalMode = 0;
  _waitSignalMode = 0;
  _interruptSignalMode = 0;

  // Initialize timing variables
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

    Globals.logger.infoF(F("AdvancedSignalController started"));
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

    Globals.logger.infoF(F("AdvancedSignalController stopped"));
  }
}

void AdvancedSignalController::loop() {
  // Only process if controller is active and test signal is active
  if (!_isActive || !_testSignalActive) {
    return;
  }

  unsigned long currentTime = millis();
  bool updateNeeded = false;

  // Address bus: mode 0 = floating, do not drive or update value
  if (_addressMode == 0) {
    // Set to floating, do not update value
    // (Handled in _applySignalsToModel1)
  } else if (_addressMode == 5) {  // Count mode
    unsigned long addressInterval = _getDurationMs(_addressCountDuration);
    if (currentTime - _lastAddressUpdate >= addressInterval) {
      // While WR* is asserted the counter steps over 0x37E0-0x37FF.
      const bool writeAsserted = _writeSignalMode == 1;
      const uint16_t next = SignalRules::nextCountAddress(_currentAddressValue, writeAsserted);
      if (next != (uint16_t)(_currentAddressValue + 1)) {
        Globals.logger.warnF(F("Signal Generator: address count skipped 37E0-37FF, WR* is low"));
      }
      _currentAddressValue = next;
      _lastAddressUpdate = currentTime;
      updateNeeded = true;
    }
  } else {
    // Static address pattern
    uint16_t newAddressValue = _getPatternValue16Bit(_addressMode, 0);
    if (_currentAddressValue != newAddressValue) {
      _currentAddressValue = newAddressValue;
      updateNeeded = true;
    }
  }

  // Data bus: mode 0 = floating, do not drive or update value
  if (_dataMode == 0) {
    // Set to floating, do not update value
    // (Handled in _applySignalsToModel1)
  } else if (_dataMode == 5) {  // Count mode
    unsigned long dataInterval = _getDurationMs(_dataCountDuration);
    if (currentTime - _lastDataUpdate >= dataInterval) {
      _currentDataValue = _getPatternValue8Bit(_dataMode, _currentDataValue);
      _lastDataUpdate = currentTime;
      updateNeeded = true;
    }
  } else {
    // Static data pattern
    uint8_t newDataValue = _getPatternValue8Bit(_dataMode, 0);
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

uint8_t AdvancedSignalController::getAddressMode() const {
  return _addressMode;
}

uint8_t AdvancedSignalController::getDataMode() const {
  return _dataMode;
}

// Configuration setters
void AdvancedSignalController::setTestSignalActive(bool active) {
  if (!active) {
    _releaseBus();
    Globals.logger.infoF(F("Test signal deactivated - only Wait and Interrupt signals available"));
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
  Globals.logger.infoF(F("Test signal activated - hardware controls enabled"));
}

SignalRules::SignalHazard AdvancedSignalController::hazardOfNextPress(SignalLine line) const {
  switch (line) {
    case SignalLine::Data:
      return SignalRules::dataPressHazard((BusPattern)_dataMode, (LineDrive)_readSignalMode,
                                          (LineDrive)_inSignalMode);
    case SignalLine::Read:
      return SignalRules::readStrobePressHazard((LineDrive)_readSignalMode,
                                                (BusPattern)_dataMode);
    case SignalLine::In:
      return SignalRules::readStrobePressHazard((LineDrive)_inSignalMode, (BusPattern)_dataMode);
    case SignalLine::Write:
      return SignalRules::writeStrobePressHazard((LineDrive)_writeSignalMode);
    case SignalLine::Out:
      return SignalRules::writeStrobePressHazard((LineDrive)_outSignalMode);
  }
  return SignalRules::SignalHazard::None;
}

// docs/constraints.md, section 14: 0x37E0-0x37FF must never be on the address
// bus while WR* is asserted. Called before the pins are updated whenever WR*
// or the address pattern changes; the counter applies the same rule per step.
void AdvancedSignalController::_guardAddressForWrite() {
  if (_writeSignalMode != 1) {
    return;
  }
  const uint16_t safe = SignalRules::addressForWrite(_currentAddressValue);
  if (safe != _currentAddressValue) {
    _currentAddressValue = safe;
    Globals.logger.warnF(F("Signal Generator: address moved past 37E0-37FF, WR* is low"));
  }
}

// Every line back to floating in the model.
void AdvancedSignalController::_resetModes() {
  _rasSignalMode = 0;
  _casSignalMode = 0;
  _muxSignalMode = 0;
  _readSignalMode = 0;
  _writeSignalMode = 0;
  _inSignalMode = 0;
  _outSignalMode = 0;
  _waitSignalMode = 0;
  _interruptSignalMode = 0;

  _addressMode = 0;
  _dataMode = 0;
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

void AdvancedSignalController::setAddressMode(uint8_t mode) {
  _addressMode = mode;
  if (mode >= 1 && mode <= 4) {
    // A static pattern: have its value in place before the pins drive it.
    _currentAddressValue = _getPatternValue16Bit(mode, 0);
  }
  _guardAddressForWrite();
  // The pattern decides the bus direction (0 = floating), so the pins have
  // to follow every change of it.
  _configureSignalDirections();
  Globals.logger.infoF(F("Address mode set to %d"), _addressMode);
}

void AdvancedSignalController::setAddressCountDuration(uint8_t duration) {
  _addressCountDuration = duration;
  Globals.logger.infoF(F("Address count duration set to %d"), _addressCountDuration);
}

void AdvancedSignalController::setDataMode(uint8_t mode) {
  _dataMode = mode;
  if (mode >= 1 && mode <= 4) {
    _currentDataValue = _getPatternValue8Bit(mode, 0);
  }
  _configureSignalDirections();
  Globals.logger.infoF(F("Data mode set to %d"), _dataMode);
}

void AdvancedSignalController::setDataCountDuration(uint8_t duration) {
  _dataCountDuration = duration;
  Globals.logger.infoF(F("Data count duration set to %d"), _dataCountDuration);
}

void AdvancedSignalController::setRasSignalMode(uint8_t mode) {
  _rasSignalMode = mode;
  if (mode == 0) {
    Globals.logger.infoF(F("RAS Signal mode: floating"));
  } else if (mode == 1) {
    Globals.logger.infoF(F("RAS Signal mode: off"));
  } else {
    Globals.logger.infoF(F("RAS Signal mode: on"));
  }
  _configureSignalDirections();
  _applySignalsToModel1();
}

void AdvancedSignalController::setCasSignalMode(uint8_t mode) {
  _casSignalMode = mode;
  if (mode == 0) {
    Globals.logger.infoF(F("CAS Signal mode: floating"));
  } else if (mode == 1) {
    Globals.logger.infoF(F("CAS Signal mode: off"));
  } else {
    Globals.logger.infoF(F("CAS Signal mode: on"));
  }
  _configureSignalDirections();
  _applySignalsToModel1();
}

void AdvancedSignalController::setMuxSignalMode(uint8_t mode) {
  _muxSignalMode = mode;
  if (mode == 0) {
    Globals.logger.infoF(F("MUX Signal mode: floating"));
  } else if (mode == 1) {
    Globals.logger.infoF(F("MUX Signal mode: off"));
  } else {
    Globals.logger.infoF(F("MUX Signal mode: on"));
  }
  _configureSignalDirections();
  _applySignalsToModel1();
}

void AdvancedSignalController::setReadSignalMode(uint8_t mode) {
  _readSignalMode = mode;
  if (mode == 0) {
    Globals.logger.infoF(F("Read Signal mode: floating"));
  } else if (mode == 1) {
    Globals.logger.infoF(F("Read Signal mode: off"));
  } else {
    Globals.logger.infoF(F("Read Signal mode: on"));
  }
  _configureSignalDirections();
  _applySignalsToModel1();
}

void AdvancedSignalController::setWriteSignalMode(uint8_t mode) {
  _writeSignalMode = mode;
  if (mode == 0) {
    Globals.logger.infoF(F("Write Signal mode: floating"));
  } else if (mode == 1) {
    Globals.logger.infoF(F("Write Signal mode: off"));
  } else {
    Globals.logger.infoF(F("Write Signal mode: on"));
  }
  _guardAddressForWrite();
  _configureSignalDirections();
  _applySignalsToModel1();
}

void AdvancedSignalController::setInSignalMode(uint8_t mode) {
  _inSignalMode = mode;
  if (mode == 0) {
    Globals.logger.infoF(F("IN Signal mode: floating"));
  } else if (mode == 1) {
    Globals.logger.infoF(F("IN Signal mode: off"));
  } else {
    Globals.logger.infoF(F("IN Signal mode: on"));
  }
  _configureSignalDirections();
  _applySignalsToModel1();
}

void AdvancedSignalController::setOutSignalMode(uint8_t mode) {
  _outSignalMode = mode;
  if (mode == 0) {
    Globals.logger.infoF(F("OUT Signal mode: floating"));
  } else if (mode == 1) {
    Globals.logger.infoF(F("OUT Signal mode: off"));
  } else {
    Globals.logger.infoF(F("OUT Signal mode: on"));
  }
  _configureSignalDirections();
  _applySignalsToModel1();
}

void AdvancedSignalController::setWaitSignalMode(uint8_t mode) {
  _waitSignalMode = mode;
  if (mode == 0) {
    Globals.logger.infoF(F("WAIT Signal mode: floating"));
  } else if (mode == 1) {
    Globals.logger.infoF(F("WAIT Signal mode: off"));
  } else {
    Globals.logger.infoF(F("WAIT Signal mode: on"));
  }
  _configureSignalDirections();
  _applySignalsToModel1();
}

void AdvancedSignalController::setInterruptSignalMode(uint8_t mode) {
  _interruptSignalMode = mode;
  if (mode == 0) {
    Globals.logger.infoF(F("INTERRUPT Signal mode: floating"));
  } else if (mode == 1) {
    Globals.logger.infoF(F("INTERRUPT Signal mode: off"));
  } else {
    Globals.logger.infoF(F("INTERRUPT Signal mode: on"));
  }
  _configureSignalDirections();
  _applySignalsToModel1();
}

// Toggle methods
void AdvancedSignalController::toggleTestSignal() {
  setTestSignalActive(!_testSignalActive);
}

void AdvancedSignalController::toggleAddressMode() {
  setAddressMode((_addressMode + 1) % 6);  // Cycle through 0-5 (now includes floating)
}

void AdvancedSignalController::toggleAddressCountDuration() {
  setAddressCountDuration((_addressCountDuration + 1) % 5);  // Cycle through 0-4
}

void AdvancedSignalController::toggleDataMode() {
  setDataMode((_dataMode + 1) % 6);  // Cycle through 0-5 (now includes floating)
}

void AdvancedSignalController::toggleDataCountDuration() {
  setDataCountDuration((_dataCountDuration + 1) % 5);  // Cycle through 0-4
}

void AdvancedSignalController::toggleRasSignalMode() {
  setRasSignalMode((_rasSignalMode + 1) % 3);
}

void AdvancedSignalController::toggleCasSignalMode() {
  setCasSignalMode((_casSignalMode + 1) % 3);
}

void AdvancedSignalController::toggleMuxSignalMode() {
  setMuxSignalMode((_muxSignalMode + 1) % 3);
}

void AdvancedSignalController::toggleReadSignalMode() {
  setReadSignalMode((_readSignalMode + 1) % 3);
}

void AdvancedSignalController::toggleWriteSignalMode() {
  setWriteSignalMode((_writeSignalMode + 1) % 3);
}

void AdvancedSignalController::toggleInSignalMode() {
  setInSignalMode((_inSignalMode + 1) % 3);
}

void AdvancedSignalController::toggleOutSignalMode() {
  setOutSignalMode((_outSignalMode + 1) % 3);
}

void AdvancedSignalController::toggleWaitSignalMode() {
  setWaitSignalMode((_waitSignalMode + 1) % 3);
}

void AdvancedSignalController::toggleInterruptSignalMode() {
  setInterruptSignalMode((_interruptSignalMode + 1) % 3);
}

// Helper methods for menu display
const __FlashStringHelper* AdvancedSignalController::getAddressModeString() const {
  switch (_addressMode) {
    case 0:
      return F("Floating");
    case 1:
      return F("0x00");
    case 2:
      return F("0x55");
    case 3:
      return F("0xAA");
    case 4:
      return F("0xFF");
    case 5:
      return F("Count");
    default:
      return F("Floating");
  }
}

const __FlashStringHelper* AdvancedSignalController::getAddressCountDurationString() const {
  if (_addressMode != 5)
    return F("Off");  // Only active when Address is "Count" (mode 5)

  switch (_addressCountDuration) {
    case 0:
      return F("1s");
    case 1:
      return F("5s");
    case 2:
      return F("10s");
    case 3:
      return F("30s");
    case 4:
      return F("60s");
    default:
      return F("1s");
  }
}

const __FlashStringHelper* AdvancedSignalController::getDataModeString() const {
  switch (_dataMode) {
    case 0:
      return F("Floating");
    case 1:
      return F("0x00");
    case 2:
      return F("0x55");
    case 3:
      return F("0xAA");
    case 4:
      return F("0xFF");
    case 5:
      return F("Count");
    default:
      return F("Floating");
  }
}

const __FlashStringHelper* AdvancedSignalController::getDataCountDurationString() const {
  if (_dataMode != 5)
    return F("Off");  // Only active when Data is "Count" (mode 5)

  switch (_dataCountDuration) {
    case 0:
      return F("1s");
    case 1:
      return F("5s");
    case 2:
      return F("10s");
    case 3:
      return F("30s");
    case 4:
      return F("60s");
    default:
      return F("1s");
  }
}

// Individual signal mode display helpers
const __FlashStringHelper* AdvancedSignalController::getRasSignalModeString() const {
  switch (_rasSignalMode) {
    case 0:
      return F("Floating");
    case 1:
      return F("Active");
    case 2:
      return F("Inactive");
    default:
      return F("Floating");
  }
}

const __FlashStringHelper* AdvancedSignalController::getCasSignalModeString() const {
  switch (_casSignalMode) {
    case 0:
      return F("Floating");
    case 1:
      return F("Active");
    case 2:
      return F("Inactive");
    default:
      return F("Floating");
  }
}

const __FlashStringHelper* AdvancedSignalController::getMuxSignalModeString() const {
  // MUX is the one active-high line here: mode 1 drives it LOW, which is its
  // inactive level, and mode 2 drives it HIGH.
  switch (_muxSignalMode) {
    case 0:
      return F("Floating");
    case 1:
      return F("Inactive");
    case 2:
      return F("Active");
    default:
      return F("Floating");
  }
}

const __FlashStringHelper* AdvancedSignalController::getReadSignalModeString() const {
  switch (_readSignalMode) {
    case 0:
      return F("Floating");
    case 1:
      return F("Active");
    case 2:
      return F("Inactive");
    default:
      return F("Floating");
  }
}

const __FlashStringHelper* AdvancedSignalController::getWriteSignalModeString() const {
  switch (_writeSignalMode) {
    case 0:
      return F("Floating");
    case 1:
      return F("Active");
    case 2:
      return F("Inactive");
    default:
      return F("Floating");
  }
}

const __FlashStringHelper* AdvancedSignalController::getInSignalModeString() const {
  switch (_inSignalMode) {
    case 0:
      return F("Floating");
    case 1:
      return F("Active");
    case 2:
      return F("Inactive");
    default:
      return F("Floating");
  }
}

const __FlashStringHelper* AdvancedSignalController::getOutSignalModeString() const {
  switch (_outSignalMode) {
    case 0:
      return F("Floating");
    case 1:
      return F("Active");
    case 2:
      return F("Inactive");
    default:
      return F("Floating");
  }
}

const __FlashStringHelper* AdvancedSignalController::getWaitSignalModeString() const {
  switch (_waitSignalMode) {
    case 0:
      return F("Floating");
    case 1:
      return F("Active");
    case 2:
      return F("Inactive");
    default:
      return F("Floating");
  }
}

const __FlashStringHelper* AdvancedSignalController::getInterruptSignalModeString() const {
  switch (_interruptSignalMode) {
    case 0:
      return F("Floating");
    case 1:
      return F("Active");
    case 2:
      return F("Inactive");
    default:
      return F("Floating");
  }
}

// Private helper methods
unsigned long AdvancedSignalController::_getDurationMs(uint8_t durationIndex) {
  switch (durationIndex) {
    case 0:
      return 1000;  // 1s
    case 1:
      return 5000;  // 5s
    case 2:
      return 10000;  // 10s
    case 3:
      return 30000;  // 30s
    case 4:
      return 60000;  // 60s
    default:
      return 1000;
  }
}

uint8_t AdvancedSignalController::_getPatternValue8Bit(uint8_t mode, uint8_t currentValue) {
  switch (mode) {
    case 1:
      return 0x00;
    case 2:
      return 0x55;
    case 3:
      return 0xAA;
    case 4:
      return 0xFF;
    case 5:                     // Count mode - increment from 0x00 to 0xFF, then wrap to 0x00
      return currentValue + 1;  // uint8_t will automatically wrap from 0xFF to 0x00
    default:
      return 0x00;
  }
}

uint16_t AdvancedSignalController::_getPatternValue16Bit(uint8_t mode, uint16_t currentValue) {
  switch (mode) {
    case 1:
      return 0x0000;
    case 2:
      return 0x5555;
    case 3:
      return 0xAAAA;
    case 4:
      return 0xFFFF;
    default:
      return 0x0000;
  }
}

void AdvancedSignalController::_applySignalsToModel1() {
  // Between mode changes only the bus values move (Count mode); the control
  // lines are placed by _configureSignalDirections(). A bus that is not
  // driven is not written either: on an input pin a write would switch
  // pull-ups on.
  if (_testSignalActive && _addressMode != 0) {
    Model1LowLevel::writeAddressBus(_currentAddressValue);
  }
  if (_testSignalActive && _dataMode != 0) {
    Model1LowLevel::writeDataBus(_currentDataValue);
  }
}

void AdvancedSignalController::_configureSignalDirections() {
  // The bus lines may only be driven while TEST* is asserted; without it the
  // Z80 owns them. WAIT* and INT* are requests to the Z80 and work either way.
  const bool ownsBus = _testSignalActive;

  // Address and data bus. Floating: direction first, then clear the latch so
  // no pull-up stays on. Driven: value first, then direction.
  if (!ownsBus || _addressMode == 0) {
    Model1LowLevel::configWriteAddressBus(0x0000);
    Model1LowLevel::writeAddressBus(0x0000);
  } else {
    Model1LowLevel::writeAddressBus(_currentAddressValue);
    Model1LowLevel::configWriteAddressBus(0xFFFF);
  }

  if (!ownsBus || _dataMode == 0) {
    Model1LowLevel::configWriteDataBus(0x00);
    Model1LowLevel::writeDataBus(0x00);
  } else {
    Model1LowLevel::writeDataBus(_currentDataValue);
    Model1LowLevel::configWriteDataBus(0xFF);
  }

  // Control lines: 0 = floating, 1 = driven LOW, 2 = driven HIGH.
  typedef Model1LowLevel LL;
  siggenApplyLine(ownsBus ? _rasSignalMode : 0, LL::configWriteRAS, LL::writeRAS);
  siggenApplyLine(ownsBus ? _casSignalMode : 0, LL::configWriteCAS, LL::writeCAS);
  siggenApplyLine(ownsBus ? _muxSignalMode : 0, LL::configWriteMUX, LL::writeMUX);
  siggenApplyLine(ownsBus ? _readSignalMode : 0, LL::configWriteRD, LL::writeRD);
  siggenApplyLine(ownsBus ? _writeSignalMode : 0, LL::configWriteWR, LL::writeWR);
  siggenApplyLine(ownsBus ? _inSignalMode : 0, LL::configWriteIN, LL::writeIN);
  siggenApplyLine(ownsBus ? _outSignalMode : 0, LL::configWriteOUT, LL::writeOUT);
  siggenApplyLine(_waitSignalMode, LL::configWriteWAIT, LL::writeWAIT);
  siggenApplyLine(_interruptSignalMode, LL::configWriteINT, LL::writeINT);
}
