#ifndef RAM_TEST_SUITE_CONSOLE_H
#define RAM_TEST_SUITE_CONSOLE_H

#include <ConsoleScreen.h>

#include "../RamTests.h"

// One algorithm's error counts; see RamTests.h.
typedef RamTests::Result TestResult;

// The chips of one bank of memory: the board they are on and the IC that holds
// each data bit, bit 0 first. Tables of these are stored in flash (PROGMEM) and
// read from there; the array sizes make the compiler reject a ninth name or a
// name longer than three characters.
struct RamBankInfo {
  char board[16];
  char ics[8][4];
};

struct TestSuiteResult {
  TestResult repeatedWriteNormal;
  TestResult repeatedWriteInverted;
  TestResult repeatedReadNormal;
  TestResult repeatedReadInverted;
  TestResult checkerboardNormal;
  TestResult checkerboardInverted;
  TestResult walkingOnes;
  TestResult walkingZeros;
  TestResult marchC;
  TestResult movingInversionZero;
  TestResult movingInversion55;
  TestResult movingInversionRandom;
  TestResult marchSS;
  TestResult marchLA;
  TestResult readDestructiveAA;
  TestResult readDestructive55;
  TestResult addressUniqueness55;
  TestResult addressUniquenessAA;
  TestResult retention;
};

class RAMTestSuiteConsole : public ConsoleScreen {
 public:
  RAMTestSuiteConsole();

  void close() override;

  // Public method for specialized test suites
  // `length` is 32 bits wide so that a caller can compute it without wrapping;
  // a range that must not be written is refused (see MemoryMap::checkTestRange).
  //
  // `banks` is a flash table with one entry per 16 KB bank of the range,
  // `bankCount` entries long. Errors are counted per bank and reported with
  // that bank's IC names: the same bit is a different chip in each bank.
  //
  // `testedBits` has a 1 for every bit of a byte that is memory in this range.
  // A bit that is not is left out of every comparison and shown as "n/a" in
  // the summary (see RamTests::difference).
  void runSpecializedTest(uint16_t start, uint32_t length, const RamBankInfo *banks,
                          uint8_t bankCount, uint8_t testedBits = 0xFF);

  // Prints the IC names of the first `bankCount` banks, from the same table
  // the summary uses.
  void printIcReferences(const RamBankInfo *banks, uint8_t bankCount);

 protected:
  void runAndEvaluate(uint16_t start, uint32_t requestedLength, const RamBankInfo *banks,
                      uint8_t bankCount, uint8_t testedBits);

 private:
  // What the algorithms in RamTests.h run on: the Model I through the library.
  // Defined in the .cpp.
  struct Io;

  TestResult runRepeatedWriteTest(uint16_t start, uint16_t length, bool toggleStart);
  TestResult runRepeatedReadTest(uint16_t start, uint16_t length, bool toggleStart);
  TestResult runCheckerboardTest(uint16_t start, uint16_t length, bool toggleStart);
  TestResult runWalkingOnesTest(uint16_t start, uint16_t length);
  TestResult runWalkingZerosTest(uint16_t start, uint16_t length);
  TestResult runMarchCTest(uint16_t start, uint16_t length);
  TestResult runMovingInversionTest(uint16_t start, uint16_t length, uint8_t pattern);
  TestResult runRetentionTest(uint16_t start, uint16_t length, uint8_t pattern, uint32_t delayMs,
                              uint8_t repeatDelay);
  TestResult runMarchSSTest(uint16_t start, uint16_t length);
  TestResult runMarchLATest(uint16_t start, uint16_t length);
  TestResult runReadDestructiveTest(uint16_t start, uint16_t length, uint8_t pattern,
                                    uint8_t numReads);
  TestResult runAddressUniquenessTest(uint16_t start, uint16_t length, uint8_t pattern);

  // The run in progress, set by runAndEvaluate().
  uint8_t _testedBits;
  uint16_t _rangeStart;
  RamTests::BankTotals _bankTotals;  // wrong bits per bank, over all passes
};

#endif  // RAM_TEST_SUITE_CONSOLE_H
