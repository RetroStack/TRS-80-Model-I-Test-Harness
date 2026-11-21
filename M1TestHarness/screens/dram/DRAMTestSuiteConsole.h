#ifndef DRAM_TEST_SUITE_CONSOLE_H
#define DRAM_TEST_SUITE_CONSOLE_H

#include "../common/RAMTestSuiteConsole.h"

// The RAM test suite on the Model I's dynamic RAM: from 0x4000, as much as
// the DRAM menu has set (4 to 48 KB). The first 16 KB are on the main board;
// what lies above is in the Expansion Interface, and an error is reported
// with the ICs of the bank it is in. Their names are in the .cpp.
class DRAMTestSuiteConsole : public RAMTestSuiteConsole {
 public:
  DRAMTestSuiteConsole();

 protected:
  void _executeOnce() override;  // the introduction; RIGHT starts the run
  void _runSuite() override;
  Screen* _makeParentScreen() override;
};

#endif  // DRAM_TEST_SUITE_CONSOLE_H
