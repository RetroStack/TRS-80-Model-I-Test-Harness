#include "./VRAMTestSuiteConsole.h"

#include <Arduino.h>

#include "../../ConsoleStyle.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "../common/RamSingleTestMenu.h"
#include "./VideoMenu.h"

namespace {

// The IC that holds each video RAM bit, bit 0 first, per family of main
// board (BoardRevision.h).
//
// A US board has a 1K x 1 chip for each bit it stores. Bit 6 has one only
// with the lower-case modification (LC), which has no designator.
const RamBankInfo VRAM_BANK_US[] PROGMEM = {
    {"Main board", {"Z48", "Z47", "Z46", "Z45", "Z61", "Z62", "LC", "Z63"}},
};

// A Japanese board has two 1K x 4 chips: Z10 holds bits 0 to 3 and Z9 bits 4
// to 7 (netlists of the TEC 20 and 50 boards). Z45 to Z48 and Z61 to Z63
// are logic and the CPU there.
const RamBankInfo VRAM_BANK_JAPANESE[] PROGMEM = {
    {"Main board", {"Z10", "Z10", "Z10", "Z10", "Z9", "Z9", "Z9", "Z9"}},
};

// The table of the board the operator has set.
const RamBankInfo* vramBank() {
  return familyOf(Globals.getBoardRevision()) == BoardFamily::JAPANESE ? VRAM_BANK_JAPANESE
                                                                       : VRAM_BANK_US;
}

}  // namespace

VRAMTestSuiteConsole::VRAMTestSuiteConsole(RamTests::PassSet passes)
    : RAMTestSuiteConsole(passes == RamTests::ALL_PASSES ? F("VRAM Tests") : F("VRAM Single"),
                          F("VRAM"), TestArea::VRAM, passes) {}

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

  _printStartPrompt(F("This test overwrites the screen RAM."));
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
