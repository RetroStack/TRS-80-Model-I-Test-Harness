#ifndef RAM_TEST_SUITE_CONSOLE_H
#define RAM_TEST_SUITE_CONSOLE_H

#include <ConsoleScreen.h>

#include "../../Probes.h"
#include "../../RamIcNames.h"
#include "../../RamTests.h"
#include "../../Soak.h"
#include "../../test_types.h"

// The RAM test suite: 19 passes of 12 algorithms (RamTests.h) over a range of
// the Model I's memory, with every wrong bit counted against the IC that
// holds it. One screen for the three memories it runs on, told apart by the
// area their result is kept under: DRAM (screens/dram/DRAMSuite.cpp), video
// RAM (screens/video/VRAMSuite.cpp) and the Expansion Interface's own RAM
// (screens/expansion/EiRamSuite.cpp). Each of those says which range and
// which ICs. One class and not one for each: on the AVR every class's table
// of virtual functions takes RAM, 62 bytes for a console screen
// (docs/README.md, Build footprint).
//
// What it does to the Model I. It overwrites the whole range, many times, and
// holds the bus for the whole run - minutes for 48 KB - with DRAM refresh
// running. Nothing is written before the operator has pressed RIGHT - or
// SELECT on Diagnosis's page, for a run of all tests (RunAll.h).
//
// How it runs. The memory's introduction (_executeOnce()) ends with
// _printStartPrompt(). RIGHT asks for the run - a run of all tests that
// opened it asks at once - and loop() starts it: a run blocks. While it runs the console shows one
// line per pass, the progress bar follows the passes, the LED is blue, and MENU is looked at
// between the phases of a pass - holding it stops the run, which then has no
// verdict. Afterwards come the summary, the LED in the colour of the result,
// one RESULT line in the log and, for a run of the whole suite, the result
// that the menus show.
//
// Before a wrong byte counts against a chip, the takeover is checked against
// the ROM (BusCanary.h), when the bus has been taken and again when the
// passes are done. A run on a takeover that does not hold is INCONCLUSIVE.
//
// SELECT in place of RIGHT, for the whole suite, soaks: the suite runs again
// and again, each run a lap, until MENU is held. The laps that ran to their
// end give the verdict and the evidence; the one MENU stopped is dropped
// (Soak.h). The log has each failing lap and a line every ten minutes.
//
// MENU leads back to Diagnosis where the run was opened from there
// (backToDiagnosis(); in a run of all tests by itself, after a countdown);
// otherwise, after the whole suite, to the memory's menu (menuOf()), and
// after one algorithm to the list of algorithms.
class RAMTestSuiteConsole : public ConsoleScreen {
 public:
  // The suite on `memory`: TestArea::DRAM, from 4000 as much as the DRAM
  // menu has set; TestArea::VRAM, the 1 KB of video RAM; TestArea::EI_RAM,
  // the Expansion Interface's own banks from 8000. `passes` is what runs: the
  // whole suite, or the passes of one algorithm (RamTests::passesOf). A run
  // of one algorithm proves less than the suite, leaves the result that is
  // kept for the menus alone, and MENU leads back to the list of algorithms.
  explicit RAMTestSuiteConsole(TestArea memory, RamTests::PassSet passes = RamTests::ALL_PASSES);

  void close() override;
  void loop() override;
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

  // The chips of each 16 KB bank from 0x4000, for the board that is set: the
  // main board's first, then the Expansion Interface's two, named whatever
  // the target (screens/dram/DRAMSuite.cpp).
  static RamIcNames::RamBanks dramBanks();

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
  void runSpecializedTest(uint16_t start, uint32_t length, RamIcNames::RamBanks banks,
                          uint8_t bankCount, uint8_t testedBits = 0xFF);

  // What an algorithm is called: "March C-", or "MarchC-" for a panel that
  // shows 21 characters to the line.
  static const __FlashStringHelper* algorithmName(RamTests::Algorithm algorithm, bool compact);

  // The menu a memory's suite is opened from: the Video menu, the Exp
  // Interface menu or the DRAM menu. Where MENU leads after the whole suite,
  // and from the list of algorithms (RamSingleTestMenu).
  static Screen* menuOf(TestArea memory);

  // A memory's screen name, the title: "DRAM Tests" for the `whole` suite,
  // "DRAM Single" for a run of one algorithm and the list of them.
  static const __FlashStringHelper* titleOf(TestArea memory, bool whole);

  // A soak's line on `console`: as a lap begins, its number and how many
  // laps before it failed, or in the `summary` the laps, the failing ones and
  // their minutes. HW Detection's soak prints its summary with it too.
  static void printLaps(ConsoleScreen& console, const Soak::Laps& laps, bool summary);

 protected:
  void _executeOnce() override;  // the memory's introduction; RIGHT starts the run

 private:
  // What the algorithms in RamTests.h run on: the Model I through the library.
  // Defined in the .cpp.
  struct Io;

  // Whether this screen runs the whole suite.
  bool _runsWholeSuite() const;
  // A whole suite's run that ends without a verdict, kept as such for the
  // report (GlobalsClass::setLastOutcome()); one algorithm alone keeps none.
  void _keepNoVerdict(NoVerdict why);

  // The screen's name, its title: "DRAM Tests", "VRAM Single", ... What the
  // bus and the canary call the run in the log, so that DRAM Tests and DRAM
  // Single are told apart, as every other caller names its test.
  const __FlashStringHelper* _screenName() const;

  // Ends the line of the introduction that names the range: "19 passes", and
  // below it, for a run of one algorithm, its name.
  void _printPasses();

  // Prints the IC names of the first `bankCount` banks, from the same table
  // the summary uses.
  void _printIcReferences(RamIcNames::RamBanks banks, uint8_t bankCount);

  // Says which board the IC names are of, where that is not the plain case:
  // a Japanese board, or no board revision set. The designators of the two
  // families are unrelated, and a name of the wrong one is a wrong chip.
  void _printIcNameNote();

  // Before a suite's introduction: a cleared console. The title above it
  // names the suite.
  void _beginIntro();

  // The last lines of the introduction: what the test overwrites, that the
  // Model I has to be power-cycled afterwards, and which button starts the
  // run. An introduction ends with this - or with
  // _cannotStart(), when it has shown why there is nothing to run and the
  // prompt to go back.
  void _printStartPrompt();
  void _cannotStart();

  // The run itself: runSpecializedTest() with the memory's range. Called
  // from loop() once the operator has pressed RIGHT.
  void _runSuite();

  // Each memory's introduction and run, in the source file of its folder.
  void _introDram();
  void _runDram();
  void _introVram();
  void _runVram();
  void _introEi();
  void _runEi();

  static void _passLabel(const RamTests::Pass& pass, bool compact, char* out);
  // `found`: the level of the pass's line where it finds errors - FAIL, or
  // INCONCLUSIVE where the canary already distrusts the takeover.
  RamTests::Result _runPass(uint8_t index, uint16_t start, uint16_t length, TestOutcome found);

  // The summary of the last run, from _summary: after it, and again on RIGHT.
  // `clear`: from the top of a cleared screen.
  void _printSummary(bool clear);
  // Each bank's bits and their counts. `everyBitWrong`: in some bank every
  // tested bit has errors.
  void _printBanks(bool& everyBitWrong);
  // "DRAM: Main board bit 3 (Z19) errors=412", for every bit with errors,
  // at the level of `outcome`.
  void _logChips(TestOutcome outcome);
  void _finishRun(uint16_t start, unsigned long elapsedMs);

  // Where the screen is. The introduction waits at GATE; RIGHT asks for the
  // run - in a run of all tests the introduction does - and loop() starts
  // it; after it, and when there is nothing to run, only MENU is left.
  // INTRO until the introduction has asked for RIGHT: a press before it,
  // in the moment before the screen has said what it does, starts nothing.
  // AGAIN_REQUESTED: RIGHT after a run asks for its summary again (loop()).
  enum class Phase : uint8_t { INTRO, GATE, START_REQUESTED, RUNNING, DONE, AGAIN_REQUESTED };
  Phase _phase;
  bool _stopRequested;  // MENU was held during the run, see Io::step()
  bool _soak;           // SELECT at the gate: lap after lap until MENU

  // What the suite is, from the constructor.
  const __FlashStringHelper* _tag;
  TestArea _area;
  Probes::Group _probes;
  const __FlashStringHelper* _evidence;
  RamTests::PassSet _passes;  // what runs
  // EI RAM: the interface's banks that answered, of its two (0 is at 8000).
  uint8_t _eiFirstBank;
  uint8_t _eiBankCount;
  // The run in progress, set by runSpecializedTest().
  uint8_t _testedBits;
  uint16_t _rangeStart;
  RamTests::BankTotals _bankTotals;  // wrong bits per bank, over all passes

  // What the summary is printed from; the per-bit counts are _bankTotals.
  struct Summary {
    bool valid;    // a run has ended, or been stopped
    bool stopped;  // by the operator: no verdict
    bool busTrusted;
    bool kept;  // by the ledger
    TestOutcome outcome;
    RamIcNames::RamBanks banks;  // in flash
    uint8_t banksTested;
    uint8_t passesToRun;
    uint8_t started;  // the passes that had begun
    uint16_t length;
    uint32_t totalErrors;
    RamTests::PassSet failed;  // the passes that found something
    uint16_t firstAddress;     // the first wrong read of the first of them
    uint8_t firstExpected;
    uint8_t firstDiff;
    // A soak's laps (Soak.h), counted during the run: none done for a run
    // that is not one, or a soak stopped in its first lap.
    Soak::Laps soak;
  } _summary;
};

#endif  // RAM_TEST_SUITE_CONSOLE_H
