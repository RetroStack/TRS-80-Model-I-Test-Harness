// The RAM test suite on the Expansion Interface's own memory, 8000-FFFF
// (RAMTestSuiteConsole, TestArea::EI_RAM), with a Model I on the cable or
// without one. Exp Interface > EI RAM.
//
// DRAM > DRAM Tests starts at 4000, where the main board's memory is. With
// an interface alone nothing is there, and every pass would fail before the
// interface's chips are reached. This one starts where they are.
//
// Which of the two banks it tests is asked, not set: the introduction takes
// the bus for a moment and looks where memory answers (EiChecks.h; two
// cells of each bank are written and put back). A bank that answers is
// tested. Where neither does, both are - whoever presses RIGHT then says
// there is memory, and the run shows what it finds.
//
// The chips are named as DRAM > DRAM Tests names them, and what the run
// finds goes to the parts ledger bit by bit.

#include <Arduino.h>
#include <Model1.h>

#include "../../BusIo.h"
#include "../../BusScope.h"
#include "../../ConsoleStyle.h"
#include "../../EiChecks.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../common/RAMTestSuiteConsole.h"

void RAMTestSuiteConsole::_introEi() {
  _beginIntro();

  bool answers[EiChecks::BANKS] = {false, false};
  {
    BusScope bus;
    if (!bus.acquire(_screenName())) {
      showBusRefused(*this, F("EI RAM"));
      _cannotStart();
      return;
    }
    Model1Io io;  // what EiChecks::memoryAnswers runs on
    for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
      answers[bank] = EiChecks::memoryAnswers(io, EiChecks::bankStart(bank));
    }
  }

  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    printHex(*this, EiChecks::bankStart(bank), 4);
    setInk(*this, answers[bank] ? Ink::VALUE : Ink::WARN);
    printLine(*this, answers[bank] ? TX(": memory answers") : TX(": nothing answers"));
    setTextInk(*this);
  }
  // A bank that does not answer is shown as a warning, and logged as one.
  const __FlashStringHelper* format = F("EI RAM: memory answers at 8000=%u C000=%u");
  logByOutcome(answers[0] && answers[1] ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE, format,
               answers[0], answers[1]);

  // The banks that answer; where neither does, both.
  const bool both = answers[0] == answers[1];
  _eiFirstBank = (uint8_t)(both || answers[0] ? 0 : 1);
  _eiBankCount = (uint8_t)(both ? EiChecks::BANKS : 1);
  if (!answers[0] && !answers[1]) {
    printWrappedIn(*this, Ink::WARN,
                   TX("No memory answers. RIGHT tests both banks all the same: without "
                      "memory every pass fails."));
    setTextInk(*this);
  }

  // What is about to be tested.
  const uint16_t start = EiChecks::bankStart(_eiFirstBank);
  printText(*this, TX("EI RAM "));
  printRange(*this, start, (uint16_t)(start + (uint16_t)(_eiBankCount * RamTests::BANK_BYTES - 1)));
  print(F(", "));
  _printPasses();
  printIcReferences(dramBanks() + EiChecks::FIRST_BANK + _eiFirstBank, _eiBankCount);
  println();

  _printStartPrompt();
}

void RAMTestSuiteConsole::_runEi() {
  runSpecializedTest(EiChecks::bankStart(_eiFirstBank),
                     (uint32_t)_eiBankCount * RamTests::BANK_BYTES,
                     dramBanks() + EiChecks::FIRST_BANK + _eiFirstBank, _eiBankCount);
}
