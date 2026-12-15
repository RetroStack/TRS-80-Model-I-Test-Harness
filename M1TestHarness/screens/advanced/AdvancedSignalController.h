#ifndef ADVANCED_SIGNAL_CONTROLLER_H
#define ADVANCED_SIGNAL_CONTROLLER_H

#include <Arduino.h>

#include "../../SignalRules.h"
#include "../../Timing.h"

class ContentScreen;

// What the Signal Generator drives onto the Model I's bus: a pattern on the
// address bus, one on the data bus, and a level on each of nine control
// lines. The settings are kept here, not in a screen, so that they stay in
// force while the operator looks at the bus with the oscilloscope screen;
// leaving the Advanced menu ends them.
//
// The settings are a list (SignalRules::GeneratorSetting): the Signal Gen
// menu has a row for each. A setting is at one of its options; choose()
// moves it to another, through the rules SignalRules.h states, and logs it.
// SignalRules.h also has the settings' types and what each value means.
class AdvancedSignalController {
 public:
  AdvancedSignalController();

  // Takes the pins from the library; every line floats.
  void begin();

  // Lets go of every pin and gives them back to the library.
  void end();

  // Steps a counting bus. Called continuously by every Advanced screen.
  void loop();

  // TEST* asserted: the harness holds the Model I's bus.
  bool isTestSignalActive() const;
  SignalRules::BusPattern addressPattern() const;
  SignalRules::BusPattern dataPattern() const;
  SignalRules::LineDrive lineDrive(SignalRules::GeneratorLine line) const;

  // Walk all (BusWalk::walkAll): whether it runs, its step, and the name of
  // the line it asserts now ("A3", "D5", "RD*"; out holds
  // LineList::MAX_NAME_LENGTH characters and the end).
  bool isWalkingAll() const;
  uint8_t walkAllStep() const;
  void walkAllLineName(char* out) const;

  // What a bus shows: the value of its pattern, its counter or its walk.
  uint16_t currentAddressValue() const;
  uint8_t currentDataValue() const;

  // The option a setting is at, and whether it can be changed now.
  uint8_t option(SignalRules::GeneratorSetting setting) const;
  bool available(SignalRules::GeneratorSetting setting) const;

  // What choosing that option would start, so the screen can ask first.
  SignalRules::SignalHazard hazardOf(SignalRules::GeneratorSetting setting, uint8_t option) const;

  // A screen asks for a second press before a hazardous choice of a
  // setting: this logs that it asks, and returns what the screen shows,
  // "Again: write strobe", "Again: Rev A drives".
  static const __FlashStringHelper* askAgain(SignalRules::SignalHazard hazard,
                                             SignalRules::GeneratorSetting setting);

  // A press that chooses `option` of `setting` on `item`, a menu's row or a
  // bar's cell, where `pending` is the screen's question. A choice with a
  // hazard (hazardOf()) takes a second press of the same option within
  // ConfirmWindow::WINDOW_MS. IGNORED: the stick that asked, still pushed.
  // ASKED: the question is armed, logged and notified on `screen` (askAgain())
  // - the screen draws "Again?" where it shows it. CONFIRMED: no hazard, or
  // the answer: choose() it. Any other press ends the question.
  Confirm confirmChoice(PendingChoice& pending, uint8_t item, SignalRules::GeneratorSetting setting,
                        uint8_t option, ContentScreen& screen) const;

  // "signal generator": who takes the bus, where it may not be taken
  // (busMustNotBeTaken()) and where TEST* reads LOW already or stays high.
  static const __FlashStringHelper* who();

  // Moves a setting to an option and brings the pins in line with it. Returns
  // what the screen should say about it - the bus refused, the DRAM not
  // refreshed - or nullptr.
  const __FlashStringHelper* choose(SignalRules::GeneratorSetting setting, uint8_t option);

  // A setting's name, as its row and the log show it: "TEST*", "Addr",
  // "Addr Step", "RAS*", ...
  static const __FlashStringHelper* settingName(SignalRules::GeneratorSetting setting);

  // An option's name. A bus is "Float", a fixed pattern ("0x5555", "0x55"),
  // "Count" or a walk ("Walk1", "Sweep0", "Multi1"); a step "100ms" to "60s"; a line "Float", "LOW"
  // or "HIGH" - the electrical state of the pin; TEST* "HIGH" or "LOW".
  static const __FlashStringHelper* optionName(SignalRules::GeneratorSetting setting,
                                               uint8_t option);

  // What a setting's row shows: the name of the option it is at.
  const __FlashStringHelper* valueName(SignalRules::GeneratorSetting setting) const;

  // A line's name, as its row and the log show it: "RAS*", "MUX", ...
  static const __FlashStringHelper* lineName(SignalRules::GeneratorLine line);

 private:
  // Walk all's step while it does not run.
  static const uint8_t WALK_ALL_OFF_STEP = 0xFF;

  // Each setter brings the pins in line with the new setting; choose()
  // reaches them.
  const __FlashStringHelper* _chooseTest(bool asserted);
  void _chooseWalkAll(bool on);
  void _applyWalkAllStep();
  bool _revA() const;
  // TEST* asserted or let go. Asserting it returns what the screen shows
  // when the bus is not taken - TEST* LOW already, or not going LOW -, and
  // nullptr when it is.
  const __FlashStringHelper* _setTestSignalActive(bool active);
  // `again`: the option the setting is at, chosen again. It is set all the
  // same, and choose() logs it as restarted instead of the setter's line.
  void _setAddressPattern(SignalRules::BusPattern pattern, bool again);
  void _setAddressCountDuration(uint8_t index, bool again);  // see SignalRules::countPeriodMs()
  void _setDataPattern(SignalRules::BusPattern pattern, bool again);
  void _setDataCountDuration(uint8_t index, bool again);
  void _setLineDrive(SignalRules::GeneratorLine line, SignalRules::LineDrive drive, bool again);

  bool _writeAsserted() const;
  bool _keyboardFights() const;
  void _writeAddress(uint16_t address);
  void _applySignalsToModel1();
  void _configureSignalDirections();
  void _resetModes();
  void _releaseBus();
  void _guardAddress();

  bool _isActive;  // between begin() and end(): the controller has the pins
  bool _testSignalActive;

  SignalRules::BusPattern _addressPattern;
  uint8_t _addressCountDuration;  // index of the count period
  SignalRules::BusPattern _dataPattern;
  uint8_t _dataCountDuration;

  SignalRules::LineDrive _lineDrive[SignalRules::GENERATOR_LINE_COUNT];  // by GeneratorLine

  uint8_t _walkAllStep;  // walk all's step, WALK_ALL_OFF_STEP while it does not run

  // A moving bus: when it last stepped and where it is - a counter's value,
  // a walk's position (currentAddressValue() gives the value).
  unsigned long _lastAddressUpdate;
  unsigned long _lastDataUpdate;
  uint16_t _currentAddressValue;
  uint8_t _currentDataValue;
};

// Global instance access
extern AdvancedSignalController AdvancedSignals;

#endif  // ADVANCED_SIGNAL_CONTROLLER_H
