#include "./EiCheckConsole.h"

#include <Arduino.h>
#include <Model1.h>
#include <Model1LowLevel.h>

#include "../../BusIo.h"
#include "../../BusScope.h"
#include "../../Buttons.h"
#include "../../ConsoleAccess.h"
#include "../../ConsoleFit.h"
#include "../../ConsoleStyle.h"
#include "../../ControlLines.h"
#include "../../CountOf.h"
#include "../../EiAliases.h"
#include "../../EiChecks.h"
#include "../../EiWrites.h"
#include "../../HeldLineGate.h"
#include "../../HeldLines.h"
#include "../../IntRise.h"
#include "../../ProbeEvidence.h"
#include "../../Rs232Check.h"
#include "../../ScreenFactory.h"
#include "../../StatusLed.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "../common/RAMTestSuiteConsole.h"
#include "../diagnosis/DiagnosisConsole.h"
#include "./ExpansionMenu.h"

// EiChecks.h, a source of the fault tables, keeps the addresses of the
// interface's registers; they are in its I/O block (memory_map.h).
static_assert(EiChecks::STATUS == MemoryMap::EI_IO_FIRST &&
                  EiChecks::STATUS_MIRROR <= MemoryMap::EI_IO_LAST &&
                  EiChecks::NO_REGISTER <= MemoryMap::EI_IO_LAST &&
                  EiChecks::PRINTER <= MemoryMap::EI_IO_LAST &&
                  EiChecks::FLOPPY <= MemoryMap::EI_IO_LAST,
              "the interface's registers are in its I/O block");

// The texts below that name a duration or a rate, held to the constants of
// the checks (EiChecks.h and EiWrites.h, which are only read here).
static_assert(EiChecks::TICK_WAIT_MS == 30, "the clock's line says 'set within 30 ms'");
static_assert(EiChecks::RATE_WINDOW_MS == 1000 && EiChecks::RATE == 40,
              "the clock's line says 'times a second' and 'not 40'");
static_assert(EiWrites::MOTOR_HOLDS_MS == 1500, "the motor timer's line says 'holds 1.5 s'");
static_assert(EiWrites::MOTOR_RELEASES_MS == 5000,
              "the motor timer's line says 'lets go within 5 s'");

namespace {

// What the bus, the canary and the ledger call this check.
const __FlashStringHelper* eiCheckWho() {
  return F("EI check");
}

// And EI Writes.
const __FlashStringHelper* eiWritesWho() {
  return F("EI Writes");
}

// A notification, which a longer text would not fit on a 240-pixel panel; the
// log line says it in full.
const char EI_WRITES_AGAIN[] PROGMEM = "RIGHT again: start";
static_assert(fitsNotification(sizeof(EI_WRITES_AGAIN)), "a notification (Texts.h)");

}  // namespace

namespace {

// One check's line: what it is, PASS or FAIL. Not a verdict (printVerdict(),
// Texts.h).
void eiPrintCheck(ConsoleScreen& console, PackedText what, bool passed) {
  setTextInk(console);
  if (ConsoleFit::eiRowOnOneLine(consoleColumns())) {
    printText(console, what);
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
  setTextInk(console);
  console.print(what);
  setInk(console, Ink::DATA);
  printHex(console, status.value, 2);
  setTextInk(console);
  printText(console, TX(" driven "));
  printHex(console, status.driven, 2);
  console.println();
}

// The chips of the bits of a bank that are wrong, for the log and the screen
// alike: " Z1 Z2", each name after a space.
const uint8_t EI_CHIPS_SIZE = 8 * sizeof(RamBankInfo::ics[0]) + 1;
void eiWrongChips(RamBanks names, uint8_t bank, uint8_t wrong, char* ics) {
  uint8_t used = 0;
  for (uint8_t bit = 0; bit < 8; bit++) {
    if ((wrong & (1 << bit)) != 0) {
      char ic[sizeof(RamBankInfo::ics[0])];
      memcpy_P(ic, RamIcNames::bankAt(names, bank)->ics[bit], sizeof(ic));
      ics[used++] = ' ';
      for (uint8_t c = 0; c < sizeof(ic) - 1 && ic[c] != '\0'; c++) {
        ics[used++] = ic[c];
      }
    }
  }
  ics[used] = '\0';
}

// A bank of the interface's RAM in the log, with the chips of the bits that
// are wrong. Out of line, as eiPrintBank() below and eiLogWrites(): the run
// logs all before it prints, and in its frame, past the reach of the AVR's
// short loads, each value read twice cost a few hundred bytes of flash.
__attribute__((noinline)) void eiLogBank(RamBanks names, uint8_t bank,
                                         const EiChecks::Bank& found) {
  if (found.wrong == 0) {
    logInfo(TX("EI: RAM %04X answers=%u wrongBits=%02X"), EiChecks::bankStart(bank), found.answers,
            found.wrong);
    return;
  }
  char ics[EI_CHIPS_SIZE];
  eiWrongChips(names, bank, found.wrong, ics);
  logErr(TX("EI: RAM %04X answers=%u wrongBits=%02X%s"), EiChecks::bankStart(bank), found.answers,
         found.wrong, ics);
}

// And on the screen.
__attribute__((noinline)) void eiPrintBank(ConsoleScreen& console, RamBanks names, uint8_t bank,
                                           const EiChecks::Bank& found) {
  setTextInk(console);
  printText(console, TX("RAM "));
  printHex(console, EiChecks::bankStart(bank), 4);
  console.print(F(": "));
  if (!found.answers) {
    printLine(console, TX("nothing answers"));
  } else if (found.wrong == 0) {
    setInk(console, Ink::PASS);
    console.println(Text::outcomeWord(TestOutcome::PASS));
  } else {
    setInk(console, Ink::FAIL);
    console.print(Text::outcomeWord(TestOutcome::FAIL));
    char ics[EI_CHIPS_SIZE];
    eiWrongChips(names, bank, found.wrong, ics);
    console.println(ics);
  }
}

// EI Writes' lines in the log, its RESULT and its evidence last, before the
// run prints them (out of line: eiLogBank() says why).
__attribute__((noinline)) void eiLogWrites(const EiWrites::Result& result, TestOutcome outcome,
                                           bool registersFailed, bool drivesFailed,
                                           bool printerFailed, bool motorFailed) {
  logInfo(TX("EI Writes: controller statusDriven=%u refused=%u"), result.statusDriven ? 1u : 0u,
          result.refused ? 1u : 0u);
  if (!result.refused) {
    logInfo(TX("EI Writes: registers badBits=%02X apart=%u idle=%u writesApart=%u"), result.badBits,
            result.apart ? 1u : 0u, result.busyClears ? 1u : 0u, result.writesApart ? 1u : 0u);
  }
  logInfo(TX("EI Writes: drives=%X cassetteApart=%u"), result.drives,
          result.cassetteApart ? 1u : 0u);
  logInfo(TX("EI Writes: printer asked=%u seen=%u bits=%X"), result.printerAsked ? 1u : 0u,
          result.printerSeen ? 1u : 0u, result.printerBits);
  logInfo(TX("EI Writes: motor holds=%u releases=%u ms=%u"), result.motorHolds ? 1u : 0u,
          result.motorReleases ? 1u : 0u, result.motorMs);
  if (outcome == TestOutcome::PASS) {
    logInfo(TX("EI Writes: RESULT PASS motor=%ums"), result.motorMs);
  } else {
    // A check that did not run says "none", the report's word for no
    // result: the registers a controller refused, a port with no plug seen.
    const __FlashStringHelper* none = F("none");
    logErr(TX("EI Writes: RESULT FAIL controller=%S registers=%S drives=%S "
              "printer=%S motor=%S"),
           Text::outcomeWord(outcomeOf(!result.statusDriven)),
           result.walked ? Text::outcomeWord(outcomeOf(registersFailed)) : none,
           Text::outcomeWord(outcomeOf(drivesFailed)),
           result.printerSeen ? Text::outcomeWord(outcomeOf(printerFailed)) : none,
           Text::outcomeWord(outcomeOf(motorFailed)));
  }
  // For the ledger: the run went ahead only where the takeover holds.
  Probes::Findings findings;
  findings.clear();
  EiWrites::note(result, findings);
  Globals.recordEvidence(findings, eiWritesWho(), TestArea::EI_WRITES);
}

// Takes the bus for EI Check or EI Writes, unless WR* is held LOW: as the
// last Bus Check found it, or as it reads back once the bus is held and the
// library drives it HIGH. Every read at 37E0-37FF is then a write there
// (docs/constraints.md, section 14), so the run stops before its first one,
// and no second press overrides that. False when the bus is not taken: the
// screen and the log say why, the LED is off and the last result of `area`
// is cleared, as for a bus that is not available. `who` names the run to
// the bus, `tag` in its RESULT line.
bool eiTakeBus(ConsoleScreen& console, BusScope& bus, const __FlashStringHelper* who,
               const __FlashStringHelper* tag, TestArea area) {
  bool wrHeldLow = HeldLines::writeStrobeHeldLow(Globals.getHeldLines());
  if (!wrHeldLow) {
    if (!bus.acquire(who)) {
      showBusRefused(console, tag);
      Globals.clearLastOutcome(area);
      return false;
    }
    Model1Io io;
    wrHeldLow = io.wrLow();
    if (!wrHeldLow) {
      return true;
    }
    bus.release();
  }
  // No result, before the text: a full page waits for a button.
  logErr(TX("%S: RESULT SKIPPED WR* held LOW, a read at 37E0-37FF would be a write"), tag);
  Globals.clearLastOutcome(area);
  StatusLed::off();
  printLineIn(console, Ink::FAIL, TX("WR* is held LOW"));
  printWrappedIn(console, Ink::TEXT,
                 TX("Not run: each read at 37E0-37FF would be a write to the interface. Find "
                    "what holds WR*, then run Bus Check again."));
  printWrappedIn(console, Ink::TEXT, Text::pressMenuForBack());
  return false;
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
  Paging::newPage(*this);
  printWrappedIn(*this, Ink::STEP, TX("EI Writes: writes to the interface"));
  printWrappedIn(*this, Ink::TEXT,
                 TX("Writes the floppy controller's registers and selects each drive in turn: "
                    "a drive's motor runs about 3 s. With the loopback plug, the printer "
                    "port too."));
  printWrappedIn(*this, Ink::WARN, TX("Take any disks out of the drives. Unplug a printer."));
  printWrappedIn(*this, Ink::TEXT, TX("Plug on J4: pins 3-21, 5-23, 7-25, 9-28."));
  printText(*this, TX("Plug fitted: "));
  setInk(*this, Ink::VALUE);
  println(_plug ? F("yes") : F("no"));
  // The writes drive the bus for seconds, the data lines too: a line the last
  // Bus Check found held is named, and RIGHT twice is its second press
  // (HeldLineGate.h).
  char held[LineList::MAX_NAME_LENGTH + 1];
  if (HeldLineGate::heldLine(true, held)) {
    setInk(*this, Ink::WARN);
    print(held);
    printLine(*this, TX(" was found held."));  // 20 characters at most
    printWrapped(*this, TX("The writes drive it too."));
  }
  printWrappedIn(*this, Ink::PROMPT, TX("SELECT: plug yes/no. RIGHT twice: start. MENU: back."));
}

// EI Writes, agreed to: the read checks as the gate, then the writes
// (EiWrites.h), with the bus held about seven seconds.
void EiCheckConsole::_runWrites() {
  Paging::newPage(*this);
  printLineIn(*this, Ink::STEP, TX("Expansion Interface: writes"));
  StatusLed::working();
  logInfo(TX("EI Writes: START plug=%u target=%S"), _plug ? 1u : 0u, Globals.getTargetString());

  BusScope bus;
  if (!eiTakeBus(*this, bus, eiWritesWho(), F("EI Writes"), TestArea::EI_WRITES)) {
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
    // The run ends with drive 0 selected and leaves it to the motor timer to
    // clear the latch. Where the timer did not, no drive stays selected
    // after the bus goes back: 00 to 37E0, on the list as every write is.
    if (!result.motorReleases) {
      EiWrites::put(io, result, EiWrites::DRIVE_SELECT, 0x00);
    }
  }
  ControlLines::release(ControlLine::INT);
  bus.release();
  setPagingMode(PAGING_WAIT_BUTTON);

  // The verdict before the text, in every case - the menu's mark, the LED
  // and the log: a full page waits for a button, and they would wait with
  // it.
  //
  // A write EiWrites.h asked for that its own list does not have was not
  // made (EiWrites::put(), docs/constraints.md section 14): what the run
  // read after it would blame parts for a register nobody wrote. Nothing is
  // judged, and nothing goes to the ledger. No run asks for one today.
  const bool unlisted = ran && result.unlisted;
  if (!ran || unlisted) {
    Globals.setLastOutcome(TestArea::EI_WRITES, TestOutcome::INCONCLUSIVE);
    StatusLed::show(TestOutcome::INCONCLUSIVE);
    PackedText why;
    if (unlisted) {
      logWarn(TX("EI Writes: RESULT INCONCLUSIVE, a write not on the list was not made"));
      why = TX("A write that is not on the list was asked for, and not made: nothing is judged.");
    } else if (!trusted) {
      logWarn(TX("EI Writes: RESULT INCONCLUSIVE, ROM canary: nothing written"));
      why = busUnreliableText();
    } else {
      logWarn(
          TX("EI Writes: RESULT INCONCLUSIVE, the read checks fail: nothing "
             "written"));
      why =
          TX("The interface's clock does not answer as EI Check wants it: run EI Check. "
             "Nothing was written.");
    }
    printVerdict(*this, TestOutcome::INCONCLUSIVE);
    setTextInk(*this);
    printWrapped(*this, why);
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

  eiLogWrites(result, outcome, registersFailed, drivesFailed, printerFailed, motorFailed);

  // Then what was logged, on the screen.
  eiPrintCheck(*this, TX("Controller idle, not ready  "), result.statusDriven);
  if (result.refused) {
    printWrappedIn(*this, Ink::WARN,
                   TX("Its registers were not written: it says READY with no drive "
                      "selected, or it does not answer."));
  } else {
    eiPrintCheck(*this, TX("Registers, bits 0-3 (Z50)   "), (result.badBits & 0x0F) == 0);
    eiPrintCheck(*this, TX("Registers, bits 4-7 (Z51)   "), (result.badBits & 0xF0) == 0);
    eiPrintCheck(*this, TX("Three registers apart       "), result.apart);
    eiPrintCheck(*this, TX("Idle after Force Interrupt  "), result.busyClears);
    eiPrintCheck(*this, TX("Writes there select no drive"), result.writesApart);
  }
  for (uint8_t drive = 0; drive < EiWrites::DRIVES; drive++) {
    char label[29];
    strcpy_P(label, PSTR("Drive 0 selected: READY     "));
    label[6] = (char)('0' + drive);
    setTextInk(*this);
    print(label);
    const bool passed = (result.drives & (1 << drive)) != 0;
    setInk(*this, passed ? Ink::PASS : Ink::FAIL);
    println(Text::outcomeWord(outcomeOf(!passed)));
  }
  eiPrintCheck(*this, TX("37E4 leaves the drive       "), result.cassetteApart);
  if (result.printerAsked && result.printerSeen) {
    eiPrintCheck(*this, TX("Printer port, through plug  "), result.printerBits == 0x0F);
  } else if (result.printerAsked) {
    printWrappedIn(*this, Ink::WARN, TX("Printer port: no loopback plug seen."));
  }
  eiPrintCheck(*this, TX("Motor timer holds 1.5 s     "), result.motorHolds);
  eiPrintCheck(*this, TX("and lets go within 5 s      "), result.motorReleases);
  setTextInk(*this);
  printText(*this, TX("Motor timer: "));
  setInk(*this, Ink::VALUE);
  print(result.motorMs);
  printLineIn(*this, Ink::TEXT, F(" ms"));

  println();
  printVerdict(*this, outcome);
  printWrappedIn(*this, Ink::TEXT, Text::pressMenuForBack());
}

void EiCheckConsole::_runCheck() {
  Paging::newPage(*this);
  printLineIn(*this, Ink::STEP, TX("Expansion Interface: clock, INT*, RAM"));
  StatusLed::working();
  logInfo(TX("EI: START target=%S"), Globals.getTargetString());

  BusScope bus;
  if (!eiTakeBus(*this, bus, eiCheckWho(), F("EI"), TestArea::EI_CHECK)) {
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

  // Then the log, line by line, before the screen: its pages wait for a
  // button too. The clock, at the level of what the screen shows: a clock
  // that fails is an error.
  const __FlashStringHelper* clockFormat =
      F("EI: clock clears=%u sets=%u mirror=%u kept=%u/%u decoded=%u intFollows=%u "
        "intReleased=%u ticks=%u high=%u");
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
  RamBanks names = RAMTestSuiteConsole::dramBanks() + EiChecks::FIRST_BANK;
  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    eiLogBank(names, bank, banks[bank]);
  }
  // Shown, not judged.
  logInfo(TX("EI: printer 37E8=%02X driven=%02X, floppy 37EC=%02X driven=%02X, "
             "requests 37E0=%02X driven=%02X, not judged"),
          printer.value, printer.driven, floppy.value, floppy.driven, requests.value,
          requests.driven);
  logInfo(TX("EI: aliases 37E1-37E3 answered=%X of 7"), aliases);
  const Rs232Check::Verdict card = Rs232Check::verdictOf(rs232);
  const Rs232Check::Port* ports = rs232.ports;
  logInfo(TX("EI: RS-232 %S E8=%02X/%02X E9=%02X/%02X EA=%02X/%02X EB=%02X/%02X "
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
    logWarn(TX("EI: not kept for the ledger (ROM canary)"));
  }
  Probes::Set passedProbes = findings.ran;
  passedProbes.remove(findings.failed);
  const bool silent = ProbeEvidence::interfaceSilent(passedProbes, findings.failed);
  if (outcome == TestOutcome::PASS) {
    logInfo(TX("EI: RESULT PASS ticks=%u"), clock.ticks);
  } else if (outcome == TestOutcome::INCONCLUSIVE) {
    logWarn(TX("EI: RESULT INCONCLUSIVE, ROM canary"));
  } else {
    logErr(TX("EI: RESULT FAIL clock=%S ram=%S%S"), Text::outcomeWord(outcomeOf(!clockPassed)),
           Text::outcomeWord(outcomeOf(ramFailed)), silent ? F(" nothing answers") : F(""));
  }

  // The clock.
  const EiChecks::Rate rate = EiChecks::rateOf(clock.ticks);
  eiPrintCheck(*this, TX("Clock bit clears on a read  "), clock.clears);
  eiPrintCheck(*this, TX("and is set within 30 ms     "), clock.sets);
  eiPrintCheck(*this, TX("The same at 37F0            "), clock.mirror);
  if (clock.keptAsked) {
    eiPrintCheck(*this, TX("Kept by 37E4, 37E8, 37EC    "), clock.kept);
    eiPrintCheck(*this, TX("Kept by 37C0 to 17E0        "), clock.decoded);
    eiPrintCheck(*this, TX("Kept by 3FE0, 77E0, B7E0    "), clock.highLines);
  }
  eiPrintCheck(*this, TX("INT* low when it asks       "), clock.intFollows);
  eiPrintCheck(*this, TX("INT* let go by the read     "), clock.intReleased);
  setTextInk(*this);
  printText(*this, TX("Asks "));
  setInk(*this, Ink::VALUE);
  print(clock.ticks);
  setTextInk(*this);
  printText(*this, TX(" times a second: "));
  setInk(*this, rate == EiChecks::Rate::RIGHT ? Ink::PASS : Ink::FAIL);
  println(rate == EiChecks::Rate::RIGHT    ? Text::outcomeWord(TestOutcome::PASS)
          : rate == EiChecks::Rate::NONE   ? F("never")
          : rate == EiChecks::Rate::ALWAYS ? F("INT* is held")
                                           : F("not 40"));
  // A line that is held, and the floppy controller asking on it.
  const uint8_t FLOPPY_ASKS = 0x40;
  if (rate == EiChecks::Rate::ALWAYS && (requests.driven & requests.value & FLOPPY_ASKS) != 0) {
    printWrappedIn(*this, Ink::TEXT, TX("The floppy controller asks (bit 6 of 37E0)."), 2);
  }

  // The RAM, with the chips the log names.
  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    eiPrintBank(*this, names, bank, banks[bank]);
  }

  // Shown, not judged.
  eiPrintStatus(*this, F("Printer 37E8: "), printer);
  eiPrintStatus(*this, F("Floppy 37EC: "), floppy);
  eiPrintStatus(*this, F("Requests 37E0: "), requests);
  setTextInk(*this);
  printText(*this, TX("37E1-37E3 as 37E0: "));
  setInk(*this, aliases == EiAliases::ALL ? Ink::VALUE : Ink::WARN);
  println(aliases == EiAliases::ALL ? F("yes") : F("no"));
  setTextInk(*this);
  printText(*this, TX("RS-232 E8-EB: "));
  setInk(*this, card == Rs232Check::Verdict::ODDLY ? Ink::WARN : Ink::VALUE);
  println(card == Rs232Check::Verdict::NO_CARD   ? F("no card")
          : card == Rs232Check::Verdict::ANSWERS ? F("a card answers")
                                                 : F("answers oddly"));

  println();
  printVerdict(*this, outcome);
  setTextInk(*this);
  if (silent) {
    printWrapped(*this, TX("Nothing answers."));
    printWrapped(*this, Text::isInterfaceOn());
  } else if (!trusted) {
    printWrapped(*this, busUnreliableText());
  } else if (failed && kept) {
    printWrapped(*this, Text::diagnosisNamesParts());
  }
  if (!kept && trusted) {
    printWrappedIn(*this, Ink::WARN, Text::notKeptForDiagnosis());
  }

  // The smallest panels have no footer to say so.
  printWrappedIn(*this, Ink::TEXT, Text::pressMenuForBack());
}

Screen* EiCheckConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    if (Screen* back = backToDiagnosis()) {
      return back;
    }
    return makeScreen<ExpansionMenu>();
  }
  if (_mode == Mode::ASK) {
    if (action & BUTTON_SELECT) {
      logInfo(TX("EI Writes: plug fitted=%u"), _plug ? 0u : 1u);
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
        oneActionPerPress();  // the press that asked does not also answer
        logInfo(TX("EI Writes: asked, press RIGHT again to start"));
        char held[LineList::MAX_NAME_LENGTH + 1];
        if (HeldLineGate::heldLine(true, held)) {
          logWarn(TX("Bus: %s was found held, press again to drive it"), held);
        }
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
  return nullptr;
}

void EiCheckConsole::close() {
  closeLedOff(*this);
}
