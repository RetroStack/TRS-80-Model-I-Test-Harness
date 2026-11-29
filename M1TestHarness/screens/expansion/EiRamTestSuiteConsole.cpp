#include "./EiRamTestSuiteConsole.h"

#include <Arduino.h>
#include <Model1.h>

#include "../../BusScope.h"
#include "../../ConsoleStyle.h"
#include "../../EiChecks.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../dram/DRAMTestSuiteConsole.h"
#include "./ExpansionMenu.h"

// What EiChecks::memoryAnswers runs on.
struct EiRamTestSuiteConsole::Io {
  uint8_t read(uint16_t address) {
    return Model1.readMemory(address);
  }
  void write(uint16_t address, uint8_t value) {
    Model1.writeMemory(address, value);
  }
};

EiRamTestSuiteConsole::EiRamTestSuiteConsole(RamTests::PassSet passes)
    : RAMTestSuiteConsole(passes == RamTests::ALL_PASSES ? F("EI RAM") : F("EI Single"),
                          F("EI RAM"), TestArea::EI_RAM, passes),
      _firstBank(0),
      _bankCount(EiChecks::BANKS) {}

void EiRamTestSuiteConsole::_executeOnce() {
  _beginIntro();

  bool answers[EiChecks::BANKS] = {false, false};
  {
    BusScope bus;
    if (!bus.acquire(F("EI RAM"))) {
      showBusRefused(*this, F("EI RAM"));
      _cannotStart();
      return;
    }
    Io io;
    for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
      answers[bank] = EiChecks::memoryAnswers(io, EiChecks::bankStart(bank));
    }
  }

  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    printHex(*this, EiChecks::bankStart(bank), 4);
    setInk(*this, answers[bank] ? Ink::VALUE : Ink::WARN);
    println(answers[bank] ? F(": memory answers") : F(": nothing answers"));
    setInk(*this, Ink::TEXT);
  }
  // A bank that does not answer is shown as a warning, and logged as one.
  if (answers[0] && answers[1]) {
    Globals.logger.infoF(F("EI RAM: memory answers at 8000=%u C000=%u"), answers[0], answers[1]);
  } else {
    Globals.logger.warnF(F("EI RAM: memory answers at 8000=%u C000=%u"), answers[0], answers[1]);
  }

  // The banks that answer; where neither does, both.
  const bool both = answers[0] == answers[1];
  _firstBank = (uint8_t)(both || answers[0] ? 0 : 1);
  _bankCount = (uint8_t)(both ? EiChecks::BANKS : 1);
  if (!answers[0] && !answers[1]) {
    setInk(*this, Ink::WARN);
    printWrapped(*this, F("No memory answers. RIGHT tests both banks all the same: without "
                          "memory every pass fails."));
    setInk(*this, Ink::TEXT);
  }

  // What is about to be tested.
  const uint16_t start = EiChecks::bankStart(_firstBank);
  print(F("EI RAM "));
  printHex(*this, start, 4);
  print('-');
  printHex(*this, (uint16_t)(start + (uint16_t)(_bankCount * RamTests::BANK_BYTES - 1)), 4);
  print(F(", "));
  _printPasses();
  printIcReferences(DRAMTestSuiteConsole::banks() + EiChecks::FIRST_BANK + _firstBank, _bankCount);
  println();

  _printStartPrompt(F("This test overwrites the tested RAM."));
}

void EiRamTestSuiteConsole::_runSuite() {
  runSpecializedTest(EiChecks::bankStart(_firstBank), (uint32_t)_bankCount * RamTests::BANK_BYTES,
                     DRAMTestSuiteConsole::banks() + EiChecks::FIRST_BANK + _firstBank, _bankCount);
}

Screen* EiRamTestSuiteConsole::_makeParentScreen() {
  return makeScreen<ExpansionMenu>();
}
