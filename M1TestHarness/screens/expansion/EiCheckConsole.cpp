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
#include "../../EiAliases.h"
#include "../../EiChecks.h"
#include "../../EiWrites.h"
#include "../../IntRise.h"
#include "../../ProbeEvidence.h"
#include "../../Rs232Check.h"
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

// And EI Writes.
const __FlashStringHelper* eiWritesWho() {
  return F("EI Writes");
}

const char EI_WRITES_AGAIN[] PROGMEM = "RIGHT again to start";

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

EiCheckConsole::EiCheckConsole(Mode mode, bool plug) : ConsoleScreen(), _mode(mode), _plug(plug) {
  if (mode == Mode::ASK) {
    setTitleF(ScreenName::eiWrites());
    const __FlashStringHelper* buttons[] = {Hint::back(), F("RT:Run"), F("SEL:Plug")};
    setButtonItemsF(buttons, countOf(buttons));
    return;
  }
  setTitleF(mode == Mode::WRITES ? ScreenName::eiWrites() : ScreenName::eiCheck());
  const __FlashStringHelper* buttons[] = {Hint::back()};
  setButtonItemsF(buttons, countOf(buttons));
}

void EiCheckConsole::_executeOnce() {
  if (_mode == Mode::ASK) {
    _showAsk();
  } else if (_mode == Mode::WRITES) {
    _runWrites();
  } else {
    _runCheck();
  }
}

// EI Writes, before anything is written: what will be, what to do first.
void EiCheckConsole::_showAsk() {
  setPagingMode(PAGING_WAIT_BUTTON);
  cls();
  setInk(*this, Ink::STEP);
  printWrapped(*this, F("EI Writes: writes to the interface"));
  setInk(*this, Ink::TEXT);
  printWrapped(*this, F("Writes the floppy controller's registers and selects each drive in turn: "
                        "a drive's motor runs about 3 s. With the loopback plug, the printer "
                        "port too."));
  setInk(*this, Ink::WARN);
  printWrapped(*this, F("Take any disks out of the drives. Unplug a printer."));
  setInk(*this, Ink::TEXT);
  printWrapped(*this, F("Plug on J4: pins 3-21, 5-23, 7-25, 9-28."));
  print(F("Plug fitted: "));
  setInk(*this, Ink::VALUE);
  println(_plug ? F("yes") : F("no"));
  setInk(*this, Ink::PROMPT);
  printWrapped(*this, F("SELECT: plug yes/no. RIGHT twice: start. MENU: back."));
}

// EI Writes, agreed to: the read checks as the gate, then the writes
// (EiWrites.h), with the bus held about seven seconds.
void EiCheckConsole::_runWrites() {
  cls();
  setInk(*this, Ink::STEP);
  println(F("Expansion Interface: writes"));
  StatusLed::working();
  Globals.logger.infoF(F("EI Writes: START plug=%u target=%S"), _plug ? 1u : 0u,
                       Globals.getTargetString());

  BusScope bus;
  if (!bus.acquire(eiWritesWho())) {
    showBusRefused(*this, F("EI Writes"));
    Globals.clearLastOutcome(TestArea::EI_WRITES);
    return;
  }
  const bool trusted = busCanaryAgrees(eiWritesWho());
  ControlLines::releaseWithPullUp(ControlLine::INT, true);
  Io io;
  EiChecks::Clock clock;
  IntRise::Settled<Io> settled = {io};
  EiChecks::checkClock(settled, clock);
  const bool answers = EiChecks::passed(clock);
  EiWrites::Result result;
  const bool ran = trusted && answers;
  if (ran) {
    EiWrites::run(io, _plug, result);
  }
  ControlLines::release(ControlLine::INT);
  bus.release();
  setPagingMode(PAGING_WAIT_BUTTON);

  if (!ran) {
    Globals.setLastOutcome(TestArea::EI_WRITES, TestOutcome::INCONCLUSIVE);
    StatusLed::show(TestOutcome::INCONCLUSIVE);
    printVerdict(*this, F("RESULT"), TestOutcome::INCONCLUSIVE);
    setInk(*this, Ink::TEXT);
    if (!trusted) {
      printWrapped(*this, busUnreliableText());
      Globals.logger.warnF(F("EI Writes: RESULT INCONCLUSIVE, ROM canary: nothing written"));
    } else {
      printWrapped(*this, F("The interface's clock does not answer as EI Check wants it: run "
                            "EI Check. Nothing was written."));
      Globals.logger.warnF(
          F("EI Writes: RESULT INCONCLUSIVE, the read checks fail: nothing "
            "written"));
    }
    printWrapped(*this, Text::pressMenuForBack());
    return;
  }

  const bool registersFailed = result.walked && (result.badBits != 0 || !result.apart ||
                                                 !result.busyClears || !result.writesApart);
  const bool drivesFailed = result.drives != 0x0F || !result.cassetteApart;
  const bool printerFailed = result.printerSeen && result.printerBits != 0x0F;
  const bool motorFailed = !result.motorHolds || !result.motorReleases;
  const bool failed =
      !result.statusDriven || registersFailed || drivesFailed || printerFailed || motorFailed;
  const TestOutcome outcome = outcomeOf(failed);
  Globals.setLastOutcome(TestArea::EI_WRITES, outcome);
  StatusLed::show(outcome);

  eiPrintCheck(*this, F("Controller idle, not ready  "), result.statusDriven);
  Globals.logger.infoF(F("EI Writes: controller statusDriven=%u refused=%u"),
                       result.statusDriven ? 1u : 0u, result.refused ? 1u : 0u);
  if (result.refused) {
    setInk(*this, Ink::WARN);
    printWrapped(*this, F("Its registers were not written: it says READY with no drive "
                          "selected, or it does not answer."));
  } else {
    eiPrintCheck(*this, F("Registers, bits 0-3 (Z50)   "), (result.badBits & 0x0F) == 0);
    eiPrintCheck(*this, F("Registers, bits 4-7 (Z51)   "), (result.badBits & 0xF0) == 0);
    eiPrintCheck(*this, F("Three registers apart       "), result.apart);
    eiPrintCheck(*this, F("Idle after Force Interrupt  "), result.busyClears);
    eiPrintCheck(*this, F("Writes there select no drive"), result.writesApart);
    Globals.logger.infoF(F("EI Writes: registers badBits=%02X apart=%u idle=%u writesApart=%u"),
                         result.badBits, result.apart ? 1u : 0u, result.busyClears ? 1u : 0u,
                         result.writesApart ? 1u : 0u);
  }
  for (uint8_t drive = 0; drive < EiWrites::DRIVES; drive++) {
    char label[29];
    strcpy_P(label, PSTR("Drive 0 selected: READY     "));
    label[6] = (char)('0' + drive);
    setInk(*this, Ink::TEXT);
    print(label);
    const bool passed = (result.drives & (1 << drive)) != 0;
    setInk(*this, passed ? Ink::PASS : Ink::FAIL);
    println(Text::outcomeWord(outcomeOf(!passed)));
  }
  eiPrintCheck(*this, F("37E4 leaves the drive       "), result.cassetteApart);
  Globals.logger.infoF(F("EI Writes: drives=%X cassetteApart=%u"), result.drives,
                       result.cassetteApart ? 1u : 0u);
  if (result.printerAsked && result.printerSeen) {
    eiPrintCheck(*this, F("Printer port, through plug  "), result.printerBits == 0x0F);
  } else if (result.printerAsked) {
    setInk(*this, Ink::WARN);
    printWrapped(*this, F("Printer port: no loopback plug seen."));
  }
  Globals.logger.infoF(F("EI Writes: printer asked=%u seen=%u bits=%X"),
                       result.printerAsked ? 1u : 0u, result.printerSeen ? 1u : 0u,
                       result.printerBits);
  eiPrintCheck(*this, F("Motor timer holds 1.5 s     "), result.motorHolds);
  eiPrintCheck(*this, F("and lets go within 5 s      "), result.motorReleases);
  setInk(*this, Ink::TEXT);
  print(F("Motor timer: "));
  setInk(*this, Ink::VALUE);
  print(result.motorMs);
  setInk(*this, Ink::TEXT);
  println(F(" ms"));
  Globals.logger.infoF(F("EI Writes: motor holds=%u releases=%u ms=%u"),
                       result.motorHolds ? 1u : 0u, result.motorReleases ? 1u : 0u, result.motorMs);

  println();
  printVerdict(*this, F("RESULT"), outcome);
  setInk(*this, Ink::TEXT);
  printWrapped(*this, Text::pressMenuForBack());
  if (outcome == TestOutcome::PASS) {
    Globals.logger.infoF(F("EI Writes: RESULT PASS motor=%ums"), result.motorMs);
  } else {
    Globals.logger.errF(
        F("EI Writes: RESULT FAIL controller=%S registers=%S drives=%S "
          "printer=%S motor=%S"),
        Text::outcomeWord(outcomeOf(!result.statusDriven)),
        Text::outcomeWord(outcomeOf(registersFailed)), Text::outcomeWord(outcomeOf(drivesFailed)),
        Text::outcomeWord(outcomeOf(printerFailed)), Text::outcomeWord(outcomeOf(motorFailed)));
  }

  // For the ledger: the run went ahead only where the takeover holds.
  Probes::Findings findings;
  findings.clear();
  EiWrites::note(result, findings);
  Globals.recordEvidence(findings, eiWritesWho(), TestArea::EI_WRITES);
}

void EiCheckConsole::_runCheck() {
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
  // The RS-232 card, in IN cycles only: shown, not judged (Rs232Check.h).
  Rs232Check::Result rs232;
  Rs232Check::read(io, rs232);
  // 37E1-37E3 answer as 37E0: shown, not judged (EiAliases.h).
  const uint8_t aliases = EiAliases::check(io);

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
    eiPrintCheck(*this, F("Kept by 3FE0, 77E0, B7E0    "), clock.highLines);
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
        "intReleased=%u ticks=%u highLines=%u");
  if (clockPassed) {
    Globals.logger.infoF(clockFormat, clock.clears, clock.sets, clock.mirror, clock.kept,
                         clock.keptAsked, clock.decoded, clock.intFollows, clock.intReleased,
                         clock.ticks, clock.highLines);
  } else {
    Globals.logger.errF(clockFormat, clock.clears, clock.sets, clock.mirror, clock.kept,
                        clock.keptAsked, clock.decoded, clock.intFollows, clock.intReleased,
                        clock.ticks, clock.highLines);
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
  const Rs232Check::Verdict card = Rs232Check::verdictOf(rs232);
  setInk(*this, Ink::TEXT);
  print(F("37E1-37E3 as 37E0: "));
  setInk(*this, aliases == EiAliases::ALL ? Ink::VALUE : Ink::WARN);
  println(aliases == EiAliases::ALL ? F("yes") : F("no"));
  Globals.logger.infoF(F("EI: aliases 37E1-37E3 answered=%X of 7"), aliases);
  setInk(*this, Ink::TEXT);
  print(F("RS-232 E8-EB: "));
  setInk(*this, card == Rs232Check::Verdict::ODDLY ? Ink::WARN : Ink::VALUE);
  println(card == Rs232Check::Verdict::NO_CARD   ? F("no card")
          : card == Rs232Check::Verdict::ANSWERS ? F("a card answers")
                                                 : F("answers oddly"));
  const Rs232Check::Port* ports = rs232.ports;
  Globals.logger.infoF(
      F("EI: RS-232 %S E8=%02X/%02X E9=%02X/%02X EA=%02X/%02X EB=%02X/%02X "
        "EC-EF driven=%02X"),
      card == Rs232Check::Verdict::NO_CARD   ? F("none")
      : card == Rs232Check::Verdict::ANSWERS ? F("card")
                                             : F("odd"),
      ports[0].value, ports[0].driven, ports[1].value, ports[1].driven, ports[2].value,
      ports[2].driven, ports[3].value, ports[3].driven,
      (uint8_t)(ports[4].driven | ports[5].driven | ports[6].driven | ports[7].driven));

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
  if (_mode == Mode::ASK && !(action & BUTTON_MENU)) {
    if (action & BUTTON_SELECT) {
      Globals.logger.infoF(F("EI Writes: plug fitted=%u"), _plug ? 0u : 1u);
      return makeScreen<EiCheckConsole>(Mode::ASK, !_plug);
    }
    if (action & RIGHT_ANY) {
      const uint32_t now = millis();
      const bool asked = _start.isOpen(now);
      if (asked && !pressIsDeliberate()) {
        return nullptr;  // the stick that asked, still held: it does not answer
      }
      if (!asked) {
        _start.arm(now);
        Globals.logger.infoF(F("EI Writes: asked, press RIGHT again to start"));
        notifyIfShown(*this, (const __FlashStringHelper*)EI_WRITES_AGAIN, ConfirmWindow::WINDOW_MS);
        if (isSmallDisplay()) {  // a notification is not drawn there
          setInk(*this, Ink::PROMPT);
          println((const __FlashStringHelper*)EI_WRITES_AGAIN);
        }
        return nullptr;
      }
      _start.close();
      return makeScreen<EiCheckConsole>(Mode::WRITES, _plug);
    }
    return nullptr;
  }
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
