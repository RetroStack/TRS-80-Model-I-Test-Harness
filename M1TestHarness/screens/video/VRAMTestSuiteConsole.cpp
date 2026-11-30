#include "./VRAMTestSuiteConsole.h"

#include <Arduino.h>

#include "../../ConsoleStyle.h"
#include "../../RamIcNames.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "./VideoMenu.h"

namespace {

// The table of the board the operator has set.
const RamBankInfo* vramBank() {
  return RamIcNames::vram(familyOf(Globals.getBoardRevision()));
}

}  // namespace

VRAMTestSuiteConsole::VRAMTestSuiteConsole(RamTests::PassSet passes)
    : RAMTestSuiteConsole(
          passes == RamTests::ALL_PASSES ? ScreenName::vramTests() : ScreenName::vramSingle(),
          F("VRAM"), TestArea::VRAM, Probes::VIDEO_BIT, F("VRAM test"), passes) {}

void VRAMTestSuiteConsole::_executeOnce() {
  _beginIntro();

  // What is about to be tested.
  print(F("Video RAM "));
  printHex(*this, MemoryMap::VIDEO_RAM_START, 4);
  print('-');
  printHex(*this, (uint16_t)(MemoryMap::VIDEO_RAM_END - 1), 4);
  print(F(" (1KB), "));
  _printPasses();
  printIcReferences(vramBank(), 1);
  printIcNameNote();
  // A stock US board has no memory chip for bit 6; only the lower-case
  // modification (LC) adds one. Without it the bit is not memory and is left
  // out of the test. A Japanese board stores it.
  if ((_testedBits() & MemoryMap::VIDEO_LOWER_CASE_BIT) == 0) {
    printWrapped(*this, F("Bit 6 not tested: no lower-case mod. If fitted: Video > Lowercase Mod"));
  }
  println();

  setInk(*this, Ink::WARN);
  printWrapped(*this, F("The Model I's screen flickers while the test runs."));
  println();

  _printStartPrompt(F("This test overwrites the video RAM."));
}

// The bits of a video RAM byte that are memory on this machine.
uint8_t VRAMTestSuiteConsole::_testedBits() {
  return MemoryMap::videoRamStoredBits(
      storesVideoBit6(Globals.getBoardRevision(), Globals.getHasLowerCaseMod()));
}

void VRAMTestSuiteConsole::_runSuite() {
  runSpecializedTest(MemoryMap::VIDEO_RAM_START, MemoryMap::VIDEO_RAM_BYTES, vramBank(), 1,
                     _testedBits());
}

Screen* VRAMTestSuiteConsole::_makeParentScreen() {
  return makeScreen<VideoMenu>();
}
