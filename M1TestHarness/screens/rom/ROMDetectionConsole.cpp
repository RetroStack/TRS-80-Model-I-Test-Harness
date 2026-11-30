#include "./ROMDetectionConsole.h"

#include <Arduino.h>

#include "../../BusScope.h"
#include "../../ConsoleFit.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../Detection.h"
#include "../../ProbeEvidence.h"
#include "../../ScreenFactory.h"
#include "../../StatusLed.h"
#include "../../SwapCheck.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "../diagnosis/DiagnosisConsole.h"
#include "./ROMMenu.h"

namespace {

// What the bus, the canary and the ledger call this test.
const __FlashStringHelper* romDetectionWho() {
  return F("ROM detection");
}

}  // namespace

ROMDetectionConsole::ROMDetectionConsole() : ConsoleScreen() {
  setTitleF(ScreenName::romDetection());

  // Set button labels
  const __FlashStringHelper* buttons[] = {Hint::back()};
  setButtonItemsF(buttons, countOf(buttons));
}

void ROMDetectionConsole::_executeOnce() {
  cls();
  setProgressValue(0);
  Globals.logger.infoF(F("ROM: START"));

  BusScope bus;
  if (!bus.acquire(romDetectionWho())) {
    showBusRefused(*this, F("ROM"));
    Globals.clearLastOutcome(TestArea::ROM);
    return;
  }
  StatusLed::working();

  // Nothing waits for a button while the bus is held: a page that fills up
  // on a small panel is cleared and the run goes on.
  setAutoClearPaging(*this);

  // Whether this takeover reads the start of the ROM as earlier ones did:
  // for the text of a set that is not recognised, below.
  const bool busTrusted = busCanaryAgrees(romDetectionWho());

  // The checksum of each of the four ROM sockets, A to D, with the addresses
  // it covers: "ROM A 0000-0FFF: 0xAE5D". A line appears when its checksum is
  // there.
  uint16_t checksums[MemoryMap::ROM_SOCKETS];
  for (uint8_t socket = 0; socket < MemoryMap::ROM_SOCKETS; socket++) {
    setProgressValue((uint8_t)(10 + 20 * socket));
    const uint16_t start = Globals.rom.getROMStartAddress(socket);
    setInk(*this, Ink::TEXT);
    print(F("ROM "));
    print((char)('A' + socket));
    print(' ');
    printHex(*this, start, 4);
    print('-');
    printHex(*this, (uint16_t)(start + Globals.rom.getROMLength(socket) - 1), 4);
    print(F(": "));
    checksums[socket] = Globals.rom.getChecksum(socket);
    setInk(*this, Ink::DATA);
    if (ConsoleFit::romSumPrefixed(consoleColumns())) {
      print(F("0x"));
    }
    printHex(*this, checksums[socket], 4);
    println();
  }
  println();

  setProgressValue(85);
  setInk(*this, Ink::STEP);
  print(F("Identifying ROM type..."));
  const __FlashStringHelper* romType = Globals.rom.identifyROM();
  println(F(" done"));

  bus.release();
  // The checksums are read, not watched: a full page waits for a button.
  setPagingMode(PAGING_WAIT_BUTTON);
  setProgressValue(100);

  // Three results. The ROMs are a set the library knows. Or nothing drives
  // the bus in the ROM area, which is a fault and has nothing to do with the
  // ROMs. Or the ROMs are there and not in the table, which says nothing
  // about them being faulty: a version the table lacks reads the same way as
  // a set with one bad chip.
  setInk(*this, Ink::TEXT);
  print(F("ROM Type: "));
  TestOutcome outcome;
  if (romType != nullptr) {
    outcome = TestOutcome::PASS;
    setInk(*this, Ink::PASS);
    println(romType);
  } else if (Detection::romChecksumsOfOneValue(checksums[0], checksums[1], checksums[2],
                                               checksums[3])) {
    outcome = TestOutcome::FAIL;
    setInk(*this, Ink::FAIL);
    println(F("no ROM answers"));
    setInk(*this, Ink::TEXT);
    printWrapped(*this, F("Every address reads the same value."));
    printWrapped(*this, Text::isModelIOn());
    printWrapped(*this, F("Then run this again."));
  } else {
    outcome = TestOutcome::INCONCLUSIVE;
    setInk(*this, Ink::WARN);
    println(F("not recognised"));
    setInk(*this, Ink::TEXT);
    if (!busTrusted) {
      // It is known that this takeover went wrong, or the one before it.
      printWrapped(*this, busUnreliableText());
    } else {
      printWrapped(*this, F("Run this again: a takeover of the bus can go wrong. If the checksums "
                            "repeat, the ROMs are a version that is not in the table, or a ROM "
                            "chip or an address line is at fault."));
    }
  }
  StatusLed::show(outcome);
  Globals.setLastOutcome(TestArea::ROM, outcome);
  printVerdict(*this, F("RESULT"), outcome);

  // For the diagnosis: each area against the sets that are known. Sums of a
  // takeover that is not to be trusted are not held against a ROM.
  if (busTrusted) {
    Probes::Findings findings;
    findings.clear();
    ProbeEvidence::ofRom(checksums, findings);
    SwapCheck::noteRomAreasLost(Globals.getSwap(), findings);
    if (!Globals.recordEvidence(findings, romDetectionWho(), TestArea::ROM)) {
      println();
      setInk(*this, Ink::WARN);
      printWrapped(*this, Text::notKeptForDiagnosis());
    }
  }

  println();
  setInk(*this, Ink::TEXT);
  printWrapped(*this, Text::pressMenuForBack());

  // The checksums are what a report of an unrecognised set needs.
  // A FAIL says what the screen says.
  const __FlashStringHelper* format = F("ROM: RESULT %S type=%S A=%04X B=%04X C=%04X D=%04X%S");
  const __FlashStringHelper* type = romType != nullptr ? romType : F("-");
  if (outcome == TestOutcome::PASS) {
    Globals.logger.infoF(format, Text::outcomeWord(outcome), type, checksums[0], checksums[1],
                         checksums[2], checksums[3], F(""));
  } else if (outcome == TestOutcome::INCONCLUSIVE) {
    Globals.logger.warnF(format, Text::outcomeWord(outcome), type, checksums[0], checksums[1],
                         checksums[2], checksums[3], F(""));
  } else {
    Globals.logger.errF(format, Text::outcomeWord(outcome), type, checksums[0], checksums[1],
                        checksums[2], checksums[3], F(" no ROM answers"));
  }
}

void ROMDetectionConsole::close() {
  StatusLed::off();
  ConsoleScreen::close();
}

Screen* ROMDetectionConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    if (Screen* back = backToDiagnosis()) {
      return back;
    }
    return makeScreen<ROMMenu>();
  }

  return nullptr;
}
