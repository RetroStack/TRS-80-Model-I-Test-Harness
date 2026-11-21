#include "./RAMTestSuiteConsole.h"

#include <Arduino.h>
#include <Model1.h>

#include "../../BusScope.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../RamTests.h"
#include "../../StatusLed.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"

// What the algorithms in RamTests.h run on here: the Model I through the
// library, one progress dot on the console for every phase, and each wrong
// byte counted in the bank it was found in.
struct RAMTestSuiteConsole::Io {
  explicit Io(RAMTestSuiteConsole& console)
      : _console(console),
        _tested(console._testedBits),
        _start(console._rangeStart),
        _totals(console._bankTotals) {}

  uint8_t read(uint16_t address) {
    return Model1.readMemory(address);
  }
  void write(uint16_t address, uint8_t value) {
    Model1.writeMemory(address, value);
  }
  uint8_t testedBits() const {
    return _tested;
  }
  void fault(uint16_t address, uint8_t diff) {
    _totals.add(RamTests::bankOf(_start, address), diff);
  }
  void step() {
    _console.print('.');
  }
  void pause(uint32_t ms) {
    delay(ms);
  }

 private:
  Print& _console;
  uint8_t _tested;  // the bits that are memory in the range under test
  uint16_t _start;
  RamTests::BankTotals& _totals;
};

RAMTestSuiteConsole::RAMTestSuiteConsole(const __FlashStringHelper* title) : ConsoleScreen() {
  _testedBits = 0xFF;
  _rangeStart = 0;
  _bankTotals.clear();

  setTitleF(title);

  const __FlashStringHelper* buttons[] = {Hint::back()};
  setButtonItemsF(buttons, countOf(buttons));
}

void RAMTestSuiteConsole::_beginIntro() {
  cls();
  setInk(*this, Ink::TEXT);
}

void RAMTestSuiteConsole::_printNoticeAndWait(const __FlashStringHelper* overwrites,
                                              const __FlashStringHelper* starting) {
  setInk(*this, Ink::WARN);
  println(overwrites);
  println(powerCycleNotice());
  println();

  setInk(*this, Ink::MAGENTA);
  println(starting);
  println();

  delay(5000);  // time to read the notice above; no button is read meanwhile
  cls();
}

void RAMTestSuiteConsole::close() {
  // Turn off LED indicator when leaving the screen
  StatusLed::off();

  // Call parent implementation
  ConsoleScreen::close();
}

void RAMTestSuiteConsole::runSpecializedTest(uint16_t start, uint32_t length,
                                             const RamBankInfo* banks, uint8_t bankCount,
                                             uint8_t testedBits) {
  _runAndEvaluate(start, length, banks, bankCount, testedBits);
}

void RAMTestSuiteConsole::printIcReferences(const RamBankInfo* banks, uint8_t bankCount) {
  for (uint8_t bank = 0; bank < bankCount; bank++) {
    if (bankCount > 1) {
      print((const __FlashStringHelper*)banks[bank].board);
      print(F(": "));
    } else {
      print(F("IC References: "));
    }
    for (uint8_t b = 0; b < 8; b++) {
      if (b > 0) {
        print(',');
      }
      print((const __FlashStringHelper*)banks[bank].ics[b]);
    }
    println();
  }
}

namespace {

// What a pass is called, by algorithm (RamTests::Algorithm).
const uint8_t RAM_ALGORITHM_NAME_SIZE = 19;
const char RAM_ALGORITHM_NAMES[RamTests::ALGORITHM_COUNT][RAM_ALGORITHM_NAME_SIZE] PROGMEM = {
    "Repeated Write", "Repeated Read",    "Checkerboard",       "Walking Ones",
    "Walking Zeros",  "March C-",         "Moving Inversion",   "March SS",
    "March LA",       "Read Destructive", "Address Uniqueness", "Retention",
};

}  // namespace

// The line a pass begins with: its name and what it is run with, as in
// "Checkerboard inverted" or "Read Destructive 0xAA x5". The dots of its
// progress and its result follow on the same line, which is why the names
// are short: 40 characters is what a 240-pixel panel shows.
void RAMTestSuiteConsole::_printPassHeader(const RamTests::Pass& pass) {
  setInk(*this, Ink::STEP);
  print((const __FlashStringHelper*)RAM_ALGORITHM_NAMES[(uint8_t)pass.algorithm]);
  switch (pass.algorithm) {
    case RamTests::Algorithm::REPEATED_WRITE:
    case RamTests::Algorithm::REPEATED_READ:
    case RamTests::Algorithm::CHECKERBOARD:
      print(pass.argument != 0 ? F(" normal") : F(" inverted"));
      break;
    case RamTests::Algorithm::MOVING_INVERSION:
    case RamTests::Algorithm::ADDRESS_UNIQUENESS:
    case RamTests::Algorithm::RETENTION:
    case RamTests::Algorithm::READ_DESTRUCTIVE:
      print(F(" 0x"));
      printHex(*this, pass.argument, 2);
      if (pass.algorithm == RamTests::Algorithm::READ_DESTRUCTIVE) {
        print(F(" x"));
        print(RamTests::READ_DESTRUCTIVE_READS);
      }
      break;
    default:
      break;
  }
  print(' ');
  setInk(*this, Ink::TEXT);
}

// One pass of the suite (RamTests::PASSES) on the range.
RamTests::Result RAMTestSuiteConsole::_runPass(uint8_t index, uint16_t start, uint16_t length) {
  _printPassHeader(RamTests::passAt(index));

  Io io(*this);
  const RamTests::Result result = RamTests::runPass(io, index, start, length);

  // What the pass found, on its own line: the dots are where it is read.
  const TestOutcome outcome = outcomeOf(result.totalErrors != 0);
  setInk(*this, inkOf(outcome));
  print(' ');
  print(Text::outcomeWord(outcome));
  if (outcome == TestOutcome::FAIL) {
    print(F(" ("));
    print(result.totalErrors);
    print(')');
  }
  println();
  setInk(*this, Ink::TEXT);

  return result;
}

void RAMTestSuiteConsole::_runAndEvaluate(uint16_t start, uint32_t requestedLength,
                                          const RamBankInfo* banks, uint8_t bankCount,
                                          uint8_t testedBits) {
  _testedBits = testedBits;
  _rangeStart = start;
  _bankTotals.clear();

  // Every algorithm writes the whole range, so a range that must not be
  // written is refused before the bus is taken.
  const MemoryMap::RangeCheck check = MemoryMap::checkTestRange(start, requestedLength);
  if (check != MemoryMap::RangeCheck::Ok) {
    setInk(*this, Ink::FAIL);
    println(F("ERROR: test range refused"));
    if (check == MemoryMap::RangeCheck::Empty) {
      println(F("Length is 0"));
    } else if (check == MemoryMap::RangeCheck::PastEnd) {
      println(F("Range runs past FFFF"));
    } else {
      println(F("Range touches 37E0-37FF"));
    }
    Globals.logger.errF(F("RAM test refused: start=%04X length=%lu reason=%d"), start,
                        (unsigned long)requestedLength, (int)check);
    return;
  }
  const uint16_t length = (uint16_t)requestedLength;  // fits once the check has passed

  BusScope bus;
  if (!bus.acquire(F("RAM test"))) {
    setInk(*this, Ink::FAIL);
    println(busRefusedText());
    return;
  }
  StatusLed::working();
  setInk(*this, Ink::TEXT);

  // The per-bit totals are kept per bank in _bankTotals, filled in as the
  // algorithms report each wrong byte. Only the overall count is added up here.
  uint32_t totalErrorsOverall = 0;
  for (uint8_t pass = 0; pass < RamTests::PASS_COUNT; pass++) {
    setProgressValue((uint8_t)(5 + 5 * pass));  // 5% before the first pass, 95% before the last
    totalErrorsOverall += _runPass(pass, start, length).totalErrors;
  }
  setProgressValue(100);

  // All reads and writes are done: give the bus back before the summary,
  // which can wait at a paging prompt.
  bus.release();

  const TestOutcome outcome = outcomeOf(totalErrorsOverall != 0);

  // The result first, and what it is the result of: the introduction with
  // the range was cleared when the run began.
  cls();
  printVerdict(*this, F("RESULT"), outcome);
  printHex(*this, start, 4);
  print('-');
  printHex(*this, (uint16_t)(start + (length - 1)), 4);
  print(F(", "));
  print(RamTests::PASS_COUNT);
  println(F(" passes"));

  // One block per bank that was tested, each with its own IC names: bit 3 of
  // the first bank and bit 3 of the second are different chips on different
  // boards.
  uint8_t banksTested = RamTests::bankCount(length);
  if (banksTested > bankCount) {
    banksTested = bankCount;
  }
  bool everyBitWrong = false;  // in some bank, every tested bit has errors
  for (uint8_t bank = 0; bank < banksTested; bank++) {
    if (banksTested > 1) {
      const uint16_t first = (uint16_t)(start + bank * RamTests::BANK_BYTES);
      setInk(*this, Ink::STEP);
      print((const __FlashStringHelper*)banks[bank].board);
      print(' ');
      printHex(*this, first, 4);
      print('-');
      printHex(*this, (uint16_t)(first + RamTests::BANK_BYTES - 1), 4);
      println();
    }
    bool allWrong = true;
    for (uint8_t b = 0; b < 8; b++) {
      setInk(*this, Ink::TEXT);
      print(F("Bit "));
      print(b);
      print(F(" ("));
      print((const __FlashStringHelper*)banks[bank].ics[b]);
      print(F("): "));
      if ((_testedBits & (1 << b)) == 0) {
        // Not memory in this range, so not compared and not counted.
        setInk(*this, Ink::WARN);
        println(F("n/a (not tested)"));
        continue;
      }
      const uint32_t errors = _bankTotals.bitErrors[bank][b];
      if (errors == 0) {
        allWrong = false;
      }
      setInk(*this, inkOf(outcomeOf(errors != 0)));
      println(errors);
    }
    everyBitWrong = everyBitWrong || allWrong;
  }
  setInk(*this, Ink::TEXT);

  // One wrong read is counted once here and once for each of its wrong bits
  // above. A cell that is bad is read wrong by most of the passes, so this
  // is not a number of bad cells.
  print(F("Wrong reads: "));
  setInk(*this, inkOf(outcome));
  println(totalErrorsOverall);
  setInk(*this, Ink::TEXT);

  if (outcome == TestOutcome::FAIL) {
    if (everyBitWrong) {
      // Eight chips do not fail together. What they share does.
      println(F("Every bit has errors: is the Model I"));
      println(F("on, the connector seated? Then the"));
      println(F("address lines, RAS*, CAS* and MUX."));
    } else {
      println(F("Check the ICs with a count above."));
    }
  }

  setInk(*this, Ink::WARN);
  println(powerCycleNotice());
  setInk(*this, Ink::TEXT);
  println(Text::pressMenuForBack());

  StatusLed::show(outcome);
}
