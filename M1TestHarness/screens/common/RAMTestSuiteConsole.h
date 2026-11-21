#ifndef RAM_TEST_SUITE_CONSOLE_H
#define RAM_TEST_SUITE_CONSOLE_H

#include <ConsoleScreen.h>

#include "../../RamTests.h"

// The chips of one bank of memory: the board they are on and the IC that holds
// each data bit, bit 0 first. Tables of these are stored in flash (PROGMEM) and
// read from there; the array sizes make the compiler reject a ninth name or a
// name longer than three characters.
struct RamBankInfo {
  char board[16];
  char ics[8][4];
};

// The RAM test suite: 19 passes of 12 algorithms over a range of the Model
// I's memory, with every wrong bit counted against the IC that holds it. It
// is the base of the two suites that say which range and which ICs: DRAM and
// video RAM. They also say where MENU leads.
class RAMTestSuiteConsole : public ConsoleScreen {
 public:
  void close() override;

  // Runs the suite on a range.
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
  void runSpecializedTest(uint16_t start, uint32_t length, const RamBankInfo* banks,
                          uint8_t bankCount, uint8_t testedBits = 0xFF);

  // Prints the IC names of the first `bankCount` banks, from the same table
  // the summary uses.
  void printIcReferences(const RamBankInfo* banks, uint8_t bankCount);

 protected:
  // Sets the title and the one button the suites have.
  explicit RAMTestSuiteConsole(const __FlashStringHelper* title);

  // The first lines of a suite's introduction: a cleared console and the
  // suite's name.
  void _printBanner(const __FlashStringHelper* banner);

  // The last lines of the introduction: what the test overwrites, that the
  // Model I has to be power-cycled afterwards, and a pause to read that
  // before the console is cleared for the run.
  void _printNoticeAndWait(const __FlashStringHelper* overwrites,
                           const __FlashStringHelper* starting);

 private:
  void _runAndEvaluate(uint16_t start, uint32_t requestedLength, const RamBankInfo* banks,
                       uint8_t bankCount, uint8_t testedBits);

  // What the algorithms in RamTests.h run on: the Model I through the library.
  // Defined in the .cpp.
  struct Io;

  RamTests::Result _runRepeatedWriteTest(uint16_t start, uint16_t length, bool toggleStart);
  RamTests::Result _runRepeatedReadTest(uint16_t start, uint16_t length, bool toggleStart);
  RamTests::Result _runCheckerboardTest(uint16_t start, uint16_t length, bool toggleStart);
  RamTests::Result _runWalkingOnesTest(uint16_t start, uint16_t length);
  RamTests::Result _runWalkingZerosTest(uint16_t start, uint16_t length);
  RamTests::Result _runMarchCTest(uint16_t start, uint16_t length);
  RamTests::Result _runMovingInversionTest(uint16_t start, uint16_t length, uint8_t pattern);
  RamTests::Result _runRetentionTest(uint16_t start, uint16_t length, uint8_t pattern,
                                     uint32_t delayMs, uint8_t repeatDelay);
  RamTests::Result _runMarchSSTest(uint16_t start, uint16_t length);
  RamTests::Result _runMarchLATest(uint16_t start, uint16_t length);
  RamTests::Result _runReadDestructiveTest(uint16_t start, uint16_t length, uint8_t pattern,
                                           uint8_t numReads);
  RamTests::Result _runAddressUniquenessTest(uint16_t start, uint16_t length, uint8_t pattern);

  // The run in progress, set by _runAndEvaluate().
  uint8_t _testedBits;
  uint16_t _rangeStart;
  RamTests::BankTotals _bankTotals;  // wrong bits per bank, over all passes
};

#endif  // RAM_TEST_SUITE_CONSOLE_H
