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

// The IC that holds each video RAM bit, bit 0 first. Bit 6 has a chip only
// with the lower-case modification (LC), which has no designator.
const RamBankInfo VRAM_BANK[] PROGMEM = {
    {"Main board", {"Z48", "Z47", "Z46", "Z45", "Z61", "Z62", "LC", "Z63"}},
};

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
  printIcReferences(VRAM_BANK, 1);
  // A stock board has no memory chip for bit 6; only the lower-case
  // modification (LC) adds one. Without it the bit is not memory and is left
  // out of the test.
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
  return MemoryMap::videoRamStoredBits(Globals.getHasLowerCaseMod());
}

void VRAMTestSuiteConsole::_runSuite() {
  runSpecializedTest(MemoryMap::VIDEO_RAM_START, MemoryMap::VIDEO_RAM_BYTES, VRAM_BANK, 1,
                     _testedBits());
}

Screen* VRAMTestSuiteConsole::_makeParentScreen() {
  return makeScreen<VideoMenu>();
}
