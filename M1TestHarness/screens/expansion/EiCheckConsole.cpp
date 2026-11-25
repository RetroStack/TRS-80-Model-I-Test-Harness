#include "./EiCheckConsole.h"

#include <Arduino.h>
#include <Model1.h>
#include <Model1LowLevel.h>

#include "../../BusScope.h"
#include "../../ConsoleStyle.h"
#include "../../ControlLines.h"
#include "../../CountOf.h"
#include "../../EiChecks.h"
#include "../../ProbeEvidence.h"
#include "../../ScreenFactory.h"
#include "../../StatusLed.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../dram/DRAMTestSuiteConsole.h"
#include "./ExpansionMenu.h"

namespace {

void printVerdict(ConsoleScreen& console, const __FlashStringHelper* what, bool passed) {
  setInk(console, Ink::TEXT);
  console.print(what);
  setInk(console, passed ? Ink::PASS : Ink::FAIL);
  console.println(passed ? F("PASS") : F("FAIL"));
}

void printStatus(ConsoleScreen& console, const __FlashStringHelper* what,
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
struct EiCheckConsole::Io {
  uint8_t read(uint16_t address) {
    return Model1.readMemory(address);
  }
  void write(uint16_t address, uint8_t value) {
    Model1.writeMemory(address, value);
  }
  void pause(uint32_t ms) {
    delay(ms);
  }
  uint32_t millis() const {
    return ::millis();
  }
  // What an undriven data line reads next: see the same call in
  // HardwareDetectionConsole.cpp.
  void pull(uint8_t value) {
    const uint8_t oldSREG = SREG;
    noInterrupts();
    Model1LowLevel::writeDataBus(value);
    Model1LowLevel::configWriteDataBus(0xFF);
    Model1LowLevel::configWriteDataBus(0x00);
    SREG = oldSREG;
  }
  bool intLow() {
    return ControlLines::read(ControlLine::INT) == LOW;
  }
};

EiCheckConsole::EiCheckConsole() : ConsoleScreen() {
  setTitleF(F("EI Check"));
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
  if (!bus.acquire(F("EI check"))) {
    setInk(*this, Ink::FAIL);
    println(busRefusedText());
    Globals.logger.errF(F("EI: RESULT SKIPPED bus not available"));
    StatusLed::show(TestOutcome::INCONCLUSIVE);
    setInk(*this, Ink::TEXT);
    printWrapped(*this, Text::pressMenuForBack());
    return;
  }
  const bool trusted = busCanaryAgrees(F("EI check"));

  // INT* is read with the Mega's own pull-up on: with no Model I nothing
  // else pulls the line up, and next to the Model I's resistor it does no
  // harm.
  ControlLines::release(ControlLine::INT);
  ControlLines::write(ControlLine::INT, HIGH);

  Io io;
  Probes::Findings findings;
  findings.clear();
  EiChecks::Clock clock;
  EiChecks::checkClock(io, clock);
  EiChecks::note(clock, findings);
  EiChecks::Bank banks[EiChecks::BANKS];
  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    EiChecks::checkBank(io, bank, banks[bank], findings);
  }
  const EiChecks::Status printer = EiChecks::statusAt(io, EiChecks::PRINTER);
  const EiChecks::Status floppy = EiChecks::statusAt(io, EiChecks::FLOPPY);

  ControlLines::release(ControlLine::INT);
  bus.release();

  // The clock.
  const EiChecks::Rate rate = EiChecks::rateOf(clock.ticks);
  printVerdict(*this, F("Clock bit clears on a read  "), clock.clears);
  printVerdict(*this, F("and is set within 30 ms     "), clock.sets);
  printVerdict(*this, F("The same at 37F0            "), clock.mirror);
  if (clock.keptAsked) {
    printVerdict(*this, F("Kept by 37E4, 37E8, 37EC    "), clock.kept);
  }
  printVerdict(*this, F("INT* low when it asks       "), clock.intFollows);
  printVerdict(*this, F("INT* let go by the read     "), clock.intReleased);
  setInk(*this, Ink::TEXT);
  print(F("Asks "));
  setInk(*this, Ink::VALUE);
  print(clock.ticks);
  setInk(*this, Ink::TEXT);
  print(F(" times a second: "));
  setInk(*this, rate == EiChecks::Rate::RIGHT ? Ink::PASS : Ink::FAIL);
  println(rate == EiChecks::Rate::RIGHT    ? F("PASS")
          : rate == EiChecks::Rate::NONE   ? F("never")
          : rate == EiChecks::Rate::ALWAYS ? F("INT* is held")
                                           : F("not 40"));
  Globals.logger.infoF(
      F("EI: clock clears=%u sets=%u mirror=%u kept=%u/%u intFollows=%u intReleased=%u ticks=%u"),
      clock.clears, clock.sets, clock.mirror, clock.kept, clock.keptAsked, clock.intFollows,
      clock.intReleased, clock.ticks);

  // The RAM, bank by bank, with the chips of the bits that are wrong.
  bool ramFailed = false;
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
      println(F("PASS"));
    } else {
      setInk(*this, Ink::FAIL);
      print(F("FAIL"));
      for (uint8_t bit = 0; bit < 8; bit++) {
        if ((banks[bank].wrong & (1 << bit)) != 0) {
          char ic[sizeof(names[bank].ics[bit])];
          memcpy_P(ic, names[bank].ics[bit], sizeof(ic));
          print(' ');
          print(ic);
        }
      }
      println();
    }
    ramFailed = ramFailed || banks[bank].wrong != 0;
    Globals.logger.infoF(F("EI: RAM %04X answers=%u wrongBits=%02X"), EiChecks::bankStart(bank),
                         banks[bank].answers, banks[bank].wrong);
  }

  // Shown, not judged.
  printStatus(*this, F("Printer 37E8: "), printer);
  printStatus(*this, F("Floppy 37EC: "), floppy);
  Globals.logger.infoF(F("EI: printer 37E8=%02X driven=%02X, floppy 37EC=%02X driven=%02X (shown, "
                         "not judged)"),
                       printer.value, printer.driven, floppy.value, floppy.driven);

  // For the ledger - where the takeover holds, and where there is an
  // interface to speak of: on a target without one this is no finding
  // about a part.
  const bool kept = trusted && Target::hasExpansionInterface(Globals.getTarget());
  if (kept) {
    Globals.recordEvidence(findings, F("EI check"), TestArea::EI_CHECK);
  } else {
    Globals.logger.warnF(F("EI: not kept for the ledger (%S)"),
                         trusted ? F("the target has no Expansion Interface") : F("ROM canary"));
  }

  const bool failed = !EiChecks::passed(clock) || ramFailed;
  const TestOutcome outcome = !trusted ? TestOutcome::INCONCLUSIVE : outcomeOf(failed);
  Globals.setLastOutcome(TestArea::EI_CHECK, outcome);
  StatusLed::show(outcome);

  println();
  setInk(*this, inkOf(outcome));
  print(F("RESULT: "));
  println(Text::outcomeWord(outcome));
  setInk(*this, Ink::TEXT);
  Probes::Set passedProbes = findings.ran;
  for (uint8_t i = 0; i < Probes::Set::BYTES; i++) {
    passedProbes.bits[i] = (uint8_t)(passedProbes.bits[i] & ~findings.failed.bits[i]);
  }
  const bool silent = ProbeEvidence::interfaceSilent(passedProbes, findings.failed);
  if (silent) {
    printWrapped(*this, F("Nothing answers. Is the interface on the cable, and does it have "
                          "power? It has a supply of its own."));
  } else if (!trusted) {
    println(busUnreliableText());
  } else if (failed && kept) {
    printWrapped(*this, F("Diagnosis in the main menu names the parts."));
  }
  if (!kept && trusted) {
    setInk(*this, Ink::WARN);
    printWrapped(*this, F("Not kept for Diagnosis: the target that is set has no Expansion "
                          "Interface."));
  }

  // The smallest panels have no footer to say so.
  setInk(*this, Ink::TEXT);
  printWrapped(*this, Text::pressMenuForBack());

  if (outcome == TestOutcome::PASS) {
    Globals.logger.infoF(F("EI: RESULT PASS ticks=%u"), clock.ticks);
  } else if (outcome == TestOutcome::INCONCLUSIVE) {
    Globals.logger.warnF(F("EI: RESULT INCONCLUSIVE, ROM canary"));
  } else {
    Globals.logger.errF(F("EI: RESULT FAIL%S"), silent ? F(" nothing answers") : F(""));
  }
}

Screen* EiCheckConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    StatusLed::off();
    return makeScreen<ExpansionMenu>();
  }
  return nullptr;
}
