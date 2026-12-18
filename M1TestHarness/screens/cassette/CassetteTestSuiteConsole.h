#ifndef CASSETTE_TEST_SUITE_CONSOLE_H
#define CASSETTE_TEST_SUITE_CONSOLE_H

#include <ConsoleScreen.h>

#include "../../CassetteChecks.h"

// The cassette tests: eleven steps over the three paths of the Model I's
// cassette port, through the cassette cable. CassetteChecks.h says what the
// paths are and what a reading has to be.
//
// Experimental: the limits are derived from the circuit and have not been
// confirmed on machines. The introduction says so, and the result again.
//
// What it needs. The cassette cable between the Model I's cassette socket
// and the shield, with nothing else on it, and the Model I's bus: the relay
// and the output are set, and the input flip-flop is read, through port 0xFF.
//
// What it does to the Model I. Started with RIGHT, as the RAM suites are,
// it holds the bus for the run, some seconds (the bench measures about
// eight with a cable), with DRAM refresh running. Holding MENU stops it
// after the step that is running. Its results open with the verdict and the
// steps that did not pass (docs/conventions.md, 2.1). The motor relay
// clicks. Port 0xFF is left with the relay off, the output at rest and the
// video mode as found. MENU leads back to the Cassette menu, before the run
// or after it.
//
// CR1 and CR2 are the two contacts of the motor relay and are never both
// outputs: see _relayClosed() and docs/constraints.md, section 12.
class CassetteTestSuiteConsole : public ConsoleScreen {
 public:
  CassetteTestSuiteConsole();

  // Runs the tests once a button has asked for them.
  void loop() override;

  // Switches the LED off: a result is shown for as long as the screen is open.
  void close() override;

  // MENU: back to the Cassette menu. RIGHT, a deliberate press: start the
  // tests.
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  // Prints the introduction. The tests start on RIGHT, not by themselves.
  void _executeOnce() override;

 private:
  // GATE: the introduction is shown and RIGHT starts the tests.
  // INTRO until the introduction is on the screen: a press before it
  // starts nothing.
  enum class Phase : uint8_t { INTRO, GATE, START_REQUESTED, DONE };

  static const uint8_t STEP_COUNT = 11;

  // What a step measured, as one line of the console: 40 characters. Each
  // step asserts its detail at its longest against it: formatText() cuts a
  // longer one without a word.
  static const uint8_t DETAIL_SIZE = 41;

  void _showConnectionInstructions();
  void _runAllTests();
  CassetteChecks::Step _runStep(uint8_t index, char* detail);
  const __FlashStringHelper* _printStepResult(CassetteChecks::Step result, uint8_t used);
  void _printNotPassed(const CassetteChecks::Step* steps);

  // The steps, in the order they run. Each writes what it measured to
  // `detail`, which holds DETAIL_SIZE characters.
  CassetteChecks::Step _testMotorRelay(char* detail);
  CassetteChecks::Step _testContactsAtRest(char* detail);
  CassetteChecks::Step _testOutputLevels(char* detail);
  CassetteChecks::Step _testInputFlipFlop(char* detail);
  CassetteChecks::Step _testOutputAtRest(char* detail);
  CassetteChecks::Step _testOutputHeld(char* detail);
  CassetteChecks::Step _testCrosstalk(char* detail);
  CassetteChecks::Step _testRelayPattern(char* detail);
  CassetteChecks::Step _testInputPulseRates(char* detail);
  CassetteChecks::Step _testInputLevels(char* detail);
  CassetteChecks::Step _testEndurance(char* detail);

  // What the steps share.
  static void _setRelay(bool on);
  static bool _relayClosed();
  static void _driveOnlyCR1(bool level);
  static void _releaseCR();
  static void _pullUpContacts();
  static CassetteChecks::Step _withoutLoop(CassetteChecks::Step loop, const char* why,
                                           char* detail);
  static uint16_t _readOutput();
  static uint16_t _outputAt(bool bit0, bool bit1);
  static void _pulseInput(uint8_t pulses, uint16_t halfPeriodUs);
  CassetteChecks::Step _steadyOutput(bool high, uint8_t readings, uint8_t gapMs, char* detail);
  static void _restoreIdle();

  Phase _phase;
  // The three loops, as their steps found them. The later steps build on the
  // relay and on the output.
  CassetteChecks::Step _relayStep;
  CassetteChecks::Step _outputStep;
  CassetteChecks::Step _inputStep;
};
#endif  // CASSETTE_TEST_SUITE_CONSOLE_H
