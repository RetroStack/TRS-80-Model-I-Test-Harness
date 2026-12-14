// The RAM test suite on the Model I's dynamic RAM (RAMTestSuiteConsole,
// TestArea::DRAM): from 0x4000, as much as the DRAM menu has set (4 to 48
// KB). The first 16 KB are on the main board; what lies above is in the
// Expansion Interface, and an error is reported with the ICs of the bank it
// is in.

#include <Arduino.h>

#include "../../ConsoleStyle.h"
#include "../../RamIcNames.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "../common/RAMTestSuiteConsole.h"

namespace {

// Whether memory above 16K is named as the interface's: not where Target
// says there is none.
bool upperBanksNamed() {
  return Globals.getTarget() != Target::Kind::MODEL_I;
}

// The table of the board and the target the operator has set. Not named
// dramBanks(): inside the class that name is the one below.
RamBanks dramBanksForTarget() {
  return RamIcNames::dram(familyOf(Globals.getBoardRevision()), upperBanksNamed());
}

}  // namespace

// For EI RAM, the interface's own test: its chips are named whatever the
// target.
RamBanks RAMTestSuiteConsole::dramBanks() {
  return RamIcNames::dram(familyOf(Globals.getBoardRevision()), true);
}

void RAMTestSuiteConsole::_introDram() {
  _beginIntro();

  // Get current DRAM size from globals
  uint16_t dramSizeKB = Globals.getDRAMSizeKB();

  // Validate DRAM size
  if (dramSizeKB == 0) {
    printWrappedIn(*this, Ink::FAIL, Text::dramSizeNotSet());
    logErr(TX("DRAM: RESULT SKIPPED DRAM size is not set"));
    printWrappedIn(*this, Ink::TEXT, Text::pressMenuForBack());
    _cannotStart();
    return;
  }

  // What is about to be tested.
  print(F("DRAM "));
  printRange(*this, MemoryMap::DRAM_START, (uint16_t)(MemoryMap::dramEnd(dramSizeKB) - 1));
  print(F(" ("));
  print(dramSizeKB);
  printText(*this, TX("KB), "));
  _printPasses();

  // In 32 bits: 1024 * 64 would wrap to 0 in 16, and a length of 0 is exactly
  // what the range check has to see in order to refuse it.
  const uint32_t length = MemoryMap::dramBytes(dramSizeKB);  // Selected DRAM size in bytes
  const uint8_t bankCount = RamTests::bankCount((uint16_t)length);
  printIcReferences(dramBanksForTarget(), bankCount);
  if (bankCount > 1 && !upperBanksNamed()) {
    printWrapped(*this, TX("Above 16K: Target says Model I, without an interface, so no chips are "
                           "named there."));
    logInfo(TX("DRAM: above 16K by bit, no chips named: the target is Model I"));
  }
  printIcNameNote();
  println();

  // More is about to be tested than detection found: where no memory
  // answers every pass fails, and the summary would read like eight dead
  // chips. Or less: a pass then says nothing about the memory above. More
  // that the operator did not choose is detection's own size: the 16K bank
  // a faulty chip or a repeat ended the scan in (Detection::configuredDram),
  // and the errors there are that fault, not memory that is missing.
  const uint16_t detectedKB = Globals.getDetectedDRAMSizeKB();
  if (detectedKB != 0 && dramSizeKB != detectedKB) {
    setInk(*this, Ink::WARN);
    // Put together here, and wrapped between its words on every panel.
    // dramEnd() is 32 bits wide and %04X takes 16: each end is of the
    // smaller of the two sizes, below 48 KB, so it fits.
    char warning[64];
    const bool pastFault = dramSizeKB > detectedKB && !Globals.isDRAMSizeChosen();
    if (pastFault) {
      snprintf_P(warning, sizeof(warning),
                 PSTR("Detection found a fault at %04X: errors there are the fault."),
                 (uint16_t)MemoryMap::dramEnd(detectedKB));
    } else if (dramSizeKB > detectedKB) {
      snprintf_P(warning, sizeof(warning),
                 PSTR("Only %uKB was detected: errors from %04X up are to be expected."),
                 detectedKB, (uint16_t)MemoryMap::dramEnd(detectedKB));
    } else {
      snprintf_P(warning, sizeof(warning), PSTR("%uKB was detected: from %04X up is not tested."),
                 detectedKB, (uint16_t)MemoryMap::dramEnd(dramSizeKB));
    }
    printWrappedRam(*this, warning);
    println();
    setTextInk(*this);
    if (pastFault) {
      logWarn(TX("DRAM: testing %uKB, detected %uKB and a fault at %04X"), dramSizeKB, detectedKB,
              (uint16_t)MemoryMap::dramEnd(detectedKB));
    } else {
      logWarn(TX("DRAM: testing %uKB, detected %uKB"), dramSizeKB, detectedKB);
    }
  }

  _printStartPrompt();
}

void RAMTestSuiteConsole::_runDram() {
  // In 32 bits, as above: a length of 0 is what the range check has to see.
  runSpecializedTest(MemoryMap::DRAM_START, MemoryMap::dramBytes(Globals.getDRAMSizeKB()),
                     dramBanksForTarget(), RamIcNames::DRAM_BANK_COUNT);
}
