#include "./VRAMTestSuiteConsole.h"

#include <Arduino.h>

#include "../../ConsoleStyle.h"
#include "../../ScreenFactory.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "./VideoMenu.h"

namespace {

// The IC that holds each video RAM bit, bit 0 first. Bit 6 has a chip only
// with the lower-case modification (LC), which has no designator.
const RamBankInfo VRAM_BANK[] PROGMEM = {
    {"Main board", {"Z48", "Z47", "Z46", "Z45", "Z61", "Z62", "LC", "Z63"}},
};

}  // namespace

VRAMTestSuiteConsole::VRAMTestSuiteConsole() : RAMTestSuiteConsole(F("VRAM Tests")) {}

void VRAMTestSuiteConsole::_executeOnce() {
  _printBanner(F("=== VRAM TEST SUITE ==="));
  println(F("Testing Video RAM (1KB)"));
  println(F("Memory Range: 0x3C00-0x3FFF"));
  printIcReferences(VRAM_BANK, 1);
  // A stock board has no memory chip for bit 6; only the lower-case
  // modification (LC) adds one. Without it the bit is not memory and is left
  // out of the test.
  const uint8_t testedBits = MemoryMap::videoRamStoredBits(Globals.getHasLowerCaseMod());
  if ((testedBits & MemoryMap::VIDEO_LOWER_CASE_BIT) == 0) {
    println(F("Bit 6 not tested: no lower-case mod."));
    println(F("If fitted: Video > Lower-case Mod"));
  }
  println();

  setInk(*this, Ink::RED);
  println(F("WARNING: Screen may flicker during"));
  println(F("video memory testing!"));
  println();

  _printNoticeAndWait(F("This test overwrites the screen RAM."),
                      F("Starting VRAM comprehensive test..."));

  // Run the comprehensive test suite on VRAM
  runSpecializedTest(MemoryMap::VIDEO_RAM_START, MemoryMap::VIDEO_RAM_BYTES, VRAM_BANK, 1,
                     testedBits);
}

Screen* VRAMTestSuiteConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    return makeScreen<VideoMenu>();
  }

  return nullptr;
}
