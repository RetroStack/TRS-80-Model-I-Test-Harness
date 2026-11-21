#ifndef VRAM_TEST_SUITE_CONSOLE_H
#define VRAM_TEST_SUITE_CONSOLE_H

#include "../common/RAMTestSuiteConsole.h"

// The RAM test suite on the Model I's video RAM: 1 KB at 0x3C00, one 1K x 1
// static RAM chip for each stored bit.
//
// A stock US board stores seven bits. There is no chip for bit 6: on a read
// it is generated as NOR(bit 5, bit 7), so writing 00 reads back 40. It is
// not memory and is left out of the test, shown as "n/a" in the summary. The
// lower-case modification adds the eighth chip; with it (Video > Lower-case
// Mod, or hardware detection) bit 6 is tested like the others.
class VRAMTestSuiteConsole : public RAMTestSuiteConsole {
 public:
  VRAMTestSuiteConsole();
  Screen *actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;
};

#endif  // VRAM_TEST_SUITE_CONSOLE_H
