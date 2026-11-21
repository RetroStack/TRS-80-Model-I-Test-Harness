#ifndef CASSETTE_TEST_SUITE_CONSOLE_H
#define CASSETTE_TEST_SUITE_CONSOLE_H

#include <ConsoleScreen.h>

// Cassette interface test suite. WORK IN PROGRESS - disabled in CassetteMenu.
//
// The steps exercise the cassette remote lines (CR1/CR2) and the cassette
// input and output pins, but none of them evaluates what it reads: every
// step prints OK. Before it is enabled it needs pass/fail criteria for each
// reading, and a CR1/CR2 sequence that never has both lines configured as
// outputs (they are the two contacts of the motor relay; see
// docs/constraints.md, section 12).
class CassetteTestSuiteConsole : public ConsoleScreen {
 public:
  CassetteTestSuiteConsole();

  // Runs the tests once a button has asked for them.
  void loop() override;

  // MENU: back to the Cassette menu. Any other button: start the tests.
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  // Prints the introduction. The tests start on a button, not by themselves.
  void _executeOnce() override;

 private:
  // GATE: the introduction is shown and a button starts the tests.
  enum class Phase : uint8_t { GATE, START_REQUESTED, DONE };
  Phase _phase;

  void _showBackOnly();
  void _showConnectionInstructions();
  void _runAllTests();
  void _testRemoteControl();
  void _testDataOutput();
  void _testDataInput();
  void _testCassettePinConfiguration();
  void _testAnalogCassetteInterface();
  void _testPatternIntegrity();
  void _testTimingAndFrequency();
  void _testVoltageRange();
  void _testSignalIntegrity();
  void _testCrosstalk();
  void _testEndurance();

  // The only ways this class changes the direction of CR1 and CR2. They are
  // the two contacts of one relay and must never both be outputs; see the
  // definitions.
  void _driveOnlyCR1();
  void _driveOnlyCR2();
  void _releaseCR();
};
#endif  // CASSETTE_TEST_SUITE_CONSOLE_H
