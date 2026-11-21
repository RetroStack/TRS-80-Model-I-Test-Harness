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
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

 private:
  void showConnectionInstructions();
  void runAllTests();
  void testRemoteControl();
  void testDataOutput();
  void testDataInput();
  void testCassettePinConfiguration();
  void testAnalogCassetteInterface();
  void testPatternIntegrity();
  void testTimingAndFrequency();
  void testVoltageRange();
  void testSignalIntegrity();
  void testCrosstalk();
  void testEndurance();
};
#endif  // CASSETTE_TEST_SUITE_CONSOLE_H
