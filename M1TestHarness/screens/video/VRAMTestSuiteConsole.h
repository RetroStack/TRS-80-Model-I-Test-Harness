#ifndef VRAM_TEST_SUITE_CONSOLE_H
#define VRAM_TEST_SUITE_CONSOLE_H

#include "../common/RAMTestSuiteConsole.h"

// The RAM test suite on the Model I's video RAM: 1 KB at 0x3C00, one 1K x 1
// static RAM chip for each stored bit.
//
// A stock US board stores seven bits. There is no chip for bit 6: on a read
// it is generated as NOR(bit 5, bit 7), so writing 00 reads back 40. It is
// not memory and is left out of the test, shown as "n/a" in the summary. The
// lower-case modification adds the eighth chip; with it (Video > Lowercase
// Mod, or hardware detection) bit 6 is tested like the others.
//
// A Japanese board (Board Rev: one of the TEC entries) stores all eight bits
// in two 1K x 4 chips. There every bit is tested, whatever the lower-case
// setting says, and the summary names those two chips.
//
// With a set of passes that is not the whole suite - those of one algorithm,
// from Video > VRAM Single - it runs only those, and MENU leads back there.
class VRAMTestSuiteConsole : public RAMTestSuiteConsole {
 public:
  explicit VRAMTestSuiteConsole(RamTests::PassSet passes = RamTests::ALL_PASSES);

 protected:
  void _executeOnce() override;  // the introduction; RIGHT starts the run
  void _runSuite() override;
  Screen* _makeParentScreen() override;

 private:
  static uint8_t _testedBits();
};

#endif  // VRAM_TEST_SUITE_CONSOLE_H
