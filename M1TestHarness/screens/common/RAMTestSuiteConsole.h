#ifndef RAM_TEST_SUITE_CONSOLE_H
#define RAM_TEST_SUITE_CONSOLE_H

#include <ConsoleScreen.h>

#include "../../PageWaitCue.h"
#include "../../Probes.h"
#include "../../RamIcNames.h"
#include "../../RamTests.h"
#include "../../test_types.h"

// The RAM test suite: 19 passes of 12 algorithms (RamTests.h) over a range of
// the Model I's memory, with every wrong bit counted against the IC that
// holds it. It is the base of the two suites that say which range and which
// ICs: DRAM and video RAM. They also say where MENU leads.
//
// What it does to the Model I. It overwrites the whole range, many times, and
// holds the bus for the whole run - minutes for 48 KB - with DRAM refresh
// running. Nothing is written before the operator has pressed RIGHT.
//
// How it runs. The subclass prints the introduction (_executeOnce()) and ends
// it with _printStartPrompt(). RIGHT asks for the run, and loop() starts it:
// a run blocks. While it runs the console shows one line per pass, the
// progress bar follows the passes, the LED is blue, and MENU is looked at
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
class RAMTestSuiteConsole : public ConsoleScreen {
 public:
  PAGE_WAIT_CUE

  void close() override;
  void loop() override;
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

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

  // Says which board the IC names are of, where that is not the plain case:
  // a Japanese board, or no board revision set. The designators of the two
  // families are unrelated, and a name of the wrong one is a wrong chip.
  void printIcNameNote();

  // What an algorithm is called: "March C-", or "MarchC-" for a panel that
  // shows 21 characters to the line.
  static const __FlashStringHelper* algorithmName(RamTests::Algorithm algorithm, bool compact);

 protected:
  // Sets the title and the one button the suites have. `tag` is what the
  // suite's lines in the serial log begin with: "DRAM", "VRAM".
  // `area` is where the result of a run of the whole suite is kept for the
  // menus (Globals.setLastOutcome).
  // `passes` is what runs: the whole suite, or the passes of one algorithm
  // (RamTests::passesOf). A run of one algorithm proves less than the suite
  // and leaves the result that is kept for the menus alone.
  // `probes` and `evidence`: the probe group a wrong bit is evidence in,
  // and the name the ledger's line gives the run ("DRAM test").
  RAMTestSuiteConsole(const __FlashStringHelper* title, const __FlashStringHelper* tag,
                      TestArea area, Probes::Group probes, const __FlashStringHelper* evidence,
                      RamTests::PassSet passes);

  // Whether this screen runs the whole suite.
  bool _runsWholeSuite() const;

  // Ends the line of the introduction that names the range: "19 passes", and
  // below it, for a run of one algorithm, its name.
  void _printPasses();

  // Before a suite's introduction: a cleared console. The title above it
  // names the suite.
  void _beginIntro();

  // The last lines of the introduction: what the test overwrites, that the
  // Model I has to be power-cycled afterwards, and which button starts the
  // run. A subclass ends its _executeOnce() with this - or with
  // _cannotStart(), when it has shown why there is nothing to run and the
  // prompt to go back.
  void _printStartPrompt();
  void _cannotStart();

  // The run itself: the subclass calls runSpecializedTest() with its range.
  // Called from loop() once the operator has pressed RIGHT.
  virtual void _runSuite() = 0;

  // The menu the whole suite was opened from, where MENU leads after it. A
  // run of chosen algorithms leads back to their list instead (actionTaken).
  virtual Screen* _makeParentScreen() = 0;

 private:
  // What the algorithms in RamTests.h run on: the Model I through the library.
  // Defined in the .cpp.
  struct Io;

  static void _passLabel(const RamTests::Pass& pass, bool compact, char* out);
  RamTests::Result _runPass(uint8_t index, uint16_t start, uint16_t length);

  // The summary of the last run, from _summary: after it, and again on RIGHT.
  // `clear`: from the top of a cleared screen.
  void _printSummary(bool clear);
  // Each bank's bits and their counts. `everyBitWrong`: in some bank every
  // tested bit has errors.
  void _printBanks(bool& everyBitWrong);
  // "DRAM: Main board bit 3 (Z19) errors=412", for every bit with errors.
  void _logChips();
  void _finishRun(uint16_t start, unsigned long elapsedMs);

  // The footer with one hint, drawn at once.
  void _showFooter(const __FlashStringHelper* hint);

  // Where the screen is. The introduction waits at GATE; RIGHT asks for the
  // run and loop() starts it; after it, and when there is nothing to run,
  // only MENU is left.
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
    const RamBankInfo* banks;  // in flash
    uint8_t banksTested;
    uint8_t passesToRun;
    uint8_t started;  // the passes that had begun
    uint16_t length;
    uint32_t totalErrors;
    RamTests::PassSet failed;  // the passes that found something
    uint16_t firstAddress;     // the first wrong read of the first of them
    uint8_t firstExpected;
    uint8_t firstDiff;
  } _summary;
};

#endif  // RAM_TEST_SUITE_CONSOLE_H
