#include "./DRAMTestSuiteConsole.h"

#include <Arduino.h>

#include "../../ScreenFactory.h"
#include "../../globals.h"
#include "./DRAMMenu.h"

namespace {

// The IC that holds each data bit, bit 0 first, for each 16 KB bank from
// 0x4000. The first bank is on the main board. The second and third are in
// the Expansion Interface (designators of the Rev D board), so the same bit
// is a different chip there.
const RamBankInfo DRAM_BANKS[] PROGMEM = {
    {"Main board", {"Z17", "Z16", "Z18", "Z19", "Z15", "Z20", "Z14", "Z13"}},
    {"Exp. Interface", {"Z16", "Z15", "Z14", "Z13", "Z12", "Z11", "Z10", "Z9"}},
    {"Exp. Interface", {"Z8", "Z7", "Z6", "Z5", "Z4", "Z3", "Z2", "Z1"}},
};
const uint8_t DRAM_BANK_COUNT = sizeof(DRAM_BANKS) / sizeof(DRAM_BANKS[0]);
static_assert(DRAM_BANK_COUNT == RamTests::MAX_BANKS, "one entry per 16 KB bank of DRAM");

}  // namespace

DRAMTestSuiteConsole::DRAMTestSuiteConsole() : RAMTestSuiteConsole() {
  setTitleF(F("DRAM Tests"));
  setConsoleBackground(0x0000);
  setTextColor(0xFFFF, 0x0000);

  // Set button labels
  const __FlashStringHelper *buttons[] = {F("M:Menu")};
  setButtonItemsF(buttons, 1);
}

void DRAMTestSuiteConsole::_executeOnce() {
  cls();
  setTextColor(0xFFFF, 0x0000);  // White
  println(F("=== DRAM TEST SUITE ==="));
  println();

  // Get current DRAM size from globals
  uint16_t dramSizeKB = Globals.getDRAMSizeKB();

  // Validate DRAM size
  if (dramSizeKB == 0) {
    setTextColor(0xF800, 0x0000);  // Red
    println(F("ERROR: DRAM size not configured"));
    println(F("Please run Hardware Detection first"));
    Globals.logger.errF(F("DRAM test attempted with zero DRAM size"));
    return;
  }

  setTextColor(0xFFFF, 0x0000);
  print(F("Testing Dynamic RAM ("));
  print(dramSizeKB);
  println(F("KB)"));
  print(F("Memory Range: 0x4000-0x"));
  println(0x4000 + (dramSizeKB * 1024) - 1, HEX);

  // In 32 bits: 1024 * 64 would wrap to 0 in 16, and a length of 0 is exactly
  // what the range check has to see in order to refuse it.
  const uint32_t length = (uint32_t)dramSizeKB * 1024;  // Selected DRAM size in bytes
  printIcReferences(DRAM_BANKS, RamTests::bankCount((uint16_t)length));
  println();

  setTextColor(0xFFE0, 0x0000);  // Yellow
  println(F("This test overwrites the tested RAM."));
  println(powerCycleNotice());
  println();

  setTextColor(0xF81F, 0x0000);  // Magenta
  println(F("Starting DRAM comprehensive test..."));
  println();

  delay(5000);

  cls();
  setTextColor(0xFFFF, 0x0000);  // White

  const uint16_t start = 0x4000;  // DRAM start address

  // Run the comprehensive test suite on DRAM
  runSpecializedTest(start, length, DRAM_BANKS, DRAM_BANK_COUNT);
}

Screen *DRAMTestSuiteConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    return makeScreen<DRAMMenu>();
  }

  return nullptr;
}
