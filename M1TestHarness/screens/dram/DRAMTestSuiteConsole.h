#ifndef DRAM_TEST_SUITE_CONSOLE_H
#define DRAM_TEST_SUITE_CONSOLE_H

#include "../common/RAMTestSuiteConsole.h"

// The RAM test suite on the Model I's dynamic RAM: from 0x4000, as much as
// the DRAM menu has set (4 to 48 KB). The first 16 KB are on the main board;
// what lies above is in the Expansion Interface, and an error is reported
// with the ICs of the bank it is in. Their names are in the .cpp.
//
// With a set of passes that is not the whole suite - those of one algorithm,
// from DRAM > DRAM Single - it runs only those, and MENU leads back there.
class DRAMTestSuiteConsole : public RAMTestSuiteConsole {
 public:
  explicit DRAMTestSuiteConsole(RamTests::PassSet passes = RamTests::ALL_PASSES);

  // The chips of each 16 KB bank from 0x4000, for the board that is set:
  // the main board's first, then the Expansion Interface's two.
  static const RamBankInfo* banks();

 protected:
  void _executeOnce() override;  // the introduction; RIGHT starts the run
  void _runSuite() override;
  Screen* _makeParentScreen() override;
};

#endif  // DRAM_TEST_SUITE_CONSOLE_H
