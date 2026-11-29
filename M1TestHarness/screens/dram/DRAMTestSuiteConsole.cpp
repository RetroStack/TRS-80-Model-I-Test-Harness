#include "./DRAMTestSuiteConsole.h"

#include <Arduino.h>

#include "../../ConsoleStyle.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "../common/RamSingleTestMenu.h"
#include "./DRAMMenu.h"

namespace {

// The IC that holds each data bit, bit 0 first, for each 16 KB bank from
// 0x4000. The first bank is on the main board. The second and third are in
// the Expansion Interface (designators of the Rev D board), so the same bit
// is a different chip there.
//
// A table per family of main board (BoardRevision.h). The US boards - Rev A,
// D, E and G - agree. A Japanese board has its eight 4116s at Z22 down to
// Z15, bit 0 first (netlists of the TEC 20 and 50 boards). Nothing is known
// here about an Expansion Interface of its own for the Japanese machine: its
// banks carry the names of the US one.
const RamBankInfo DRAM_BANKS_US[] PROGMEM = {
    {"Main board", {"Z17", "Z16", "Z18", "Z19", "Z15", "Z20", "Z14", "Z13"}},
    {"Exp. Interface", {"Z16", "Z15", "Z14", "Z13", "Z12", "Z11", "Z10", "Z9"}},
    {"Exp. Interface", {"Z8", "Z7", "Z6", "Z5", "Z4", "Z3", "Z2", "Z1"}},
};
const RamBankInfo DRAM_BANKS_JAPANESE[] PROGMEM = {
    {"Main board", {"Z22", "Z21", "Z20", "Z19", "Z18", "Z17", "Z16", "Z15"}},
    {"Exp. Interface", {"Z16", "Z15", "Z14", "Z13", "Z12", "Z11", "Z10", "Z9"}},
    {"Exp. Interface", {"Z8", "Z7", "Z6", "Z5", "Z4", "Z3", "Z2", "Z1"}},
};
// With Target "Model I", without an interface, memory above 16K is not the
// interface's: there are main boards with 48K on them (TargetMemory.h), and
// their chips are not in these tables. Bits, then, and no names.
const RamBankInfo DRAM_BANKS_US_ALONE[] PROGMEM = {
    {"Main board", {"Z17", "Z16", "Z18", "Z19", "Z15", "Z20", "Z14", "Z13"}},
    {"Above 16K", {"-", "-", "-", "-", "-", "-", "-", "-"}},
    {"Above 16K", {"-", "-", "-", "-", "-", "-", "-", "-"}},
};
const RamBankInfo DRAM_BANKS_JAPANESE_ALONE[] PROGMEM = {
    {"Main board", {"Z22", "Z21", "Z20", "Z19", "Z18", "Z17", "Z16", "Z15"}},
    {"Above 16K", {"-", "-", "-", "-", "-", "-", "-", "-"}},
    {"Above 16K", {"-", "-", "-", "-", "-", "-", "-", "-"}},
};
const uint8_t DRAM_BANK_COUNT = sizeof(DRAM_BANKS_US) / sizeof(DRAM_BANKS_US[0]);
static_assert(DRAM_BANK_COUNT == RamTests::MAX_BANKS, "one entry per 16 KB bank of DRAM");
static_assert(sizeof(DRAM_BANKS_JAPANESE) == sizeof(DRAM_BANKS_US) &&
                  sizeof(DRAM_BANKS_US_ALONE) == sizeof(DRAM_BANKS_US) &&
                  sizeof(DRAM_BANKS_JAPANESE_ALONE) == sizeof(DRAM_BANKS_US),
              "the same banks in every table");

// Whether memory above 16K is named as the interface's: not where Target
// says there is none.
bool upperBanksNamed() {
  return Globals.getTarget() != Target::Kind::MODEL_I;
}

// The table of the board and the target the operator has set.
const RamBankInfo* dramBanks() {
  const bool japanese = familyOf(Globals.getBoardRevision()) == BoardFamily::JAPANESE;
  if (!upperBanksNamed()) {
    return japanese ? DRAM_BANKS_JAPANESE_ALONE : DRAM_BANKS_US_ALONE;
  }
  return japanese ? DRAM_BANKS_JAPANESE : DRAM_BANKS_US;
}

}  // namespace

// For EI RAM, the interface's own test: its chips are named whatever the
// target.
const RamBankInfo* DRAMTestSuiteConsole::banks() {
  return familyOf(Globals.getBoardRevision()) == BoardFamily::JAPANESE ? DRAM_BANKS_JAPANESE
                                                                       : DRAM_BANKS_US;
}

DRAMTestSuiteConsole::DRAMTestSuiteConsole(RamTests::PassSet passes)
    : RAMTestSuiteConsole(passes == RamTests::ALL_PASSES ? F("DRAM Tests") : F("DRAM Single"),
                          F("DRAM"), TestArea::DRAM, passes) {}

void DRAMTestSuiteConsole::_executeOnce() {
  _beginIntro();

  // Get current DRAM size from globals
  uint16_t dramSizeKB = Globals.getDRAMSizeKB();

  // Validate DRAM size
  if (dramSizeKB == 0) {
    setInk(*this, Ink::FAIL);
    printWrapped(*this,
                 F("ERROR: DRAM size is not set. Set DRAM > DRAM Size, or run HW Detection."));
    Globals.logger.errF(F("DRAM: RESULT SKIPPED DRAM size is not set"));
    setInk(*this, Ink::TEXT);
    printWrapped(*this, Text::pressMenuForBack());
    _cannotStart();
    return;
  }

  // What is about to be tested.
  print(F("DRAM "));
  printHex(*this, MemoryMap::DRAM_START, 4);
  print('-');
  printHex(*this, (uint16_t)(MemoryMap::dramEnd(dramSizeKB) - 1), 4);
  print(F(" ("));
  print(dramSizeKB);
  print(F("KB), "));
  _printPasses();

  // In 32 bits: 1024 * 64 would wrap to 0 in 16, and a length of 0 is exactly
  // what the range check has to see in order to refuse it.
  const uint32_t length = MemoryMap::dramBytes(dramSizeKB);  // Selected DRAM size in bytes
  const uint8_t bankCount = RamTests::bankCount((uint16_t)length);
  printIcReferences(dramBanks(), bankCount);
  if (bankCount > 1 && !upperBanksNamed()) {
    printWrapped(*this, F("Above 16K: Target says Model I, without an interface, so no chips are "
                          "named there."));
    Globals.logger.infoF(F("DRAM: above 16K by bit, no chips named: the target is Model I"));
  }
  printIcNameNote();
  println();

  // More is about to be tested than detection found: where no memory
  // answers every pass fails, and the summary would read like eight dead
  // chips. Or less: a pass then says nothing about the memory above.
  const uint16_t detectedKB = Globals.getDetectedDRAMSizeKB();
  if (detectedKB != 0 && dramSizeKB != detectedKB) {
    setInk(*this, Ink::WARN);
    if (dramSizeKB > detectedKB) {
      print(F("Only "));
      print(detectedKB);
      println(F("KB was detected: errors"));
      print(F("from "));
      printHex(*this, MemoryMap::dramEnd(detectedKB), 4);
      println(F(" up are to be expected."));
    } else {
      print(detectedKB);
      println(F("KB was detected: from"));
      printHex(*this, MemoryMap::dramEnd(dramSizeKB), 4);
      println(F(" up is not tested."));
    }
    println();
    setInk(*this, Ink::TEXT);
    Globals.logger.warnF(F("DRAM: testing %uKB, detected %uKB"), dramSizeKB, detectedKB);
  }

  _printStartPrompt(F("This test overwrites the tested RAM."));
}

void DRAMTestSuiteConsole::_runSuite() {
  // In 32 bits, as above: a length of 0 is what the range check has to see.
  runSpecializedTest(MemoryMap::DRAM_START, MemoryMap::dramBytes(Globals.getDRAMSizeKB()),
                     dramBanks(), DRAM_BANK_COUNT);
}

Screen* DRAMTestSuiteConsole::_makeParentScreen() {
  if (!_runsWholeSuite()) {
    return makeScreen<RamSingleTestMenu>(TestArea::DRAM);  // to pick the next one
  }
  return makeScreen<DRAMMenu>();
}
