#ifndef ADVANCED_SIGNAL_CONTROLLER_H
#define ADVANCED_SIGNAL_CONTROLLER_H

#include <Arduino.h>

#include "../../SignalRules.h"

// The control lines the Signal Generator can set, in the order of its menu.
enum class GeneratorLine : uint8_t { RAS, CAS, MUX, RD, WR, IN, OUT, WAIT, INT };
const uint8_t GENERATOR_LINE_COUNT = 9;

// What the Signal Generator drives onto the Model I's bus: a pattern on the
// address bus, one on the data bus, and a level on each of nine control
// lines. The settings are kept here, not in the screen, so that they stay in
// force while the operator looks at the bus with the oscilloscope screen;
// leaving the Advanced menu ends them.
//
// SignalRules.h has the settings' types (BusPattern, LineDrive, the count
// periods) and what each value means.
class AdvancedSignalController {
 public:
  AdvancedSignalController();

  // Takes the pins from the library; every line floats.
  void begin();

  // Lets go of every pin and gives them back to the library.
  void end();

  // Steps a counting bus. Called continuously by every Advanced screen.
  void loop();

  // The settings.
  bool isTestSignalActive() const;
  SignalRules::BusPattern addressPattern() const;
  SignalRules::BusPattern dataPattern() const;
  SignalRules::LineDrive lineDrive(GeneratorLine line) const;

  // Where a bus is: the value of its pattern, or of its counter.
  uint16_t currentAddressValue() const;
  uint8_t currentDataValue() const;

  // What the next press on a row would start, so the screen can ask first.
  SignalRules::SignalHazard hazardOfNextDataPress() const;
  SignalRules::SignalHazard hazardOfNextPress(GeneratorLine line) const;

  // A press on a menu row: the setting's next value.
  void toggleTestSignal();
  void toggleAddressPattern();
  void toggleAddressCountDuration();
  void toggleDataPattern();
  void toggleDataCountDuration();
  void toggleLineDrive(GeneratorLine line);

  // A line's name, as its menu row and the log show it: "RAS*", "MUX", ...
  static const __FlashStringHelper* lineName(GeneratorLine line);

  // The value shown beside a menu row, and logged when it changes. A bus is
  // "Float", a fixed pattern ("0x5555", "0x55") or "Count"; a count period
  // is "1s" to "60s", or "Off" while its bus does not count; a line is
  // "Float", "LOW" or "HIGH" - the electrical state of the pin.
  const __FlashStringHelper* getAddressPatternString() const;
  const __FlashStringHelper* getAddressCountDurationString() const;
  const __FlashStringHelper* getDataPatternString() const;
  const __FlashStringHelper* getDataCountDurationString() const;
  const __FlashStringHelper* getLineDriveString(GeneratorLine line) const;

 private:
  // Each setter brings the pins in line with the new setting; the menu's
  // presses reach them through the toggles above.
  void setTestSignalActive(bool active);
  void setAddressPattern(SignalRules::BusPattern pattern);
  void setAddressCountDuration(uint8_t index);  // see SignalRules::countPeriodMs()
  void setDataPattern(SignalRules::BusPattern pattern);
  void setDataCountDuration(uint8_t index);
  void setLineDrive(GeneratorLine line, SignalRules::LineDrive drive);

  bool _isActive;  // between begin() and end(): the controller has the pins
  bool _testSignalActive;

  SignalRules::BusPattern _addressPattern;
  uint8_t _addressCountDuration;  // index of the count period
  SignalRules::BusPattern _dataPattern;
  uint8_t _dataCountDuration;

  SignalRules::LineDrive _lineDrive[GENERATOR_LINE_COUNT];  // by GeneratorLine

  // A counting bus: when it last stepped and where it is.
  unsigned long _lastAddressUpdate;
  unsigned long _lastDataUpdate;
  uint16_t _currentAddressValue;
  uint8_t _currentDataValue;

  void _applySignalsToModel1();
  void _configureSignalDirections();
  void _resetModes();
  void _releaseBus();
  void _guardAddress();
};

// Global instance access
extern AdvancedSignalController AdvancedSignals;

#endif  // ADVANCED_SIGNAL_CONTROLLER_H
