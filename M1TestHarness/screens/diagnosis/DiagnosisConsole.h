#ifndef DIAGNOSIS_CONSOLE_H
#define DIAGNOSIS_CONSOLE_H

#include <ConsoleScreen.h>

#include "../../Buttons.h"
#include "../../HeldLineGate.h"
#include "../../SwapCheck.h"

// Diagnosis: the parts ledger. What the tests that have run so far say about
// each part of the board - which are tested good, which are suspected of a
// failure, which cannot be decided while a suspect stands, which nothing
// has asked about, and which the harness cannot reach at all - and the test
// worth running next. "Diagnosis" in the main menu.
//
// It only reads what the tests recorded (Ledger.h) and writes the same to
// the serial log. It does not touch the Model I; the tests it opens do, each
// as its own class says.
//
// The first page is what the ledger concludes and what to do: the counts,
// the suspects, what failed, the test worth running next and the buttons -
// on the panels of 26 columns or fewer the counts come after the test, of
// Suspect and the states some part is in (ConsoleFit::ledgerCountsLast()).
// After the ledger come the lines the last Bus Check found following each
// other, said and not judged (BridgedLines.h), and where the picture on
// Test Screens was judged wrong the parts of the video chain to look at,
// after the monitor. DOWN shows every part, state by state, read again but
// not logged again; any button there leads back.
//
// RIGHT opens the test it names, and that test's MENU leads back here
// (backToDiagnosis()) - at a second press where the test would drive a line
// the last Bus Check found held, as from the menus (HeldLineGate.h). LEFT
// opens a third page that asks before
// the ledger is cleared - everything that was recorded, and a swap being
// judged, for another machine or after a repair: RIGHT there clears it,
// MENU keeps it. LEFT also turns a page of the ledger, so one press of it
// must not forget what exists nowhere else. MENU leads back to the main
// menu.
//
// When the ledger has its suspects and no test is left that would tell them
// apart, it offers a swap: the first suspect with a part of its type that
// is tested good (SwapCheck.h). SELECT then opens this screen's second page,
// where the swap is entered: which two parts, what to do, and RIGHT for
// "they are swapped" - what was recorded is then forgotten, because it was
// found about another arrangement of chips, and the ledger leads through
// the tests again and says whether the fault went with the chip. MENU there
// leaves everything as it is. SELECT does nothing on that page: two presses
// of one button must not forget the record.
//
// After a reset of the harness, where the results stored before it add
// something to what the session has found (StoredResults.h), the ledger's
// page first offers them, once: "Stored results from before the reset: RIGHT
// keeps them, LEFT forgets them." RIGHT adds them to the session's and LEFT
// lets the session's be stored over them; either way the ledger follows.
// MENU leaves the offer for the next visit. These meanings hold only there.
//
// Where no swap is offered and a test is named, SELECT runs all tests
// (RunAll.h): with TESTMod Yes this page opens the test it names next
// without a press, each test counts down on its page and leads back here by
// itself, until the run stops - here, with the line that says where and why.
// With No or Unknown it says what is missing and opens nothing. A run a
// reset cut short is offered before the stored results: "A run of all tests
// was cut short: RIGHT continues, LEFT forgets it." RIGHT, only with TESTMod
// Yes as for SELECT, keeps the results stored with it and goes on; LEFT
// forgets the run alone, and the results are offered next.
//
// On the colour panels (HARNESS_BOARD_MAP) UP shows the board map: each
// board of the table drawn with its parts in the colour of their state
// (BoardMapView), where the table's boards have a map - the Rev D/E
// table's have none (Ledger::mapped()). LEFT and RIGHT change board,
// SELECT shows the board's link to RetroStack's site as a QR code, which
// any button leaves, and MENU leads back to the ledger. They are modes of
// this screen, not screens of their own: a class takes some 62 bytes of
// static RAM.
class DiagnosisConsole : public ConsoleScreen {
 public:
  // LEDGER_SEEN: the ledger again, from its parts: the log has it already.
  // MAP and LINK: the board map and its link (HARNESS_BOARD_MAP). OFFER: the
  // stored results offered, which LEDGER becomes where they wait.
  enum class Mode : uint8_t { LEDGER, SWAP, CLEAR, PARTS, LEDGER_SEEN, MAP, LINK, OFFER };

  // The ledger (Mode::LEDGER), the page that asks before it is cleared
  // (CLEAR), every part by state (PARTS), the ledger again (LEDGER_SEEN), or
  // the board map and its link (MAP, LINK) of the table's `board`-th board.
  explicit DiagnosisConsole(Mode mode = Mode::LEDGER, uint8_t board = 0);
  // The page where a swap is entered: the two parts by their numbers in the
  // table of parts in use. `stayed`: the swap before this one ended with the
  // same failures.
  DiagnosisConsole(uint8_t from, uint8_t with, bool stayed);
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;
  // An unanswered held-line question lapses: RT:Next again.
  void loop() override;

 protected:
  void _executeOnce() override;

 private:
  class Page;  // the reader of the ledger that prints this screen

  void _printSwap();
  void _printClear();
  void _printParts();
  void _printBridged();
  void _printLookAt();
  void _printTableNote();
  bool _mayOpenNext();  // RIGHT, before _openNext(): asked first?
  Screen* _openNext();  // the test RIGHT opens
  Screen* _back();      // where MENU leads from this page
  void _showFooter();
  void _finishPage();  // the ledger's page: SELECT's line, a run's step, the footer
  bool _runAllowed();  // TESTMod Yes, or the run is refused, said where
  void _runStep();     // in a run: the next test opened, or the run stopped

  JoystickRepeat _joystickRepeat;  // a stick held to one side steps once per interval
  // What RIGHT opens, a TestArea: the test to run again after a swap, the
  // test the ledger asks for, or one of the suites when the probes have
  // nothing left to ask. SwapCheck::NO_AREA: nothing.
  uint8_t _next = SwapCheck::NO_AREA;
  // The swap SELECT opens - or, on the second page, the one that is being
  // entered - by the parts' numbers in the table, and whether the swap
  // before it ended with the same failures. SwapCheck::NO_PART: none.
  uint8_t _offerFrom = SwapCheck::NO_PART;
  uint8_t _offerWith = SwapCheck::NO_PART;
  bool _stayed = false;
  bool _parts = false;  // DOWN shows the parts: the board has a table
  Mode _mode = Mode::LEDGER;
  uint8_t _board = 0;          // MAP and LINK: which of the table's boards
  HeldLineGate _heldLineGate;  // see HeldLineGate.h
};

// For the tests Diagnosis opens, in their way out: Diagnosis again when this
// one was opened from it, nullptr otherwise - the screen's own way out then.
// Asked once. MENU held as it is asked stops a run of all tests.
Screen* backToDiagnosis();

// From loop(), once a test Diagnosis opened in a run of all tests has its
// verdict and has said what it found: the test's page counts down - its bar,
// "Hold M:Stop" in the footer, or in the title and with "Next screen in 5 s"
// on the panels without one - and leads back to Diagnosis as its MENU does
// (the library's auto-forward). Any press goes back at once; MENU stops the
// run.
void runAllForward();

// How a test's results page: read, not watched - a full page waits for a
// button; in a run of all tests for a button or its time, so that the run
// goes on with nobody there.
ConsolePagingMode resultsPaging();

#endif  // DIAGNOSIS_CONSOLE_H
