#include "./DiagnosisConsole.h"

#include <Arduino.h>
#include <M1Shield.h>

#include "../../AutoForward.h"
#include "../../BoardRevision.h"
#include "../../BridgedLines.h"
#include "../../Buttons.h"
#include "../../ConsoleAccess.h"
#include "../../ConsoleFit.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../FlashList.h"
#include "../../Ledger.h"
#include "../../LedgerText.h"
#include "../../Notices.h"
#include "../../RevisionHints.h"
#include "../../RunAll.h"
#include "../../ScreenFactory.h"
#include "../../TargetMemory.h"
#include "../../Texts.h"
#include "../../config.h"
#include "../../globals.h"
#include "../BusCheckConsole.h"
#include "../HardwareDetectionConsole.h"
#include "../MainMenu.h"
#include "../common/RAMTestSuiteConsole.h"
#include "../expansion/EiCheckConsole.h"
#include "../keyboard/KeyboardTester.h"
#include "../rom/ROMDetectionConsole.h"
#include "./BoardMapView.h"

namespace {

// LEFT's hint on the ledger's page: in its footer from the start, and again
// once the ledger has been read (_showFooter).
const __FlashStringHelper* diagnosisClearHint() {
  return F("LT:Clear");
}

// A line of the bus by its number in Crosstalk.h, as Bus Check names it:
// its letter and number, or a control line's name from flash - no buffer.
void printLineName(ConsoleScreen& console, uint8_t line) {
  if (line >= Crosstalk::CONTROL_FIRST) {
    console.print((const __FlashStringHelper*)FlashList::nth(
        LineList::controlLineNames(), (uint8_t)(line - Crosstalk::CONTROL_FIRST)));
    return;
  }
  const bool data = line < Crosstalk::ADDRESS_FIRST;
  console.print(data ? 'D' : 'A');
  console.print(data ? line : (uint8_t)(line - Crosstalk::ADDRESS_FIRST));
}

// The words of a list printed as the parts' page prints them, a blank
// between two and a new line where the next would not fit.
struct Words {
  ConsoleScreen& console;
  uint8_t used;  // columns used on the line
};

void printWord(const char* word, void* context) {
  Words& words = *(Words*)context;
  const uint8_t length = (uint8_t)strlen(word);
  if (words.used != 0 && (uint16_t)(words.used + 1 + length) > consoleColumns()) {
    words.console.println();
    words.used = 0;
  }
  if (words.used != 0) {
    words.console.print(' ');
    words.used++;
  }
  words.console.print(word);
  words.used = (uint8_t)(words.used + length);
}

}  // namespace

// Prints the ledger as it is read. The log has had it before, from a reader
// of its own (_executeOnce()).
//
// The first page leaves out the lists of parts, state by state; the page of
// the parts (`parts`) has only those.
class DiagnosisConsole::Page : public Ledger::Reader {
 public:
  // Not inlined: two make one, _executeOnce() and _printParts().
  __attribute__((noinline)) explicit Page(ConsoleScreen& console, bool parts = false)
      : asked(Diagnosis::Test::NONE),
        offered(Ledger::NO_SUITE_OFFERED),
        hasTable(true),
        runAgain(SwapCheck::NO_AREA),
        offerFrom(SwapCheck::NO_PART),
        offerWith(SwapCheck::NO_PART),
        stayed(false),
        _console(console),
        _byState(nullptr),
        _parts(parts),
        _suspects(0),
        _partial(false),
        _more(false),
        _headed(0xFF),
        _used(0),
        _words(false) {
    offer[0] = '\0';
  }

  Diagnosis::Test asked;  // the test the ledger asks for
  uint8_t offered;        // a suite in its place (Ledger::Reader::next())
  bool hasTable;
  uint8_t runAgain;   // after a swap: the test to run again, a TestArea
  uint8_t offerFrom;  // the swap that is offered, by the parts' numbers
  uint8_t offerWith;
  char offer[2 * LedgerText::WORD_SIZE + SwapCheck::VALUE_SIZE + 8];  // "Z19 with Z18 (4116)"
  bool stayed;  // the swap that was made ended with the same failures

  void noTable() override {
    hasTable = false;
    if (_parts) {
      return;
    }
    // The sentences of the page are wrapped as one, their parts read where
    // they are (Sentence.h): nothing is put together on this deep stack.
    setInk(_console, Ink::WARN);
    printWrapped(
        _console,
        Sentence().add(TX("No table of parts for ")).add(Globals.getBoardRevisionString()));
    printWrappedIn(_console, Ink::TEXT,
                   TX("The ledger knows a Rev G main board, with an Expansion "
                      "Interface or without, a Rev D or E without one, and an "
                      "interface alone. If this is one of them, set Board Rev in the "
                      "main menu: what was recorded is kept."));
    const uint8_t boards = Globals.getFittingBoards();
    if (boards != 0 && RevisionHints::narrows(boards)) {
      char text[RevisionHints::TEXT_SIZE];
      RevisionHints::describe(boards, text, sizeof(text));
      setInk(_console, Ink::VALUE);
      printWrapped(_console, Sentence().add(TX("HW Detection: looks like ")).add(text));
    }
  }

  // First on the wider panels; on the narrowest after the conclusions, from
  // next(): the ledger's counts stay where they are until it has told
  // everything (LedgerRead.h).
  void counts(const uint8_t* byState) override {
    if (_parts) {
      return;
    }
    _byState = byState;
    if (!ConsoleFit::ledgerCountsLast((uint8_t)_columns())) {
      _printCounts();
    }
  }

  void nothingAnswers() override {
    if (_parts) {
      return;
    }
    printWrappedIn(_console, Ink::WARN, TX("Nothing answers."));
    printWrapped(_console, Text::isModelIOn());
    printWrapped(_console, TX("If it is, read on."));
  }

  void answeredSince() override {
    if (_parts) {
      return;
    }
    printWrappedIn(_console, Ink::WARN,
                   TX("Everything failed once and has answered since: was the Model I "
                      "off, or the connector loose? Clear the ledger (LEFT) and run the "
                      "tests again."));
  }

  void interfaceSilent() override {
    if (_parts) {
      return;
    }
    printWrappedIn(_console, Ink::WARN, TX("The Expansion Interface gives no sign of itself."));
    printWrapped(_console, Text::isInterfaceOn());
    printWrapped(_console, TX("If it is, read on."));
  }

  void swapPending(const char* from, const char* with, SwapCheck::Outcome outcome,
                   uint8_t area) override {
    if (_parts) {
      return;
    }
    stayed = outcome == SwapCheck::Outcome::STAYED;
    setInk(_console, Ink::STEP);
    printWrapped(_console, Sentence().add(TX("SWAPPED ")).add(from).add(TX(" AND ")).add(with));
    switch (outcome) {
      case SwapCheck::Outcome::WAITING:
        runAgain = area;
        setInk(_console, Ink::PROMPT);
        printWrapped(_console, Sentence()
                                   .add(TX("Run again: "))
                                   .add(Ledger::areaName((TestArea)area))
                                   .add(TX(" (RIGHT)")));
        break;
      case SwapCheck::Outcome::FOLLOWED:
        setInk(_console, Ink::FAIL);
        printWrapped(_console,
                     Sentence().add(TX("Now at ")).add(with).add(TX(": it went with the chip.")));
        printWrappedIn(_console, Ink::TEXT,
                       TX("The chip in that socket now is the faulty one. Replace it, "
                          "then clear the ledger (LEFT)."));
        break;
      case SwapCheck::Outcome::STAYED:
        setInk(_console, Ink::WARN);
        printWrapped(_console,
                     Sentence().add(TX("Still at ")).add(from).add(TX(", with another chip.")));
        printWrappedIn(_console, Ink::TEXT,
                       TX("The chip that was there is good. Left are its socket, the "
                          "solder and traces there, and the other suspects."));
        break;
      case SwapCheck::Outcome::GONE:
        printLineIn(_console, Ink::WARN, TX("Nothing fails now."));
        printWrappedIn(_console, Ink::TEXT,
                       TX("A bad contact, or a fault the chip's new place does not use. "
                          "Clear the ledger (LEFT), swap back and run the tests: if it "
                          "fails again, it is the chip."));
        break;
      default:
        printLineIn(_console, Ink::WARN, TX("Something else fails now."));
        printWrappedIn(_console, Ink::TEXT,
                       TX("The swap does not explain it. Are both chips seated, no pin "
                          "bent? Then clear the ledger (LEFT)."));
        break;
    }
    _console.println();
  }

  // Kept, and printed by the screen as its last line: SELECT only turns a
  // full page that waits for a button, so the prompt for it stands where
  // the pages have been read.
  void swapOffer(const char* part, const char* with, const char* value, uint8_t partIndex,
                 uint8_t withIndex) override {
    if (_parts) {
      return;
    }
    offerFrom = partIndex;
    offerWith = withIndex;
    snprintf_P(offer, sizeof(offer), PSTR("%s with %s (%s)"), part, with, value);
  }

  void suspect(const char* part, const char* value, const char* explains, bool alone) override {
    if (_parts) {
      return;
    }
    if (_suspects++ == 0) {
      _console.println();
      printLineIn(_console, Ink::FAIL, TX("SUSPECTS"));
    }
    setInk(_console, Ink::VALUE);
    _console.print(part);
    setTextInk(_console);
    uint8_t used = (uint8_t)(strlen(part) + 2);
    if (value[0] != '\0') {
      _console.print(' ');
      _console.print(value);
      used = (uint8_t)(used + 1 + strlen(value));
    }
    _console.print(F(": "));
    // What it explains on the line, or on the next one, indented, where the
    // two do not fit (printLabelled(), Texts.h). " ~": one fault of it does
    // not explain everything that failed.
    breakForValue(_console, used, (uint8_t)(strlen(explains) + (alone ? 0 : 2)));
    _console.print(explains);
    _console.println(alone ? F("") : F(" ~"));
    _partial = _partial || !alone;
    // "D3 held LOW +7": the first failure and how many more (LedgerText).
    _more = _more || strstr_P(explains, PSTR(" +")) != nullptr;
  }

  void moreSuspects(uint8_t count) override {
    if (_parts) {
      return;
    }
    setTextInk(_console);
    printText(_console, TX("and "));
    _console.print(count);
    printLine(_console, TX(" more suspects"));
  }

  void failure(const char* what, Ledger::Failure kind) override {
    if (_parts) {
      return;
    }
    if (_headed != (uint8_t)kind) {
      _headed = (uint8_t)kind;
      _console.println();
      printWrappedIn(_console, Ink::WARN,
                     kind == Ledger::Failure::NOT_EXPLAINED ? TX("FAILED, AND NO PART EXPLAINS IT")
                     : kind == Ledger::Failure::COMES_AND_GOES ? TX("COMES AND GOES")
                                                               : TX("FAILED"));
    }
    setTextInk(_console);
    printWrappedRam(_console, what, 1);
  }

  void next(Diagnosis::Test test, uint16_t decides, uint8_t then) override {
    if (_parts) {
      return;
    }
    asked = test;
    offered = then;
    if (_partial) {
      printWrappedIn(_console, Ink::TEXT,
                     TX("~ explains part of what failed: more than one fault."));
    }
    if (_more) {
      printWrappedIn(_console, Ink::TEXT, TX("+N: and N more failures it explains."));
    }
    // One NEXT line: the ledger's test, or - none asked, or one that has run
    // and decided nothing - the suite it offers instead, which the log has
    // named too (Ledger::suiteOffered); after a swap its test was named.
    if (Ledger::testStands(test, then, runAgain)) {
      _console.println();
      setInk(_console, Ink::PROMPT);
      printWrapped(_console, Sentence()
                                 .add(TX("NEXT: "))
                                 .add(Ledger::testName(test))
                                 .add(TX(" (RIGHT): decides "))
                                 .add(decides)
                                 .add(TX(" faults")));
    } else if (then != Ledger::NO_SUITE_OFFERED) {
      _console.println();
      setInk(_console, Ink::PROMPT);
      if (then == SwapCheck::NO_AREA) {
        printWrapped(_console, TX("NEXT: nothing is left to ask."));
      } else {
        printWrapped(_console, Sentence()
                                   .add(TX("NEXT: "))
                                   .add(Ledger::areaName((TestArea)then))
                                   .add(TX(" (RIGHT): tests every cell")));
      }
    }
    if (ConsoleFit::ledgerCountsLast((uint8_t)_columns())) {
      _console.println();
      _printCounts();
    }
  }

  // The parts of a state on the page of the parts; on the first page the
  // suspects a swap the fault went with has cleared (Ledger::CLEARED_BY_SWAP).
  void stateBegin(Diagnosis::PartState state, uint8_t count) override {
    const bool cleared = state == Ledger::CLEARED_BY_SWAP;
    _words = cleared != _parts;
    if (!_words) {
      return;
    }
    _console.println();
    if (cleared) {
      printLineIn(_console, Ink::PASS, TX("CLEARED BY THE SWAP"));
    } else {
      setInk(_console, state == Diagnosis::PartState::TESTED_GOOD   ? Ink::PASS
                       : state == Diagnosis::PartState::NOT_REACHED ? Ink::TEXT
                                                                    : Ink::WARN);
      _console.print(Ledger::stateName(state));
      _console.print(F(" ("));
      _console.print(count);
      _console.println(')');
    }
    setTextInk(_console);
    _used = 0;
  }

  void word(const char* text) override {
    if (!_words) {
      return;
    }
    const uint8_t length = (uint8_t)strlen(text);
    if (_used != 0 && (uint16_t)(_used + 1 + length) > _columns()) {
      _console.println();
      _used = 0;
    }
    if (_used != 0) {
      _console.print(' ');
      _used++;
    }
    _console.print(text);
    _used = (uint8_t)(_used + length);
  }

  void stateEnd() override {
    if (_words && _used != 0) {
      _console.println();
    }
    _used = 0;  // the counts that may follow begin a line of their own
  }

 private:
  // The console's columns (consoleColumns(), Texts.h).
  static uint16_t _columns() {
    return consoleColumns();
  }

  // How many parts are in each state: the bad news first, then how far the
  // testing has got; in the words of the map's legend
  // (LedgerText::stateWord()).
  void _printCounts() {
    _count(Diagnosis::PartState::SUSPECT, Ink::FAIL);
    _count(Diagnosis::PartState::UNDECIDED, Ink::WARN);
    _endLine();
    _count(Diagnosis::PartState::TESTED_GOOD, Ink::PASS);
    _count(Diagnosis::PartState::PARTLY_TESTED, Ink::WARN);
    _count(Diagnosis::PartState::NOT_TESTED, Ink::WARN);
    _endLine();
    // What no test reaches, and what can be said of it all the same.
    _count(Diagnosis::PartState::NOT_REACHED, Ink::TEXT);
    _count(Diagnosis::PartState::SEEN_WORKING, Ink::PASS);
    _count(Diagnosis::PartState::BY_EYE, Ink::PASS);
    _endLine();
  }

  // A state's count, "Partly 3", on the line so far, two spaces after the
  // one before, where it fits; otherwise on a line of its own. None where
  // the console leaves out a state no part is in (ConsoleFit.h).
  void _count(Diagnosis::PartState state, uint16_t inkWhenAny) {
    const char* name = LedgerText::stateWord(state);
    const uint8_t count = _byState[(uint8_t)state];
    if (!ConsoleFit::ledgerCountShown((uint8_t)_columns(), count,
                                      state == Diagnosis::PartState::SUSPECT)) {
      return;
    }
    const uint8_t digits = (uint8_t)(count >= 100 ? 3 : count >= 10 ? 2 : 1);
    const uint8_t length = (uint8_t)(strlen_P(name) + 1 + digits);
    if (_used != 0 && (uint16_t)(_used + 2 + length) > _columns()) {
      _endLine();
    }
    if (_used != 0) {
      _console.print(F("  "));
      _used = (uint8_t)(_used + 2);
    }
    printLabel(_console, (const __FlashStringHelper*)name, count != 0 ? inkWhenAny : Ink::TEXT);
    _console.print(' ');
    _console.print(count);
    _used = (uint8_t)(_used + length);
  }

  // A line of counts ends; where all of its states were left out, none was
  // begun.
  void _endLine() {
    if (_used != 0) {
      _console.println();
    }
    _used = 0;
  }

  ConsoleScreen& _console;
  const uint8_t* _byState;  // the counts, valid while the ledger is told
  bool _parts;              // the lists of parts, and nothing else
  uint8_t _suspects;
  bool _partial;    // a suspect was marked as explaining only part
  bool _more;       // a suspect's failures were the first and a count
  uint8_t _headed;  // the kind of failure whose heading is printed
  uint8_t _used;    // columns used on the line of words
  bool _words;      // the words told now are this page's (stateBegin())
};

DiagnosisConsole::DiagnosisConsole(Mode mode, uint8_t board)
    : ConsoleScreen(), _mode(mode), _board(board) {
  if (mode == Mode::MAP || mode == Mode::LINK) {
    setTitleF(F("Map"));  // drawn over: the map takes the whole panel
  } else if (mode == Mode::CLEAR) {
    setTitleF(F("Clear"));
    const __FlashStringHelper* buttons[] = {Hint::back(), F("RT:Clear")};
    setButtonItemsF(buttons, countOf(buttons));
  } else if (mode == Mode::PARTS) {
    setTitleF(F("Parts"));
    const __FlashStringHelper* buttons[] = {Hint::anyBack()};
    setButtonItemsF(buttons, countOf(buttons));
  } else {
    setTitleF(ScreenName::diagnosis());
    // RT and SEL join once the ledger has been read (_showFooter).
    const __FlashStringHelper* buttons[] = {Hint::back(), diagnosisClearHint()};
    setButtonItemsF(buttons, countOf(buttons));
  }
}

DiagnosisConsole::DiagnosisConsole(uint8_t from, uint8_t with, bool stayed)
    : ConsoleScreen(), _offerFrom(from), _offerWith(with), _stayed(stayed), _mode(Mode::SWAP) {
  setTitleF(F("Swap"));
  const __FlashStringHelper* buttons[] = {Hint::back(), F("RT:Swapped")};
  setButtonItemsF(buttons, countOf(buttons));
}

// The second page: which two parts to swap, and how.
void DiagnosisConsole::_printSwap() {
  // Read, not watched: a full page waits for a button, and the RIGHT that
  // turns it is not taken for "they are swapped".
  setPagingMode(PAGING_WAIT_BUTTON);
  char from[LedgerText::WORD_SIZE];
  char with[LedgerText::WORD_SIZE];
  char value[SwapCheck::VALUE_SIZE];
  char same[SwapCheck::VALUE_SIZE];
  bool onInterface = false;
  bool unused = false;
  Ledger::describePart(_offerFrom, from, sizeof(from), value, sizeof(value), onInterface);
  Ledger::describePart(_offerWith, with, sizeof(with), same, sizeof(same), unused);
  // In the log before the page, which waits for a button where it is full.
  logInfo(TX("Swap: offered %s and %s (%s)"), from, with, value);

  setInk(*this, Ink::STEP);
  printWrapped(*this, Sentence().add(TX("SWAP ")).add(from).add(TX(" AND ")).add(with));
  setTextInk(*this);
  printWrapped(*this, Sentence()
                          .add(TX("Both are "))
                          .add(value)
                          .add(F("; "))
                          .add(with)
                          .add(TX(" is tested good.")));
  println();
  printWrapped(*this, onInterface ? TX("1. Switch the Expansion Interface off, and the Model I.")
                                  : TX("1. Switch the Model I off."));
  printWrapped(*this, TX("2. Swap the two chips, if both sit in sockets. Mind the notch."));
  printWrapped(*this, TX("3. Switch on again. Leave the harness on: it remembers what failed."));
  println();
  printWrapped(*this, TX("Then the tests run again, and Diagnosis says whether the fault went "
                         "with the chip. One fault at a time is assumed."));
  println();
  printWrappedIn(*this, Ink::PROMPT, TX("RIGHT: they are swapped. MENU: not now."));
}

// Every part, state by state: the ledger read again, not logged again.
void DiagnosisConsole::_printParts() {
  setPagingMode(PAGING_WAIT_BUTTON);
  Page page(*this, true);
  Ledger::read(page);
  println();
  printWrappedIn(*this, Ink::PROMPT, TX("Any button: back to the ledger."));
}

// The lines the last Bus Check found following each other, after the
// ledger: said, not judged - no part is suspected for them (BridgedLines.h).
// Printed from flash, a name at a time, and out of line: nothing of it on
// the frame the ledger is told under.
__attribute__((noinline)) void DiagnosisConsole::_printBridged() {
  const BridgedLines::Record& bridged = Globals.getBridgedLines();
  const uint8_t pairs = BridgedLines::pairs(bridged);
  if (pairs == 0) {
    return;
  }
  println();
  printWrappedIn(*this, Ink::WARN, TX("LINES THAT FOLLOW EACH OTHER (Bus Check, not judged)"));
  setTextInk(*this);
  // "D3 D4", a pair a line, and "+6 or more" as the log has them.
  for (uint8_t i = 0; i < pairs && i < BridgedLines::KEPT; i++) {
    printLineName(*this, bridged.first[i].a);
    print(' ');
    printLineName(*this, bridged.first[i].b);
    println();
  }
  if (pairs > BridgedLines::KEPT) {
    print('+');
    print(pairs - BridgedLines::KEPT);
    println(bridged.more ? F(" or more") : F(" more"));
  }
}

// The picture on Test Screens judged wrong: the parts a picture found right
// would have put by eye - the video chain, which no probe sees - to look at
// once the monitor itself is ruled out; where the board has a table of
// them. Out of line, as _printBridged(): the words are put together in
// Ledger.cpp's frame (Ledger::lookAtWords()), not on the ledger's.
__attribute__((noinline)) void DiagnosisConsole::_printLookAt() {
  if (!_parts || Globals.getPictureJudged() != Picture::WRONG) {
    return;
  }
  println();
  printWrappedIn(*this, Ink::WARN, TX("PICTURE LOOKS WRONG"));
  printWrappedIn(*this, Ink::TEXT,
                 TX("Try another monitor. If it looks wrong there too, look at:"));
  setInk(*this, Ink::VALUE);
  Words words = {*this, 0};
  Ledger::lookAtWords(printWord, &words);
  if (words.used != 0) {
    println();
  }
}

// Memory above 16K judged by the table of a board alone (TargetMemory.h),
// as HW Detection says it; the log says it after the ledger (Ledger.cpp).
// Out of line, as _printBridged().
__attribute__((noinline)) void DiagnosisConsole::_printTableNote() {
  if (!_parts ||
      !Target::boardAloneAbove16K(Globals.getTarget(), Globals.getDetectedDRAMSizeKB())) {
    return;
  }
  println();
  printWrappedIn(*this, Ink::WARN, TX("Memory above 16K, Target says no interface."));
  printWrappedIn(*this, Ink::TEXT,
                 TX("This table assumes none: if an Expansion Interface is on the cable, set "
                    "Target to Model I + EI."));
}

// The third page: whether to clear the ledger.
void DiagnosisConsole::_printClear() {
  setPagingMode(PAGING_WAIT_BUTTON);
  logInfo(TX("Ledger: clear asked"));  // before a page that can wait for a button
  printWrappedIn(*this, Ink::WARN,
                 Ledger::hasAnything()
                     ? TX("Clear the ledger? Everything the tests recorded is forgotten, "
                          "with the results beside the menu rows and a swap being judged.")
                     : TX("Clear the ledger? Nothing is recorded."));
  println();
  printWrappedIn(*this, Ink::PROMPT, TX("RIGHT: clear it. MENU: keep it."));
}

void DiagnosisConsole::_executeOnce() {
  Paging::newPage(*this);
  if (_mode == Mode::SWAP) {
    _printSwap();
    return;
  }
  if (_mode == Mode::CLEAR) {
    _printClear();
    return;
  }
  if (_mode == Mode::PARTS) {
    _printParts();
    return;
  }
#if HARNESS_BOARD_MAP
  if (_mode == Mode::MAP) {
    BoardMapView::drawMap(_board);
    return;
  }
  if (_mode == Mode::LINK) {
    if (!BoardMapView::drawLink(_board)) {
      printWrappedIn(*this, Ink::WARN, TX("No link for this board."));
      printPrompt(*this, TX("Press any button for the map."));
      showOneHint(*this, Hint::anyBack());
    }
    return;
  }
#endif
  // The ledger is read, not watched: a full page waits for a button - in a
  // run of all tests for a button or its time.
  setPagingMode(resultsPaging());

  // After a reset, a run of all tests it cut short, and the results stored
  // before it, where they add something: the page asks, and the ledger
  // follows the answer. The run first: going on with it keeps the results.
  if (_mode == Mode::LEDGER) {
    const bool run = Globals.getRun().phase == RunAll::Phase::OFFERED;
    if (run || (Globals.resultsOffered() && storedResults(StoredAnswer::ASK))) {
      _mode = Mode::OFFER;
      // Before a page that can wait.
      logInfo(run ? TX("RunAll: offered") : TX("Ledger: stored results offered"));
      printWrappedIn(*this, Ink::PROMPT,
                     run ? TX("A run of all tests was cut short: RIGHT continues, LEFT forgets "
                              "it.")
                         : TX("Stored results from before the reset: RIGHT keeps them, LEFT "
                              "forgets them."));
      const __FlashStringHelper* buttons[] = {Hint::back(), F("LT:Forget"), F("RT:Keep")};
      showHints(*this, buttons, countOf(buttons));
      return;
    }
  }

  // Whose parts: the main board that is set, an Expansion Interface's, or
  // those of both.
  const Target::Kind target = Globals.getTarget();
  // Its value under it where the two do not fit (printLabelled()).
  setInk(*this, Ink::STEP);
  const PackedText heading = TX("PARTS LEDGER  ");
  printText(*this, heading);
  const __FlashStringHelper* whose = target == Target::Kind::EI_ALONE
                                         ? Globals.getTargetString()
                                         : Globals.getBoardRevisionString();
  const __FlashStringHelper* withEi = target == Target::Kind::MODEL_I_WITH_EI ? F(" + EI") : F("");
  breakForValue(*this, textLength(heading),
                (uint8_t)(strlen_P((PGM_P)whose) + strlen_P((PGM_P)withEi)));
  print(whose);
  println(withEi);

  // After a swap nothing is recorded either, and the ledger says what to
  // run again.
  if (!Ledger::hasAnything()) {
    setTextInk(*this);
    // An interface alone has no main board for HW Detection to probe: its
    // own check is the second test that says most there.
    printWrapped(*this, Globals.getTarget() == Target::Kind::EI_ALONE
                            ? TX("Nothing is recorded yet. Bus Check and EI Check are the two "
                                 "that say most; RIGHT opens the first.")
                            : TX("Nothing is recorded yet. Bus Check and HW Detection are the two "
                                 "that say most; RIGHT opens the first."));
    _next = (uint8_t)TestArea::BUS_CHECK;
    Ledger::logEmpty();
    printPrompt(*this, Text::pressMenuForBack());
    _finishPage();
    return;
  }

  // The log first, in one go, and then the screen: a full page waits for a
  // button, and the ledger's lines would wait with it. Judged once for both.
  // Back from the parts the log has it already.
  Page page(*this);
  if (_mode == Mode::LEDGER_SEEN) {
    Ledger::read(page);
  } else {
    Ledger::logThenRead(page);
  }
  _parts = page.hasTable;
  _printBridged();
  _printLookAt();
  _printTableNote();

  _offerFrom = page.offerFrom;
  _offerWith = page.offerWith;
  _stayed = page.stayed;
  _next = page.runAgain != SwapCheck::NO_AREA   ? page.runAgain
          : page.asked != Diagnosis::Test::NONE ? (uint8_t)SwapCheck::areaOfTest(page.asked)
                                                : SwapCheck::NO_AREA;
  // Where the ledger's test does not stand, the suite it offers instead,
  // which the page has named (Page::next()).
  if (page.offered != Ledger::NO_SUITE_OFFERED) {
    _next = page.offered;
  }

  println();
  setTextInk(*this);
  // The lower-case chip is not in the tables, which are made for a stock
  // board: its bit is not handed to them (ProbeEvidence::keepForBoard).
  if (page.hasTable && Globals.getHasLowerCaseMod() &&
      familyOf(Globals.getBoardRevision()) == BoardFamily::US) {
    printWrapped(*this, TX("The lower-case chip (video bit 6) is not in the table: test it "
                           "with VRAM Tests."));
  }
  if (page.hasTable) {
    printWrapped(*this, TX("Tested good means: not stuck, open or missing, at the harness's "
                           "speed. A slow or a warm-only fault passes."));
  }
  // The smallest panels have no footer to say so. Each button's line is a
  // prompt, in its ink (conventions 2.5).
  printPrompt(*this, _next != SwapCheck::NO_AREA
                         ? TX("RIGHT: the next test. LEFT: clear the ledger. MENU: back.")
                         : TX("LEFT: clear the ledger. MENU: back."));
  if (_parts) {
    printWrapped(*this, TX("DOWN: every part, by state."));
#if HARNESS_BOARD_MAP
    if (Ledger::mapped()) {
      printWrapped(*this, TX("UP: the board map."));
    }
#endif
  }
  if (_offerFrom != SwapCheck::NO_PART) {
    printWrapped(*this, Sentence().add(TX("SELECT: swap ")).add(page.offer));
  }
  _finishPage();
}

// The end of the ledger's page: SELECT's run of all tests where no swap is
// offered and there is a test to run, a run's next step, and the footer.
// Out of line: under it, nothing of the frame the ledger was read in.
__attribute__((noinline)) void DiagnosisConsole::_finishPage() {
  if (_offerFrom == SwapCheck::NO_PART && _next != SwapCheck::NO_AREA) {
    printWrapped(*this, TX("SELECT: run all tests."));
  }
  _showFooter();
  if (RunAll::goesOn(Globals.getRun().phase)) {
    _runStep();
  }
}

// A run of all tests at Diagnosis (RunAll.h), at the end of the ledger's page
// or at SELECT: the test the ledger names opened, as RIGHT opens it - asked
// first where it would drive a line found held, and then the run stops
// there: it never gives the second press - or the run stopped, or done, in
// the log and as the page's last line.
__attribute__((noinline)) void DiagnosisConsole::_runStep() {
  static_assert(RunAll::NO_AREA == SwapCheck::NO_AREA, "nothing to ask, alike");
  RunAll::Run run = Globals.getRun();
  const RunAll::Step step = RunAll::decide(run, _next, Globals.getResults().lastOutcome);
  run.phase = step.phase;
  if (step.phase == RunAll::Phase::RUNNING) {
    // As RIGHT. M1Shield switches once this screen's call has returned.
    Screen* test = actionTaken(BUTTON_RIGHT, 0, 0);
    if (test != nullptr) {
      M1Shield.setScreen(test);
      return;
    }
    if (!_heldLineGate.waitsOn((int8_t)_next)) {
      return;  // no room for the test: makeScreen() has said so
    }
    run.phase = RunAll::Phase::HELD;  // the gate's question is on the page
  }
  Globals.setRun(run);
  if (run.phase == RunAll::Phase::DONE) {
    logInfo(TX("RunAll: done"));
    printWrappedIn(*this, Ink::TEXT, TX("Run all: done."));
    return;
  }
  const __FlashStringHelper* name = Ledger::areaName((TestArea)step.area);
  const __FlashStringHelper* why = (const __FlashStringHelper*)RunAll::wordOf(run.phase);
  logWarn(TX("RunAll: stopped at %S (%S)"), name, why);
  setInk(*this, Ink::WARN);
  printWrapped(
      *this,
      Sentence().add(TX("Run all stopped at ")).add(name).add(F(" (")).add(why).add(F(").")));
}

// Run all runs only with TESTMod Yes (docs/constraints.md, section 1).
// Otherwise one line in the log and one on the page - on a page of its own
// on the small panels, as the held-line question - say why and what to do,
// and nothing is opened: RIGHT still opens the next test.
__attribute__((noinline)) bool DiagnosisConsole::_runAllowed() {
  if (Globals.getTestMod() == TestMod::YES) {
    return true;
  }
  logWarn(TX("RunAll: refused, TESTMod is not Yes"));
  if (isSmallDisplay()) {
    Paging::newPage(*this);
  }
  printPrompt(*this, TX("Run all needs TESTMod Yes, in the main menu."));
  return false;
}

// The footer once the ledger has been read: RIGHT only where it opens a
// test, SELECT where a swap is offered - or else, with a test to open, runs
// all (conventions 2.4) - DOWN and UP where there are parts: the first four,
// five where the panel has the room, three while RIGHT asks again
// (Notices::hintsShown()). The page says all of them.
void DiagnosisConsole::_showFooter() {
  const __FlashStringHelper* buttons[5] = {Hint::back(), diagnosisClearHint()};
  uint8_t count = 2;
  // While it asks about a held line, RIGHT opens the test at its second
  // press.
  const bool asking = _next != SwapCheck::NO_AREA && _heldLineGate.waitsOn((int8_t)_next);
  if (_next != SwapCheck::NO_AREA) {
    buttons[count++] = asking ? Hint::again() : F("RT:Next");
  }
  if (_offerFrom != SwapCheck::NO_PART) {
    buttons[count++] = F("SEL:Swap");
  } else if (_next != SwapCheck::NO_AREA) {
    buttons[count++] = F("SEL:All");  // run all tests
  }
  if (_parts) {
    buttons[count++] = F("DN:Parts");
  }
#if HARNESS_BOARD_MAP
  if (_parts && count < 5 && Ledger::mapped()) {
    buttons[count++] = F("UP:Map");
  }
#endif
  showHints(*this, buttons, Notices::hintsShown(count, M1Shield.getScreenWidth(), asking));
}

Screen* DiagnosisConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  // The screen first, and what changes only once it is there
  // (ScreenFactory.h). Its constructor reads nothing and logs nothing.
  if (action & BUTTON_MENU) {
    return _back();
  }
  if (isJoystickRepeat(action, _joystickRepeat)) {
    return nullptr;  // a joystick held to one side steps once per interval
  }
  // The offers: RIGHT goes on with a run cut short, keeping the results
  // stored with it - only with TESTMod Yes - and LEFT forgets the run alone;
  // RIGHT keeps the stored results, LEFT forgets them. The page that asks
  // before the ledger is cleared: RIGHT clears it. Each leads to the ledger,
  // made first, once a press.
  if (_mode == Mode::OFFER || _mode == Mode::CLEAR) {
    const bool right = (action & RIGHT_ANY) != 0;
    if ((right || (_mode == Mode::OFFER && (action & LEFT_ANY))) && pressIsDeliberate()) {
      oneActionPerPress();
      RunAll::Run run = Globals.getRun();
      const bool offered = _mode == Mode::OFFER && run.phase == RunAll::Phase::OFFERED;
      if (offered && right && !_runAllowed()) {
        return nullptr;  // refused, said on the page
      }
      Screen* next = makeScreen<DiagnosisConsole>();
      if (next != nullptr) {
        if (_mode == Mode::CLEAR) {
          Globals.clearEvidence();  // the empty ledger
        } else if (offered) {
          logInfo(right ? TX("RunAll: continued") : TX("RunAll: forgotten"));
          if (right) {
            if (Globals.resultsOffered() && storedResults(StoredAnswer::ASK)) {
              storedResults(StoredAnswer::KEEP);
            }
            run.phase = RunAll::Phase::RUNNING;
          } else {
            run = {RunAll::Phase::IDLE, 0};
          }
          Globals.setRun(run);
        } else {
          storedResults(right ? StoredAnswer::KEEP : StoredAnswer::FORGET);
        }
      }
      return next;
    }
    return nullptr;
  }
  if (_mode == Mode::PARTS) {
    return makeScreen<DiagnosisConsole>(Mode::LEDGER_SEEN);  // any button
  }
#if HARNESS_BOARD_MAP
  if (_mode == Mode::LINK) {
    return makeScreen<DiagnosisConsole>(Mode::MAP, _board);  // any button
  }
  if (_mode == Mode::MAP) {
    const uint8_t boards = BoardMapView::boardCount();
    if (action & BUTTON_SELECT) {
      return makeScreen<DiagnosisConsole>(Mode::LINK, _board);
    }
    if ((action & (LEFT_ANY | RIGHT_ANY)) && boards > 1) {
      const uint8_t step = (action & RIGHT_ANY) ? 1 : (uint8_t)(boards - 1);
      return makeScreen<DiagnosisConsole>(Mode::MAP, (uint8_t)((_board + step) % boards));
    }
    return nullptr;
  }
#endif
  if (_mode == Mode::SWAP) {
    if ((action & RIGHT_ANY) && pressIsDeliberate()) {
      Screen* next = makeScreen<DiagnosisConsole>();
      if (next != nullptr) {
        char from[LedgerText::WORD_SIZE];
        char with[LedgerText::WORD_SIZE];
        char value[SwapCheck::VALUE_SIZE];
        bool onInterface = false;
        Ledger::describePart(_offerFrom, from, sizeof(from), value, sizeof(value), onInterface);
        Ledger::describePart(_offerWith, with, sizeof(with), value, sizeof(value), onInterface);
        logInfo(TX("Swap: entered %s and %s"), from, with);
        Globals.beginSwap(_offerFrom, _offerWith, _stayed);
      }
      return next;
    }
    return nullptr;
  }
  if (action & LEFT_ANY) {
    return makeScreen<DiagnosisConsole>(Mode::CLEAR);
  }
  if ((action & DOWN_ANY) && _parts) {
    return makeScreen<DiagnosisConsole>(Mode::PARTS);
  }
#if HARNESS_BOARD_MAP
  if ((action & UP_ANY) && _parts && Ledger::mapped()) {
    return makeScreen<DiagnosisConsole>(Mode::MAP);
  }
#endif
  if ((action & BUTTON_SELECT) && _offerFrom != SwapCheck::NO_PART) {
    return makeScreen<DiagnosisConsole>(_offerFrom, _offerWith, _stayed);
  }
  // Run all: from this page, its first step. Once a press: held, SELECT
  // would reach the test it opens.
  if ((action & BUTTON_SELECT) && _next != SwapCheck::NO_AREA && pressIsDeliberate()) {
    oneActionPerPress();
    if (_runAllowed()) {
      logInfo(TX("RunAll: started"));
      Globals.setRun({RunAll::Phase::RUNNING, 0});
      _runStep();
    }
    return nullptr;
  }
  if ((action & RIGHT_ANY) && _next != SwapCheck::NO_AREA) {
    if (!_mayOpenNext()) {
      return nullptr;  // a line found held: asked first
    }
    Screen* test = _openNext();
    if (test != nullptr) {
      Globals.setOpenedFromDiagnosis(true);  // its MENU leads back here
    }
    return test;
  }
  return nullptr;
}

// Back from a page the ledger opens to the ledger, from the ledger to the
// main menu. Leaving the question before it is cleared keeps the ledger, and
// leaving the swap's page leaves it as it was: the log has it already.
Screen* DiagnosisConsole::_back() {
  if (_mode == Mode::CLEAR) {
    logInfo(TX("Ledger: kept"));
    return makeScreen<DiagnosisConsole>(Mode::LEDGER_SEEN);
  }
  if (_mode == Mode::SWAP) {
    return makeScreen<DiagnosisConsole>(Mode::LEDGER_SEEN);
  }
  if (_mode == Mode::PARTS) {
    return makeScreen<DiagnosisConsole>(Mode::LEDGER_SEEN);
  }
#if HARNESS_BOARD_MAP
  if (_mode == Mode::LINK) {
    return makeScreen<DiagnosisConsole>(Mode::MAP, _board);
  }
  if (_mode == Mode::MAP) {
    return makeScreen<DiagnosisConsole>(Mode::LEDGER_SEEN);
  }
#endif
  return makeScreen<MainMenu>();
}

void DiagnosisConsole::loop() {
  // Before the console's loop, which reads the ledger at first: nothing
  // more on the stack there.
  if (_heldLineGate.lapsed(millis())) {
    _showFooter();  // RT:Next
  }
  ConsoleScreen::loop();
}

// Whether RIGHT may open the next test now. HW Detection and the Keyboard
// tester hold the address lines and the strobes, the RAM suites drive the
// data lines as well: where that would drive a line the last Bus Check found
// held, the first RIGHT asks and the second opens, as from the menus
// (HeldLineGate.h). The other tests hold the bus for well under a second, or
// ask twice anyway (EI Writes).
bool DiagnosisConsole::_mayOpenNext() {
  const TestArea area = (TestArea)_next;
  const bool writes = area == TestArea::DRAM || area == TestArea::VRAM || area == TestArea::EI_RAM;
  if (!writes && area != TestArea::DETECTION && area != TestArea::KEYBOARD) {
    return true;
  }
  const HeldLineGate::Press press = _heldLineGate.ask(*this, (int8_t)_next, writes);
  if (press == HeldLineGate::Press::ASKED) {
    _showFooter();  // RT:Again?
  }
  return press == HeldLineGate::Press::GO;
}

Screen* DiagnosisConsole::_openNext() {
  switch ((TestArea)_next) {
    case TestArea::BUS_CHECK:
      return makeScreen<BusCheckConsole>(true);
    case TestArea::DETECTION:
      return makeScreen<HardwareDetectionConsole>(true);
    case TestArea::ROM:
      return makeScreen<ROMDetectionConsole>();
    case TestArea::EI_CHECK:
      return makeScreen<EiCheckConsole>();
    case TestArea::KEYBOARD:  // the keys, then SELECT for the Done page
      return makeScreen<KeyboardTester>();
    case TestArea::EI_WRITES:  // asks first: nothing is written before RIGHT twice
      return makeScreen<EiCheckConsole>(EiCheckConsole::Mode::ASK, false);
    case TestArea::DRAM:
      return makeScreen<RAMTestSuiteConsole>(TestArea::DRAM);
    case TestArea::VRAM:
      return makeScreen<RAMTestSuiteConsole>(TestArea::VRAM);
    case TestArea::EI_RAM:
      return makeScreen<RAMTestSuiteConsole>(TestArea::EI_RAM);
    default:
      // An area the ledger does not ask about - the cassette suite - opens
      // nothing: RIGHT runs no test it does not name.
      return nullptr;
  }
}

Screen* backToDiagnosis() {
  if (!Globals.takeOpenedFromDiagnosis()) {
    return nullptr;
  }
  // MENU, not the countdown: a run of all tests stops (RunAll::menu()).
  if (menuHeld()) {
    RunAll::Run run = Globals.getRun();
    RunAll::menu(run);
    Globals.setRun(run);
  }
  return makeScreen<DiagnosisConsole>();
}

void runAllForward() {
  if (!Globals.takeRunLanded() || !Globals.isOpenedFromDiagnosis()) {
    return;
  }
  // Every test a run opens is a console (RunAll::AREAS, _openNext()).
  ConsoleScreen& test = *static_cast<ConsoleScreen*>(M1Shield.getScreen());
  showOneHint(test, Hint::holdToStop());
  cueInTitle(test, Hint::holdToStop());
  // Two pixels of bar do not say it there (AutoForward.h).
  if (test.isSmallDisplay()) {
    announceAutoForward(test);
  }
  // The library counts the wait in the bar from empty, and from now.
  test.setProgressValue(0);
  test.setAutoForward(true, BOOT_AUTO_FORWARD_MS);
}

ConsolePagingMode resultsPaging() {
  return RunAll::goesOn(Globals.getRun().phase) ? PAGING_WAIT_BOTH : PAGING_WAIT_BUTTON;
}
