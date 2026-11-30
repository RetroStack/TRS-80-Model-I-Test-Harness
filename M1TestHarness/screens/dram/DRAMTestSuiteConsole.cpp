#include "./DRAMTestSuiteConsole.h"

#include <Arduino.h>

#include "../../ConsoleStyle.h"
#include "../../RamIcNames.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "./DRAMMenu.h"

namespace {

// Whether memory above 16K is named as the interface's: not where Target
// says there is none.
bool upperBanksNamed() {
  return Globals.getTarget() != Target::Kind::MODEL_I;
}

// The table of the board and the target the operator has set.
const RamBankInfo* dramBanks() {
  return RamIcNames::dram(familyOf(Globals.getBoardRevision()), upperBanksNamed());
}

}  // namespace

// For EI RAM, the interface's own test: its chips are named whatever the
// target.
const RamBankInfo* DRAMTestSuiteConsole::banks() {
  return RamIcNames::dram(familyOf(Globals.getBoardRevision()), true);
}

DRAMTestSuiteConsole::DRAMTestSuiteConsole(RamTests::PassSet passes)
    : RAMTestSuiteConsole(
          passes == RamTests::ALL_PASSES ? ScreenName::dramTests() : ScreenName::dramSingle(),
          F("DRAM"), TestArea::DRAM, Probes::DRAM_BIT, F("DRAM test"), passes) {}

void DRAMTestSuiteConsole::_executeOnce() {
  _beginIntro();

  // Get current DRAM size from globals
  uint16_t dramSizeKB = Globals.getDRAMSizeKB();

  // Validate DRAM size
  if (dramSizeKB == 0) {
    setInk(*this, Ink::FAIL);
    printWrapped(*this, Text::dramSizeNotSet());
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
    // Put together here, and wrapped between its words on every panel.
    char warning[64];
    if (dramSizeKB > detectedKB) {
      snprintf_P(warning, sizeof(warning),
                 PSTR("Only %uKB was detected: errors from %04X up are to be expected."),
                 detectedKB, MemoryMap::dramEnd(detectedKB));
    } else {
      snprintf_P(warning, sizeof(warning), PSTR("%uKB was detected: from %04X up is not tested."),
                 detectedKB, MemoryMap::dramEnd(dramSizeKB));
    }
    printWrappedRam(*this, warning);
    println();
    setInk(*this, Ink::TEXT);
    Globals.logger.warnF(F("DRAM: testing %uKB, detected %uKB"), dramSizeKB, detectedKB);
  }

  _printStartPrompt(F("This test overwrites the tested RAM."));
}

void DRAMTestSuiteConsole::_runSuite() {
  // In 32 bits, as above: a length of 0 is what the range check has to see.
  runSpecializedTest(MemoryMap::DRAM_START, MemoryMap::dramBytes(Globals.getDRAMSizeKB()),
                     dramBanks(), RamIcNames::DRAM_BANK_COUNT);
}

Screen* DRAMTestSuiteConsole::_makeParentScreen() {
  return makeScreen<DRAMMenu>();
}
