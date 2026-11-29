#ifndef EI_RAM_TEST_SUITE_CONSOLE_H
#define EI_RAM_TEST_SUITE_CONSOLE_H

#include "../common/RAMTestSuiteConsole.h"

// The RAM test suite on the Expansion Interface's own memory, 8000-FFFF,
// with a Model I on the cable or without one. Exp Interface > EI RAM.
//
// DRAM > DRAM Tests starts at 4000, where the main board's memory is. With
// an interface alone nothing is there, and every pass would fail before the
// interface's chips are reached. This one starts where they are.
//
// Which of the two banks it tests is asked, not set: the introduction takes
// the bus for a moment and looks where memory answers (EiChecks.h; two
// cells of each bank are written and put back). A bank that answers is
// tested. Where neither does, both are - whoever presses RIGHT then says
// there is memory, and the run shows what it finds.
//
// The chips are named as DRAM > DRAM Tests names them, and what the run
// finds goes to the parts ledger bit by bit.
class EiRamTestSuiteConsole : public RAMTestSuiteConsole {
 public:
  // All the passes (EI RAM), or those of one algorithm (EI Single).
  explicit EiRamTestSuiteConsole(RamTests::PassSet passes = RamTests::ALL_PASSES);

 protected:
  void _executeOnce() override;  // the introduction; RIGHT starts the run
  void _runSuite() override;
  Screen* _makeParentScreen() override;

 private:
  struct Io;  // the bus through the library; defined in the .cpp

  uint8_t _firstBank;  // of the interface's two: 0 is the one at 8000
  uint8_t _bankCount;
};

#endif  // EI_RAM_TEST_SUITE_CONSOLE_H
