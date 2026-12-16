// The RAM test suite on the Model I's video RAM (RAMTestSuiteConsole,
// TestArea::VRAM): 1 KB at 0x3C00, one 1K x 1 static RAM chip for each
// stored bit.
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

#include <Arduino.h>

#include "../../ConsoleFit.h"
#include "../../ConsoleStyle.h"
#include "../../RamIcNames.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "../common/RAMTestSuiteConsole.h"

namespace {

// The table of the board the operator has set.
RamIcNames::RamBanks vramBank() {
  return RamIcNames::vram(familyOf(Globals.getBoardRevision()));
}

// "(1KB), 19 passes": two digits of passes at most (ConsoleFit.h).
static_assert(RamTests::PASS_COUNT < 100, "ConsoleFit::VRAM_INTRO_REST holds the passes");

// The bits of a video RAM byte that are memory on this machine.
uint8_t vramTestedBits() {
  return MemoryMap::videoRamStoredBits(
      storesVideoBit6(Globals.getBoardRevision(), Globals.getHasLowerCaseMod()));
}

}  // namespace

void RAMTestSuiteConsole::_introVram() {
  _beginIntro();

  // What is about to be tested: the size and the passes under the range
  // where the line does not fit, as on 21 and 26 columns.
  printText(*this, TX("Video RAM "));
  printRange(*this, MemoryMap::VIDEO_RAM_START, (uint16_t)(MemoryMap::VIDEO_RAM_END - 1));
  print(' ');
  breakForValue(*this, ConsoleFit::VRAM_INTRO_LEAD, ConsoleFit::VRAM_INTRO_REST);
  printText(*this, TX("(1KB), "));
  _printPasses();
  _printIcReferences(vramBank(), 1);
  _printIcNameNote();
  // A stock US board has no memory chip for bit 6; only the lower-case
  // modification (LC) adds one. Without it the bit is not memory and is left
  // out of the test. A Japanese board stores it.
  if ((vramTestedBits() & MemoryMap::VIDEO_LOWER_CASE_BIT) == 0) {
    printWrapped(*this,
                 TX("Bit 6 not tested: no lower-case mod. If fitted: Video > Lowercase Mod"));
  }
  println();

  printWrappedIn(*this, Ink::WARN, TX("The Model I's screen flickers while the test runs."));
  println();

  _printStartPrompt();
}

void RAMTestSuiteConsole::_runVram() {
  runSpecializedTest(MemoryMap::VIDEO_RAM_START, MemoryMap::VIDEO_RAM_BYTES, vramBank(), 1,
                     vramTestedBits());
}
