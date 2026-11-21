#include "./RAMTestSuiteConsole.h"

#include <Arduino.h>
#include <M1Shield.h>
#include <Model1.h>

#include "../BusScope.h"
#include "../RamTests.h"
#include "../globals.h"
#include "../memory_map.h"

namespace {

// What the algorithms in RamTests.h run on here: the Model I through the
// library, and one progress dot on the console for every phase.
struct RamSuiteIo {
  Print &console;
  uint8_t tested;  // the bits that are memory in the range under test

  uint8_t read(uint16_t address) { return Model1.readMemory(address); }
  void write(uint16_t address, uint8_t value) { Model1.writeMemory(address, value); }
  uint8_t testedBits() const { return tested; }
  void step() { console.print('.'); }
  void pause(uint32_t ms) { delay(ms); }
};

}  // namespace

RAMTestSuiteConsole::RAMTestSuiteConsole() : ConsoleScreen() {
  _testedBits = 0xFF;
}

void RAMTestSuiteConsole::close() {
  // Turn off LED indicator when leaving the screen
  M1Shield.setLEDColor(COLOR_OFF);

  // Call parent implementation
  ConsoleScreen::close();
}

void RAMTestSuiteConsole::runSpecializedTest(uint16_t start, uint32_t length,
                                             const char *const icRefs[], uint8_t testedBits) {
  runAndEvaluate(start, length, icRefs, testedBits);
}

TestResult RAMTestSuiteConsole::runRepeatedWriteTest(uint16_t start, uint16_t length,
                                                     bool toggleStart) {
  setTextColor(0x07FF, 0x0000);  // Cyan
  print(F("Repeated Write Test"));
  setTextColor(0xFFFF, 0x0000);  // White
  if (toggleStart) {
    print(F("(normal)"));
  } else {
    print(F("(inverted)"));
  }

  RamSuiteIo io = {*this, _testedBits};
  const TestResult result = RamTests::repeatedWrite(io, start, length, toggleStart);
  println();

  return result;
}

TestResult RAMTestSuiteConsole::runRepeatedReadTest(uint16_t start, uint16_t length,
                                                    bool toggleStart) {
  setTextColor(0x07FF, 0x0000);  // Cyan
  print(F("Repeated Read Test"));
  setTextColor(0xFFFF, 0x0000);  // White
  if (toggleStart) {
    print(F("(normal)"));
  } else {
    print(F("(inverted)"));
  }

  RamSuiteIo io = {*this, _testedBits};
  const TestResult result = RamTests::repeatedRead(io, start, length, toggleStart);
  println();

  return result;
}

TestResult RAMTestSuiteConsole::runCheckerboardTest(uint16_t start, uint16_t length,
                                                    bool toggleStart) {
  setTextColor(0x07FF, 0x0000);  // Cyan
  print(F("Checkerboard Test"));
  setTextColor(0xFFFF, 0x0000);  // White
  if (toggleStart) {
    print(F("(normal)"));
  } else {
    print(F("(inverted)"));
  }

  RamSuiteIo io = {*this, _testedBits};
  const TestResult result = RamTests::checkerboard(io, start, length, toggleStart);
  println();

  return result;
}

TestResult RAMTestSuiteConsole::runWalkingOnesTest(uint16_t start, uint16_t length) {
  setTextColor(0x07FF, 0x0000);  // Cyan
  print(F("Walking Ones Test"));
  setTextColor(0xFFFF, 0x0000);  // White

  RamSuiteIo io = {*this, _testedBits};
  const TestResult result = RamTests::walkingBit(io, start, length, true);
  println();

  return result;
}

TestResult RAMTestSuiteConsole::runWalkingZerosTest(uint16_t start, uint16_t length) {
  setTextColor(0x07FF, 0x0000);  // Cyan
  print(F("Walking Zeros Test"));
  setTextColor(0xFFFF, 0x0000);  // White

  RamSuiteIo io = {*this, _testedBits};
  const TestResult result = RamTests::walkingBit(io, start, length, false);
  println();

  return result;
}

TestResult RAMTestSuiteConsole::runMarchCTest(uint16_t start, uint16_t length) {
  setTextColor(0x07FF, 0x0000);  // Cyan
  print(F("March C- Test"));
  setTextColor(0xFFFF, 0x0000);  // White

  RamSuiteIo io = {*this, _testedBits};
  const TestResult result = RamTests::marchC(io, start, length);
  println();

  return result;
}

TestResult RAMTestSuiteConsole::runMovingInversionTest(uint16_t start, uint16_t length,
                                                       uint8_t pattern) {
  setTextColor(0x07FF, 0x0000);  // Cyan
  print(F("Moving Inversion Test (0x"));
  print(pattern, HEX);
  print(F(")"));
  setTextColor(0xFFFF, 0x0000);  // White

  RamSuiteIo io = {*this, _testedBits};
  const TestResult result = RamTests::movingInversion(io, start, length, pattern);
  println();

  return result;
}

TestResult RAMTestSuiteConsole::runRetentionTest(uint16_t start, uint16_t length, uint8_t pattern,
                                                 uint32_t delayMs, uint8_t repeatDelay) {
  setTextColor(0x07FF, 0x0000);  // Cyan
  print(F("Retention Test (0x"));
  print(pattern, HEX);
  print(F(")"));
  setTextColor(0xFFFF, 0x0000);  // White

  RamSuiteIo io = {*this, _testedBits};
  const TestResult result = RamTests::retention(io, start, length, pattern, delayMs, repeatDelay);
  println();

  return result;
}

TestResult RAMTestSuiteConsole::runMarchSSTest(uint16_t start, uint16_t length) {
  setTextColor(0x07FF, 0x0000);  // Cyan
  print(F("March SS Test"));
  setTextColor(0xFFFF, 0x0000);  // White

  RamSuiteIo io = {*this, _testedBits};
  const TestResult result = RamTests::marchSS(io, start, length);
  println();

  return result;
}

TestResult RAMTestSuiteConsole::runMarchLATest(uint16_t start, uint16_t length) {
  setTextColor(0x07FF, 0x0000);  // Cyan
  print(F("March LA Test"));
  setTextColor(0xFFFF, 0x0000);  // White

  RamSuiteIo io = {*this, _testedBits};
  const TestResult result = RamTests::marchLA(io, start, length);
  println();

  return result;
}

TestResult RAMTestSuiteConsole::runReadDestructiveTest(uint16_t start, uint16_t length,
                                                       uint8_t pattern, uint8_t numReads) {
  setTextColor(0x07FF, 0x0000);  // Cyan
  print(F("Read Destructive Fault Test (pattern 0x"));
  print(pattern, HEX);
  print(F(", reads: "));
  print(numReads);
  print(F(")"));
  setTextColor(0xFFFF, 0x0000);  // White

  RamSuiteIo io = {*this, _testedBits};
  const TestResult result = RamTests::readDestructive(io, start, length, pattern, numReads);
  println();

  return result;
}

TestResult RAMTestSuiteConsole::runAddressUniquenessTest(uint16_t start, uint16_t length,
                                                         uint8_t pattern) {
  setTextColor(0x07FF, 0x0000);  // Cyan
  print(F("Address Uniqueness Test (XOR pattern 0x"));
  print(pattern, HEX);
  print(F(")"));
  setTextColor(0xFFFF, 0x0000);  // White

  RamSuiteIo io = {*this, _testedBits};
  const TestResult result = RamTests::addressUniqueness(io, start, length, pattern);
  println();

  return result;
}

void RAMTestSuiteConsole::runAndEvaluate(uint16_t start, uint32_t requestedLength,
                                         const char *const icRefs[], uint8_t testedBits) {
  _testedBits = testedBits;

  // Every algorithm writes the whole range, so a range that must not be
  // written is refused before the bus is taken.
  const MemoryMap::RangeCheck check = MemoryMap::checkTestRange(start, requestedLength);
  if (check != MemoryMap::RangeCheck::Ok) {
    setTextColor(0xF800, 0x0000);  // Red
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
    setTextColor(0xF800, 0x0000);  // Red
    println(busRefusedText());
    return;
  }
  M1Shield.setLEDColor(COLOR_BLUE);  // Initialize test suite
  setTextColor(0xFFFF, 0x0000);      // White

  // Initialize aggregate totals - no intermediate storage needed
  uint32_t totalBitErrors[8] = {};
  uint32_t totalErrorsOverall = 0;

  // Run the suite and add each algorithm's result to the totals
  auto add = [&](const TestResult &result) {
    totalErrorsOverall += result.totalErrors;
    for (uint8_t b = 0; b < 8; b++) {
      totalBitErrors[b] += result.bitErrors[b];
    }
  };

  setProgressValue(5);
  M1Shield.setLEDColor(COLOR_CYAN);  // Basic write tests
  add(runRepeatedWriteTest(start, length, true));

  setProgressValue(10);
  add(runRepeatedWriteTest(start, length, false));

  setProgressValue(15);
  M1Shield.setLEDColor(COLOR_MAGENTA);  // Read tests
  add(runRepeatedReadTest(start, length, true));

  setProgressValue(20);
  add(runRepeatedReadTest(start, length, false));

  setProgressValue(25);
  M1Shield.setLEDColor(COLOR_CYAN);  // Pattern tests
  add(runCheckerboardTest(start, length, true));

  setProgressValue(30);
  add(runCheckerboardTest(start, length, false));

  setProgressValue(35);
  M1Shield.setLEDColor(COLOR_MAGENTA);  // Walking bit tests
  add(runWalkingOnesTest(start, length));

  setProgressValue(40);
  add(runWalkingZerosTest(start, length));

  setProgressValue(45);
  M1Shield.setLEDColor(COLOR_CYAN);  // March tests (algorithmic)
  add(runMarchCTest(start, length));

  setProgressValue(50);
  M1Shield.setLEDColor(COLOR_MAGENTA);  // Moving inversion tests
  add(runMovingInversionTest(start, length, 0x00));

  setProgressValue(55);
  add(runMovingInversionTest(start, length, 0x55));

  setProgressValue(60);
  // Was random(0, 255): with no randomSeed() anywhere in the tree this
  // produced the same fixed value on every boot, and never 0xFF. A third
  // fixed pattern is both reproducible and genuinely distinct from the
  // 0x00 and 0x55 runs above.
  add(runMovingInversionTest(start, length, 0xAA));

  setProgressValue(65);
  M1Shield.setLEDColor(COLOR_CYAN);  // Advanced march tests
  add(runMarchSSTest(start, length));

  setProgressValue(70);
  add(runMarchLATest(start, length));

  setProgressValue(75);
  M1Shield.setLEDColor(COLOR_MAGENTA);  // Destructive/stress tests
  add(runReadDestructiveTest(start, length, 0xAA, 5));

  setProgressValue(80);
  add(runReadDestructiveTest(start, length, 0x55, 5));

  setProgressValue(85);
  M1Shield.setLEDColor(COLOR_CYAN);  // Address uniqueness tests
  add(runAddressUniquenessTest(start, length, 0x55));

  setProgressValue(90);
  add(runAddressUniquenessTest(start, length, 0xAA));

  setProgressValue(95);
  M1Shield.setLEDColor(COLOR_MAGENTA);  // Final retention test
  add(runRetentionTest(start, length, 0xFF, 1000, 5));

  setProgressValue(100);

  // All reads and writes are done: give the bus back before the summary,
  // which can wait at a paging prompt.
  bus.release();

  cls();
  println(F("--- Summary ---"));

  // Print per-bit totals using PROGMEM strings
  for (uint8_t b = 0; b < 8; b++) {
    setTextColor(0xFFFF, 0x0000);  // White
    print(F("Bit "));
    print(b);
    print(F(" ("));
    print(icRefs[b]);
    print(F("): "));
    if ((_testedBits & (1 << b)) == 0) {
      // Not memory in this range, so not compared and not counted.
      setTextColor(0xFFE0, 0x0000);  // Yellow
      println(F("n/a (not tested)"));
      continue;
    }
    if (totalBitErrors[b] == 0) {
      setTextColor(0x07E0, 0x0000);  // Green
    } else {
      setTextColor(0xF800, 0x0000);  // Red
    }
    println(totalBitErrors[b]);
  }
  setTextColor(0xFFFF, 0x0000);  // White

  print(F("Total Errors: "));
  if (totalErrorsOverall == 0) {
    setTextColor(0x07E0, 0x0000);  // Green
  } else {
    setTextColor(0xF800, 0x0000);  // Red
  }
  println(totalErrorsOverall);

  setTextColor(0xFFE0, 0x0000);  // Yellow
  println(powerCycleNotice());
  setTextColor(0xFFFF, 0x0000);  // White

  // Final LED status indication based on test results
  if (totalErrorsOverall == 0) {
    // All tests passed
    M1Shield.setLEDColor(COLOR_GREEN);
  } else {
    // Errors found
    M1Shield.setLEDColor(COLOR_RED);
  }
}
