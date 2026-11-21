#ifndef RAM_TEST_SUITE_CONSOLE_H
#define RAM_TEST_SUITE_CONSOLE_H

#include <ConsoleScreen.h>

#include "../RamTests.h"

// One algorithm's error counts; see RamTests.h.
typedef RamTests::Result TestResult;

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
  // `testedBits` has a 1 for every bit of a byte that is memory in this range.
  // A bit that is not is left out of every comparison and shown as "n/a" in
  // the summary (see RamTests::difference).
  void runSpecializedTest(uint16_t start, uint32_t length, const char *const icRefs[],
                          uint8_t testedBits = 0xFF);

 protected:
  void runAndEvaluate(uint16_t start, uint32_t requestedLength, const char *const icRefs[],
                      uint8_t testedBits);

 private:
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

  uint8_t _testedBits;  // set by runAndEvaluate() for the run in progress
};

#endif  // RAM_TEST_SUITE_CONSOLE_H
