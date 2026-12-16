#include "./ROMDetectionConsole.h"

#include <Arduino.h>
#include <M1Shield.h>
#include <Model1.h>

#include "../../BusIo.h"
#include "../../BusScope.h"
#include "../../Buttons.h"
#include "../../ConsoleAccess.h"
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

ROMDetectionConsole::ROMDetectionConsole() : ConsoleScreen(), _ran(false) {
  setTitleF(ScreenName::romDetection());

  // SEL:Writes once a run has taken the bus (_executeOnce()).
  const __FlashStringHelper* buttons[] = {Hint::back()};
  setButtonItemsF(buttons, countOf(buttons));
}

void ROMDetectionConsole::_executeOnce() {
  Paging::newPage(*this);
  setProgressValue(0);
  // What the run records depends on the target and the board, as the other
  // tests' START lines say.
  logInfo(TX("ROM: START target=%S board=%S"), Globals.getTargetString(),
          Globals.getBoardRevisionString());

  BusScope bus;
  if (!bus.acquire(romDetectionWho())) {
    showBusRefused(*this, F("ROM"), TestArea::ROM);
    return;
  }
  _ran = true;
  StatusLed::working();

  // Nothing waits for a button while the bus is held: a page that fills up
  // on a small panel is cleared and the run goes on.
  setAutoClearPaging(*this);

  // Whether this takeover reads the start of the ROM as earlier ones did:
  // for the text of a set that is not recognised, below.
  const bool busTrusted = busCanaryAgrees(romDetectionWho());

  // While the bus is held, one line of progress. What it reads - the four
  // sums and the set they make - is printed once the bus is back, under the
  // verdict: printed here, auto-clear took the sums off a 128x64 panel's
  // page before the result came.
  setInk(*this, Ink::STEP);
  printText(*this, TX("Reading ROMs..."));
  uint16_t checksums[MemoryMap::ROM_SOCKETS];
  for (uint8_t socket = 0; socket < MemoryMap::ROM_SOCKETS; socket++) {
    setProgressValue((uint8_t)(10 + 20 * socket));
    checksums[socket] = Globals.rom.getChecksum(socket);
  }
  setProgressValue(85);
  const __FlashStringHelper* romType = Globals.rom.identifyROM();
  printLine(*this, TX(" done"));

  bus.release();
  // The checksums are read, not watched: a full page waits for a button.
  setPagingMode(PAGING_WAIT_BUTTON);
  setProgressValue(100);

  // Three results. The ROMs are a set the library knows. Or nothing drives
  // the bus in the ROM area, which is a fault and has nothing to do with the
  // ROMs. Or the ROMs are there and not in the table, which says nothing
  // about them being faulty: a version the table lacks reads the same way as
  // a set with one bad chip.
  const TestOutcome outcome =
      romType != nullptr ? TestOutcome::PASS
      : Detection::romChecksumsOfOneValue(checksums[0], checksums[1], checksums[2], checksums[3])
          ? TestOutcome::FAIL
          : TestOutcome::INCONCLUSIVE;

  // The verdict before the text - the LED, the menu's mark, the evidence and
  // the RESULT line: a full page waits for a button, and they would wait
  // with it. For the diagnosis: each area against the sets that are known.
  // Sums of a takeover that is not to be trusted are not held against a ROM.
  keepOutcome(TestArea::ROM, outcome);
  bool kept = true;
  if (busTrusted) {
    Probes::Findings findings;
    findings.clear();
    ProbeEvidence::ofRom(checksums, findings);
    SwapCheck::noteRomAreasLost(Globals.getSwap(), findings);
    kept = Globals.recordEvidence(findings, romDetectionWho(), TestArea::ROM);
  }
  // The checksums are what a report of an unrecognised set needs.
  // A FAIL says what the screen says; a set not recognised by a takeover
  // the canary does not trust says so, as the screen does.
  const __FlashStringHelper* type = romType != nullptr ? romType : F("-");
  const __FlashStringHelper* why = F("");
  if (outcome == TestOutcome::FAIL) {
    why = F(" no ROM answers");
  } else if (outcome == TestOutcome::INCONCLUSIVE && !busTrusted) {
    why = F(", ROM canary");
  }
  logByOutcome(outcome, TX("ROM: RESULT %S type=%S A=%04X B=%04X C=%04X D=%04X%S"),
               Text::outcomeWord(outcome), type, checksums[0], checksums[1], checksums[2],
               checksums[3], why);

  // Then the screen: the verdict first (conventions 2.1), the set it found
  // and what that means, then the sums it was found by.
  printVerdict(*this, outcome);
  const __FlashStringHelper* value = outcome == TestOutcome::PASS   ? romType
                                     : outcome == TestOutcome::FAIL ? F("no ROM answers")
                                                                    : F("not recognised");
  _printRomType(value, inkOf(outcome));
  setTextInk(*this);
  if (outcome == TestOutcome::FAIL) {
    printWrapped(*this, TX("Every address reads the same value."));
    printWrapped(*this, Text::isModelIOn());
    printWrapped(*this, TX("Then run this again."));
  } else if (outcome == TestOutcome::INCONCLUSIVE && !busTrusted) {
    // It is known that this takeover went wrong, or the one before it.
    printWrapped(*this, busUnreliableText());
  } else if (outcome == TestOutcome::INCONCLUSIVE) {
    printWrapped(*this, TX("Run this again: a takeover of the bus can go wrong. If the checksums "
                           "repeat, the ROMs are a version that is not in the table, or a ROM "
                           "chip or an address line is at fault."));
  }
  if (!kept) {
    printWrappedIn(*this, Ink::WARN, Text::notKeptForDiagnosis());
  }

  // The checksum of each of the four ROM sockets, A to D, with the addresses
  // it covers: "ROM A 0000-0FFF: 0xAE5D", without "0x" where that would not
  // fit (ConsoleFit::romSumPrefixed()).
  const bool prefixed = ConsoleFit::romSumPrefixed(consoleColumns());
  for (uint8_t socket = 0; socket < MemoryMap::ROM_SOCKETS; socket++) {
    const uint16_t start = Globals.rom.getROMStartAddress(socket);
    setTextInk(*this);
    printRomSocket(*this, socket, start, (uint16_t)(start + Globals.rom.getROMLength(socket) - 1));
    print(F(": "));
    setInk(*this, Ink::DATA);
    printRomSum(*this, checksums[socket], prefixed);
    println();
  }

  println();
  printPrompt(*this, TX("SELECT: does the ROM ignore writes? (3 bytes, put back)"));
  printWrapped(*this, Text::pressMenuForBack());
  const __FlashStringHelper* buttons[] = {Hint::back(), F("SEL:Writes")};
  setButtonItemsF(buttons, countOf(buttons));
}

void ROMDetectionConsole::close() {
  closeLedOff(*this);
}

// "ROM Type: " and the set's name, or why there is none, in `ink`: on one
// line where the two fit, the value on a line of its own under the label
// where they do not - a set's name is up to 21 characters
// (ConsoleFit::fitsOnLine(), valueIndent()).
void ROMDetectionConsole::_printRomType(const __FlashStringHelper* value, uint16_t ink) {
  printLabel(*this, TX("ROM Type: "), ink);
  const uint8_t columns = consoleColumns();
  const uint8_t length = (uint8_t)strlen_P((PGM_P)value);
  if (!ConsoleFit::fitsOnLine(columns, (uint16_t)(ConsoleFit::ROM_TYPE_LABEL + length))) {
    println();
    for (uint8_t indent = ConsoleFit::valueIndent(columns, length); indent != 0; indent--) {
      print(' ');
    }
  }
  println(value);
}

Screen* ROMDetectionConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    if (Screen* back = backToDiagnosis()) {
      return back;
    }
    return makeScreen<ROMMenu>();
  }
  if ((action & BUTTON_SELECT) && _ran && pressIsDeliberate()) {
    _checkWrites();
  }

  return nullptr;
}

// Three writes, one in each ROM area, and what they changed: nothing, on a
// ROM or an empty socket (Detection::romWritesKept()). A few bus cycles, so
// it runs here rather than from loop(). Through Model1Io, whose writes
// WriteGuard.h holds to the blocks they may reach.
//
// Shown, not judged: where the bus is refused it is said, and the run's
// verdict stands - its RESULT line, its LED and the mark beside its row.
void ROMDetectionConsole::_checkWrites() {
  BusScope bus;
  if (!bus.acquire(romDetectionWho())) {
    logWarn(TX("ROM: write check not run, bus not available"));
    println();
    printBusRefused(*this);
    M1Shield.display();
    return;
  }
  Model1Io io;
  const uint8_t changed = Detection::romWritesKept(io);  // bit n: area n kept what was written
  bus.release();
  println();
  printLabel(*this, TX("Writes to the ROM: "), changed == 0 ? Ink::VALUE : Ink::WARN);
  printLine(*this, changed == 0 ? TX("ignored") : TX("kept, memory answers"));
  M1Shield.display();
  logInfo(TX("ROM: writes ignored A=%u B=%u C=%u (shown, not judged)"),
          (changed & 1) == 0 ? 1u : 0u, (changed & 2) == 0 ? 1u : 0u, (changed & 4) == 0 ? 1u : 0u);
}
