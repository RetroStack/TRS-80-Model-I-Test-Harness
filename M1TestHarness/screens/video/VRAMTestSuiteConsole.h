#ifndef VRAM_TEST_SUITE_CONSOLE_H
#define VRAM_TEST_SUITE_CONSOLE_H

#include "../RAMTestSuiteConsole.h"

/**
 * VRAMTestSuite - Specialized RAM testing for Video RAM (1KB at 0x3C00-0x3FFF)
 *
 * This class inherits from RAMTestSuite and focuses specifically on testing the
 * TRS-80 Model 1's video RAM: 1KB mapped from 0x3C00 to 0x3FFF, one 1Kx1
 * static RAM chip per stored bit.
 *
 * A stock US board stores seven bits. There is no chip for bit 6: on a read it
 * is generated as NOR(bit 5, bit 7), so writing 00 reads back 40. It is not
 * memory and is left out of the test, shown as "n/a" in the summary. The
 * lower-case modification adds the eighth chip; with it (Video > Lower-case
 * Mod, or hardware detection) bit 6 is tested like the others.
 *
 * IC References, bit 0 to bit 7:
 * - Z48, Z47, Z46, Z45, Z61, Z62, LC (lower-case mod, no designator), Z63
 *
 * Features:
 * - Comprehensive VRAM-specific testing
 * - Progress tracking during tests
 * - Per-bit error analysis mapped to specific ICs
 * - Automatic TEST signal control
 * - Video memory pattern verification
 */
class VRAMTestSuiteConsole : public RAMTestSuiteConsole {
 public:
  VRAMTestSuiteConsole();
  Screen *actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;
};

#endif  // VRAM_TEST_SUITE_CONSOLE_H
