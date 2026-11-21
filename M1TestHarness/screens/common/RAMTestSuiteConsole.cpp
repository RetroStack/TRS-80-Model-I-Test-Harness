#include "./RAMTestSuiteConsole.h"

#include <Arduino.h>
#include <Model1.h>

#include "../../BusScope.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../RamTests.h"
#include "../../StatusLed.h"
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

  const __FlashStringHelper* buttons[] = {F("M:Menu")};
  setButtonItemsF(buttons, countOf(buttons));
}

void RAMTestSuiteConsole::_printBanner(const __FlashStringHelper* banner) {
  cls();
  setInk(*this, Ink::TEXT);
  println(banner);
  println();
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

RamTests::Result RAMTestSuiteConsole::_runRepeatedWriteTest(uint16_t start, uint16_t length,
                                                            bool toggleStart) {
  setInk(*this, Ink::STEP);
  print(F("Repeated Write Test"));
  setInk(*this, Ink::TEXT);
  if (toggleStart) {
    print(F("(normal)"));
  } else {
    print(F("(inverted)"));
  }

  Io io(*this);
  const RamTests::Result result = RamTests::repeatedWrite(io, start, length, toggleStart);
  println();

  return result;
}

RamTests::Result RAMTestSuiteConsole::_runRepeatedReadTest(uint16_t start, uint16_t length,
                                                           bool toggleStart) {
  setInk(*this, Ink::STEP);
  print(F("Repeated Read Test"));
  setInk(*this, Ink::TEXT);
  if (toggleStart) {
    print(F("(normal)"));
  } else {
    print(F("(inverted)"));
  }

  Io io(*this);
  const RamTests::Result result = RamTests::repeatedRead(io, start, length, toggleStart);
  println();

  return result;
}

RamTests::Result RAMTestSuiteConsole::_runCheckerboardTest(uint16_t start, uint16_t length,
                                                           bool toggleStart) {
  setInk(*this, Ink::STEP);
  print(F("Checkerboard Test"));
  setInk(*this, Ink::TEXT);
  if (toggleStart) {
    print(F("(normal)"));
  } else {
    print(F("(inverted)"));
  }

  Io io(*this);
  const RamTests::Result result = RamTests::checkerboard(io, start, length, toggleStart);
  println();

  return result;
}

RamTests::Result RAMTestSuiteConsole::_runWalkingOnesTest(uint16_t start, uint16_t length) {
  setInk(*this, Ink::STEP);
  print(F("Walking Ones Test"));
  setInk(*this, Ink::TEXT);

  Io io(*this);
  const RamTests::Result result = RamTests::walkingBit(io, start, length, true);
  println();

  return result;
}

RamTests::Result RAMTestSuiteConsole::_runWalkingZerosTest(uint16_t start, uint16_t length) {
  setInk(*this, Ink::STEP);
  print(F("Walking Zeros Test"));
  setInk(*this, Ink::TEXT);

  Io io(*this);
  const RamTests::Result result = RamTests::walkingBit(io, start, length, false);
  println();

  return result;
}

RamTests::Result RAMTestSuiteConsole::_runMarchCTest(uint16_t start, uint16_t length) {
  setInk(*this, Ink::STEP);
  print(F("March C- Test"));
  setInk(*this, Ink::TEXT);

  Io io(*this);
  const RamTests::Result result = RamTests::marchC(io, start, length);
  println();

  return result;
}

RamTests::Result RAMTestSuiteConsole::_runMovingInversionTest(uint16_t start, uint16_t length,
                                                              uint8_t pattern) {
  setInk(*this, Ink::STEP);
  print(F("Moving Inversion Test (0x"));
  print(pattern, HEX);
  print(F(")"));
  setInk(*this, Ink::TEXT);

  Io io(*this);
  const RamTests::Result result = RamTests::movingInversion(io, start, length, pattern);
  println();

  return result;
}

RamTests::Result RAMTestSuiteConsole::_runRetentionTest(uint16_t start, uint16_t length,
                                                        uint8_t pattern, uint32_t delayMs,
                                                        uint8_t repeatDelay) {
  setInk(*this, Ink::STEP);
  print(F("Retention Test (0x"));
  print(pattern, HEX);
  print(F(")"));
  setInk(*this, Ink::TEXT);

  Io io(*this);
  const RamTests::Result result =
      RamTests::retention(io, start, length, pattern, delayMs, repeatDelay);
  println();

  return result;
}

RamTests::Result RAMTestSuiteConsole::_runMarchSSTest(uint16_t start, uint16_t length) {
  setInk(*this, Ink::STEP);
  print(F("March SS Test"));
  setInk(*this, Ink::TEXT);

  Io io(*this);
  const RamTests::Result result = RamTests::marchSS(io, start, length);
  println();

  return result;
}

RamTests::Result RAMTestSuiteConsole::_runMarchLATest(uint16_t start, uint16_t length) {
  setInk(*this, Ink::STEP);
  print(F("March LA Test"));
  setInk(*this, Ink::TEXT);

  Io io(*this);
  const RamTests::Result result = RamTests::marchLA(io, start, length);
  println();

  return result;
}

RamTests::Result RAMTestSuiteConsole::_runReadDestructiveTest(uint16_t start, uint16_t length,
                                                              uint8_t pattern, uint8_t numReads) {
  setInk(*this, Ink::STEP);
  print(F("Read Destructive Fault Test (pattern 0x"));
  print(pattern, HEX);
  print(F(", reads: "));
  print(numReads);
  print(F(")"));
  setInk(*this, Ink::TEXT);

  Io io(*this);
  const RamTests::Result result = RamTests::readDestructive(io, start, length, pattern, numReads);
  println();

  return result;
}

RamTests::Result RAMTestSuiteConsole::_runAddressUniquenessTest(uint16_t start, uint16_t length,
                                                                uint8_t pattern) {
  setInk(*this, Ink::STEP);
  print(F("Address Uniqueness Test (XOR pattern 0x"));
  print(pattern, HEX);
  print(F(")"));
  setInk(*this, Ink::TEXT);

  Io io(*this);
  const RamTests::Result result = RamTests::addressUniqueness(io, start, length, pattern);
  println();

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
  auto add = [&](const RamTests::Result& result) { totalErrorsOverall += result.totalErrors; };

  setProgressValue(5);
  // Basic write tests
  add(_runRepeatedWriteTest(start, length, true));

  setProgressValue(10);
  add(_runRepeatedWriteTest(start, length, false));

  setProgressValue(15);
  // Read tests
  add(_runRepeatedReadTest(start, length, true));

  setProgressValue(20);
  add(_runRepeatedReadTest(start, length, false));

  setProgressValue(25);
  // Pattern tests
  add(_runCheckerboardTest(start, length, true));

  setProgressValue(30);
  add(_runCheckerboardTest(start, length, false));

  setProgressValue(35);
  // Walking bit tests
  add(_runWalkingOnesTest(start, length));

  setProgressValue(40);
  add(_runWalkingZerosTest(start, length));

  setProgressValue(45);
  // March tests (algorithmic)
  add(_runMarchCTest(start, length));

  setProgressValue(50);
  // Moving inversion tests
  add(_runMovingInversionTest(start, length, 0x00));

  setProgressValue(55);
  add(_runMovingInversionTest(start, length, 0x55));

  setProgressValue(60);
  // Was random(0, 255): with no randomSeed() anywhere in the tree this
  // produced the same fixed value on every boot, and never 0xFF. A third
  // fixed pattern is both reproducible and genuinely distinct from the
  // 0x00 and 0x55 runs above.
  add(_runMovingInversionTest(start, length, 0xAA));

  setProgressValue(65);
  // Advanced march tests
  add(_runMarchSSTest(start, length));

  setProgressValue(70);
  add(_runMarchLATest(start, length));

  setProgressValue(75);
  // Destructive/stress tests
  add(_runReadDestructiveTest(start, length, 0xAA, 5));

  setProgressValue(80);
  add(_runReadDestructiveTest(start, length, 0x55, 5));

  setProgressValue(85);
  // Address uniqueness tests
  add(_runAddressUniquenessTest(start, length, 0x55));

  setProgressValue(90);
  add(_runAddressUniquenessTest(start, length, 0xAA));

  setProgressValue(95);
  // Final retention test
  add(_runRetentionTest(start, length, 0xFF, 1000, 5));

  setProgressValue(100);

  // All reads and writes are done: give the bus back before the summary,
  // which can wait at a paging prompt.
  bus.release();

  cls();
  println(F("--- Summary ---"));

  // One block per bank that was tested, each with its own IC names: bit 3 of
  // the first bank and bit 3 of the second are different chips on different
  // boards.
  uint8_t banksTested = RamTests::bankCount(length);
  if (banksTested > bankCount) {
    banksTested = bankCount;
  }
  for (uint8_t bank = 0; bank < banksTested; bank++) {
    if (banksTested > 1) {
      const uint16_t first = (uint16_t)(start + bank * RamTests::BANK_BYTES);
      setInk(*this, Ink::STEP);
      print((const __FlashStringHelper*)banks[bank].board);
      print(' ');
      print(first, HEX);
      print('-');
      println((uint16_t)(first + RamTests::BANK_BYTES - 1), HEX);
    }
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
        setInk(*this, Ink::PASS);
      } else {
        setInk(*this, Ink::FAIL);
      }
      println(errors);
    }
  }
  setInk(*this, Ink::TEXT);

  print(F("Total Errors: "));
  if (totalErrorsOverall == 0) {
    setInk(*this, Ink::PASS);
  } else {
    setInk(*this, Ink::FAIL);
  }
  println(totalErrorsOverall);

  setInk(*this, Ink::WARN);
  println(powerCycleNotice());
  setInk(*this, Ink::TEXT);

  // Final LED status indication based on test results
  StatusLed::show(outcomeOf(totalErrorsOverall != 0));
}
