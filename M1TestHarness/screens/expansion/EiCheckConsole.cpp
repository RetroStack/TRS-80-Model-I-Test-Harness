#include "./EiCheckConsole.h"

#include <Arduino.h>
#include <Model1.h>
#include <Model1LowLevel.h>

#include "../../BusIo.h"
#include "../../BusScope.h"
#include "../../ConsoleFit.h"
#include "../../ConsoleStyle.h"
#include "../../ControlLines.h"
#include "../../CountOf.h"
#include "../../EiChecks.h"
#include "../../IntRise.h"
#include "../../ProbeEvidence.h"
#include "../../ScreenFactory.h"
#include "../../StatusLed.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "../diagnosis/DiagnosisConsole.h"
#include "../dram/DRAMTestSuiteConsole.h"
#include "./ExpansionMenu.h"

// EiChecks.h, a source of the fault tables, keeps the addresses of the
// interface's registers; they are in its I/O block (memory_map.h).
static_assert(EiChecks::STATUS == MemoryMap::EI_IO_FIRST &&
                  EiChecks::STATUS_MIRROR <= MemoryMap::EI_IO_LAST &&
                  EiChecks::NO_REGISTER <= MemoryMap::EI_IO_LAST &&
                  EiChecks::PRINTER <= MemoryMap::EI_IO_LAST &&
                  EiChecks::FLOPPY <= MemoryMap::EI_IO_LAST,
              "the interface's registers are in its I/O block");

namespace {

// What the bus, the canary and the ledger call this check.
const __FlashStringHelper* eiCheckWho() {
  return F("EI check");
}

}  // namespace

namespace {

// One check's line: what it is, PASS or FAIL. Not a verdict (printVerdict(),
// Texts.h).
void eiPrintCheck(ConsoleScreen& console, const __FlashStringHelper* what, bool passed) {
  setInk(console, Ink::TEXT);
  if (ConsoleFit::eiRowOnOneLine(consoleColumns())) {
    console.print(what);
  } else {
    printWrapped(console, what);  // the label alone, the word under it
    console.print(F("  "));
  }
  setInk(console, passed ? Ink::PASS : Ink::FAIL);
  console.println(passed ? Text::outcomeWord(TestOutcome::PASS)
                         : Text::outcomeWord(TestOutcome::FAIL));
}

void eiPrintStatus(ConsoleScreen& console, const __FlashStringHelper* what,
                   const EiChecks::Status& status) {
  setInk(console, Ink::TEXT);
  console.print(what);
  setInk(console, Ink::DATA);
  printHex(console, status.value, 2);
  setInk(console, Ink::TEXT);
  console.print(F(" driven "));
  printHex(console, status.driven, 2);
  console.println();
}

}  // namespace

// The interface through the library.
struct EiCheckConsole::Io : Model1Io {};

EiCheckConsole::EiCheckConsole() : ConsoleScreen() {
  setTitleF(ScreenName::eiCheck());
  const __FlashStringHelper* buttons[] = {Hint::back()};
  setButtonItemsF(buttons, countOf(buttons));
}

void EiCheckConsole::_executeOnce() {
  cls();
  setInk(*this, Ink::STEP);
  println(F("Expansion Interface: clock, INT*, RAM"));
  StatusLed::working();
  Globals.logger.infoF(F("EI: START target=%S"), Globals.getTargetString());

  BusScope bus;
  if (!bus.acquire(eiCheckWho())) {
    showBusRefused(*this, F("EI"));
    Globals.clearLastOutcome(TestArea::EI_CHECK);
    return;
  }
  const bool trusted = busCanaryAgrees(eiCheckWho());

  // INT* is read with the Mega's own pull-up on: with no Model I nothing
  // else pulls the line up, and next to the Model I's resistor it does no
  // harm.
  ControlLines::releaseWithPullUp(ControlLine::INT, true);

  Io io;
  Probes::Findings findings;
  findings.clear();
  EiChecks::Clock clock;
  // INT* read once it has had time to rise (IntRise.h).
  IntRise::Settled<Io> settled = {io};
  EiChecks::checkClock(settled, clock);
  EiChecks::note(clock, findings);
  EiChecks::Bank banks[EiChecks::BANKS];
  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    EiChecks::checkBank(io, bank, banks[bank], findings);
  }
  const EiChecks::Status printer = EiChecks::statusAt(io, EiChecks::PRINTER);
  // 37E0 before 37EC: reading the floppy controller's status answers its
  // request, bit 6 here. Read after the count, the clearing of the clock's
  // bit that comes with it does not matter.
  const EiChecks::Status requests = EiChecks::statusAt(io, EiChecks::STATUS);
  const EiChecks::Status floppy = EiChecks::statusAt(io, EiChecks::FLOPPY);

  ControlLines::release(ControlLine::INT);
  bus.release();
  // The checks are read, not watched: a full page waits for a button.
  setPagingMode(PAGING_WAIT_BUTTON);

  // The verdict first, on the LED and in the menu's mark: a full page of
  // results waits for a button, and they would wait with it.
  const bool clockPassed = EiChecks::passed(clock);
  bool ramFailed = false;
  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    ramFailed = ramFailed || banks[bank].wrong != 0;
  }
  const bool failed = !clockPassed || ramFailed;
  const TestOutcome outcome = !trusted ? TestOutcome::INCONCLUSIVE : outcomeOf(failed);
  Globals.setLastOutcome(TestArea::EI_CHECK, outcome);
  StatusLed::show(outcome);

  // The clock.
  const EiChecks::Rate rate = EiChecks::rateOf(clock.ticks);
  eiPrintCheck(*this, F("Clock bit clears on a read  "), clock.clears);
  eiPrintCheck(*this, F("and is set within 30 ms     "), clock.sets);
  eiPrintCheck(*this, F("The same at 37F0            "), clock.mirror);
  if (clock.keptAsked) {
    eiPrintCheck(*this, F("Kept by 37E4, 37E8, 37EC    "), clock.kept);
    eiPrintCheck(*this, F("Kept by 37C0 to 17E0        "), clock.decoded);
  }
  eiPrintCheck(*this, F("INT* low when it asks       "), clock.intFollows);
  eiPrintCheck(*this, F("INT* let go by the read     "), clock.intReleased);
  setInk(*this, Ink::TEXT);
  print(F("Asks "));
  setInk(*this, Ink::VALUE);
  print(clock.ticks);
  setInk(*this, Ink::TEXT);
  print(F(" times a second: "));
  setInk(*this, rate == EiChecks::Rate::RIGHT ? Ink::PASS : Ink::FAIL);
  println(rate == EiChecks::Rate::RIGHT    ? Text::outcomeWord(TestOutcome::PASS)
          : rate == EiChecks::Rate::NONE   ? F("never")
          : rate == EiChecks::Rate::ALWAYS ? F("INT* is held")
                                           : F("not 40"));
  // A line that is held, and the floppy controller asking on it.
  const uint8_t FLOPPY_ASKS = 0x40;
  if (rate == EiChecks::Rate::ALWAYS && (requests.driven & requests.value & FLOPPY_ASKS) != 0) {
    setInk(*this, Ink::TEXT);
    printWrapped(*this, F("The floppy controller asks (bit 6 of 37E0)."), 2);
  }
  // At the level of what the screen shows: a clock that fails is an error.
  const __FlashStringHelper* clockFormat =
      F("EI: clock clears=%u sets=%u mirror=%u kept=%u/%u decoded=%u intFollows=%u "
        "intReleased=%u ticks=%u");
  if (clockPassed) {
    Globals.logger.infoF(clockFormat, clock.clears, clock.sets, clock.mirror, clock.kept,
                         clock.keptAsked, clock.decoded, clock.intFollows, clock.intReleased,
                         clock.ticks);
  } else {
    Globals.logger.errF(clockFormat, clock.clears, clock.sets, clock.mirror, clock.kept,
                        clock.keptAsked, clock.decoded, clock.intFollows, clock.intReleased,
                        clock.ticks);
  }

  // The RAM, bank by bank, with the chips of the bits that are wrong.
  const RamBankInfo* names = DRAMTestSuiteConsole::banks() + EiChecks::FIRST_BANK;
  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    setInk(*this, Ink::TEXT);
    print(F("RAM "));
    printHex(*this, EiChecks::bankStart(bank), 4);
    print(F(": "));
    if (!banks[bank].answers) {
      println(F("nothing answers"));
    } else if (banks[bank].wrong == 0) {
      setInk(*this, Ink::PASS);
      println(Text::outcomeWord(TestOutcome::PASS));
    } else {
      setInk(*this, Ink::FAIL);
      print(Text::outcomeWord(TestOutcome::FAIL));
      // The chips of the wrong bits, for the screen and the log alike.
      char ics[8 * sizeof(names[bank].ics[0]) + 1];
      uint8_t used = 0;
      for (uint8_t bit = 0; bit < 8; bit++) {
        if ((banks[bank].wrong & (1 << bit)) != 0) {
          char ic[sizeof(names[bank].ics[bit])];
          memcpy_P(ic, names[bank].ics[bit], sizeof(ic));
          print(' ');
          print(ic);
          ics[used++] = ' ';
          for (uint8_t c = 0; c < sizeof(ic) - 1 && ic[c] != '\0'; c++) {
            ics[used++] = ic[c];
          }
        }
      }
      ics[used] = '\0';
      println();
      Globals.logger.errF(F("EI: RAM %04X answers=%u wrongBits=%02X%s"), EiChecks::bankStart(bank),
                          banks[bank].answers, banks[bank].wrong, ics);
    }
    if (banks[bank].wrong == 0) {
      Globals.logger.infoF(F("EI: RAM %04X answers=%u wrongBits=%02X"), EiChecks::bankStart(bank),
                           banks[bank].answers, banks[bank].wrong);
    }
  }

  // Shown, not judged.
  eiPrintStatus(*this, F("Printer 37E8: "), printer);
  eiPrintStatus(*this, F("Floppy 37EC: "), floppy);
  eiPrintStatus(*this, F("Requests 37E0: "), requests);
  Globals.logger.infoF(F("EI: printer 37E8=%02X driven=%02X, floppy 37EC=%02X driven=%02X, "
                         "requests 37E0=%02X driven=%02X (shown, not judged)"),
                       printer.value, printer.driven, floppy.value, floppy.driven, requests.value,
                       requests.driven);

  // For the ledger - where the takeover holds, and where there is an
  // interface to speak of: on a target without one this is no finding
  // about a part (GlobalsClass::keepsEvidenceOf).
  bool kept = false;
  if (trusted) {
    kept = Globals.recordEvidence(findings, eiCheckWho(), TestArea::EI_CHECK);
  } else {
    Globals.logger.warnF(F("EI: not kept for the ledger (ROM canary)"));
  }

  println();
  printVerdict(*this, F("RESULT"), outcome);
  setInk(*this, Ink::TEXT);
  Probes::Set passedProbes = findings.ran;
  passedProbes.remove(findings.failed);
  const bool silent = ProbeEvidence::interfaceSilent(passedProbes, findings.failed);
  if (silent) {
    printWrapped(*this, F("Nothing answers. Is the interface on the cable, and does it have "
                          "power? It has a supply of its own."));
  } else if (!trusted) {
    printWrapped(*this, busUnreliableText());
  } else if (failed && kept) {
    printWrapped(*this, Text::diagnosisNamesParts());
  }
  if (!kept && trusted) {
    setInk(*this, Ink::WARN);
    printWrapped(*this, Text::notKeptForDiagnosis());
  }

  // The smallest panels have no footer to say so.
  setInk(*this, Ink::TEXT);
  printWrapped(*this, Text::pressMenuForBack());

  if (outcome == TestOutcome::PASS) {
    Globals.logger.infoF(F("EI: RESULT PASS ticks=%u"), clock.ticks);
  } else if (outcome == TestOutcome::INCONCLUSIVE) {
    Globals.logger.warnF(F("EI: RESULT INCONCLUSIVE, ROM canary"));
  } else {
    Globals.logger.errF(
        F("EI: RESULT FAIL clock=%S ram=%S%S"), Text::outcomeWord(outcomeOf(!clockPassed)),
        Text::outcomeWord(outcomeOf(ramFailed)), silent ? F(" nothing answers") : F(""));
  }
}

Screen* EiCheckConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    if (Screen* back = backToDiagnosis()) {
      return back;
    }
    return makeScreen<ExpansionMenu>();
  }
  return nullptr;
}

void EiCheckConsole::close() {
  StatusLed::off();
  ConsoleScreen::close();
}
