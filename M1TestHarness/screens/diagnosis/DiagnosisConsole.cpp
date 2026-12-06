#include "./DiagnosisConsole.h"

#include "./BoardMapView.h"

#include <Arduino.h>
#include <M1Shield.h>

#include "../../BoardRevision.h"
#include "../../Buttons.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../Ledger.h"
#include "../../LedgerText.h"
#include "../../RevisionHints.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../BusCheckConsole.h"
#include "../HardwareDetectionConsole.h"
#include "../MainMenu.h"
#include "../dram/DRAMTestSuiteConsole.h"
#include "../expansion/EiCheckConsole.h"
#include "../expansion/EiRamTestSuiteConsole.h"
#include "../keyboard/KeyboardTester.h"
#include "../rom/ROMDetectionConsole.h"
#include "../video/VRAMTestSuiteConsole.h"

// Prints the ledger as it is read. The log has had it before, from a reader
// of its own (_executeOnce()).
//
// The first page leaves out the lists of parts, state by state; the page of
// the parts (`parts`) has only those.
class DiagnosisConsole::Page : public Ledger::Reader {
 public:
  explicit Page(ConsoleScreen& console, bool parts = false)
      : asked(Diagnosis::Test::NONE),
        offered(Ledger::NO_SUITE_OFFERED),
        hasTable(true),
        runAgain(SwapCheck::NO_AREA),
        offerFrom(SwapCheck::NO_PART),
        offerWith(SwapCheck::NO_PART),
        stayed(false),
        _console(console),
        _parts(parts),
        _suspects(0),
        _partial(false),
        _more(false),
        _headed(0xFF),
        _used(0) {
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
    setInk(_console, Ink::WARN);
    _console.print(F("No table of parts for "));
    _console.println(Globals.getBoardRevisionString());
    setInk(_console, Ink::TEXT);
    printWrapped(_console, F("The ledger knows the Rev G main board, with an Expansion "
                             "Interface or without, and an interface alone. If this is a "
                             "Rev G, set Board Rev in the main menu: what was recorded is "
                             "kept."));
    const uint8_t boards = Globals.getFittingBoards();
    if (boards != 0 && RevisionHints::narrows(boards)) {
      char text[RevisionHints::TEXT_SIZE];
      RevisionHints::describe(boards, text, sizeof(text));
      setInk(_console, Ink::VALUE);
      _console.print(F("HW Detection: looks like "));
      _console.println(text);
    }
  }

  void counts(const uint8_t* byState) override {
    if (_parts) {
      return;
    }
    // The bad news first, then how far the testing has got.
    _count(F("Suspect "), byState[(uint8_t)Diagnosis::PartState::SUSPECT], Ink::FAIL);
    _count(F("  Undecided "), byState[(uint8_t)Diagnosis::PartState::UNDECIDED], Ink::WARN);
    _endLine();
    _count(F("Tested good "), byState[(uint8_t)Diagnosis::PartState::TESTED_GOOD], Ink::PASS);
    _count(F("  Partly "), byState[(uint8_t)Diagnosis::PartState::PARTLY_TESTED], Ink::WARN);
    _count(F("  Not tested "), byState[(uint8_t)Diagnosis::PartState::NOT_TESTED], Ink::WARN);
    _endLine();
    // What no test reaches, and what can be said of it all the same.
    _count(F("Out of reach "), byState[(uint8_t)Diagnosis::PartState::NOT_REACHED], Ink::TEXT);
    _count(F("  Seen working "), byState[(uint8_t)Diagnosis::PartState::SEEN_WORKING], Ink::PASS);
    _count(F("  By eye "), byState[(uint8_t)Diagnosis::PartState::BY_EYE], Ink::PASS);
    _endLine();
  }

  void nothingAnswers() override {
    if (_parts) {
      return;
    }
    setInk(_console, Ink::WARN);
    printWrapped(_console, F("Nothing answers."));
    printWrapped(_console, Text::isModelIOn());
    printWrapped(_console, F("If it is, read on."));
  }

  void answeredSince() override {
    if (_parts) {
      return;
    }
    setInk(_console, Ink::WARN);
    printWrapped(_console, F("Everything failed once and has answered since: was the Model I "
                             "off, or the cable loose? LEFT, and run the tests again."));
  }

  void interfaceSilent() override {
    if (_parts) {
      return;
    }
    setInk(_console, Ink::WARN);
    printWrapped(_console, F("The Expansion Interface gives no sign of itself. Is it on the "
                             "cable, and has it power? It has a supply of its own. If it has, "
                             "read on."));
  }

  void swapPending(const char* from, const char* with, SwapCheck::Outcome outcome,
                   uint8_t area) override {
    if (_parts) {
      return;
    }
    stayed = outcome == SwapCheck::Outcome::STAYED;
    setInk(_console, Ink::STEP);
    _console.print(F("SWAPPED "));
    _console.print(from);
    _console.print(F(" AND "));
    _console.println(with);
    switch (outcome) {
      case SwapCheck::Outcome::WAITING:
        runAgain = area;
        setInk(_console, Ink::PROMPT);
        _console.print(F("Run again: "));
        _console.print(Ledger::areaName((TestArea)area));
        _console.println(F(" (RIGHT)"));
        break;
      case SwapCheck::Outcome::FOLLOWED:
        setInk(_console, Ink::FAIL);
        _console.print(F("Now at "));
        _console.print(with);
        _console.println(F(": it went with the chip."));
        setInk(_console, Ink::TEXT);
        printWrapped(_console, F("The chip in that socket now is the faulty one. Replace it, "
                                 "then clear the ledger (LEFT)."));
        break;
      case SwapCheck::Outcome::STAYED:
        setInk(_console, Ink::WARN);
        _console.print(F("Still at "));
        _console.print(from);
        _console.println(F(", with another chip."));
        setInk(_console, Ink::TEXT);
        printWrapped(_console, F("The chip that was there is good. Left are its socket, the "
                                 "solder and traces there, and the other suspects."));
        break;
      case SwapCheck::Outcome::GONE:
        setInk(_console, Ink::WARN);
        _console.println(F("Nothing fails now."));
        setInk(_console, Ink::TEXT);
        printWrapped(_console, F("A bad contact, or a fault the chip's new place does not use. "
                                 "Clear the ledger (LEFT), swap back and run the tests: if it "
                                 "fails again, it is the chip."));
        break;
      default:
        setInk(_console, Ink::WARN);
        _console.println(F("Something else fails now."));
        setInk(_console, Ink::TEXT);
        printWrapped(_console, F("The swap does not explain it. Are both chips seated, no pin "
                                 "bent? Then clear the ledger (LEFT)."));
        break;
    }
    _console.println();
  }

  // Kept, and printed by the screen as its last line: SELECT does nothing
  // while a full page waits for a button, so the prompt for it stands where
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
      setInk(_console, Ink::FAIL);
      _console.println(F("SUSPECTS"));
    }
    setInk(_console, Ink::VALUE);
    _console.print(part);
    setInk(_console, Ink::TEXT);
    if (value[0] != '\0') {
      _console.print(' ');
      _console.print(value);
    }
    _console.print(F(": "));
    _console.print(explains);
    // One fault of it does not explain everything that failed.
    _console.println(alone ? F("") : F(" ~"));
    _partial = _partial || !alone;
    // "D3 held low +7": the first failure and how many more (LedgerText).
    _more = _more || strstr_P(explains, PSTR(" +")) != nullptr;
  }

  void moreSuspects(uint8_t count) override {
    if (_parts) {
      return;
    }
    setInk(_console, Ink::TEXT);
    _console.print(F("...and "));
    _console.print(count);
    _console.println(F(" more"));
  }

  void failure(const char* what, Ledger::Failure kind) override {
    if (_parts) {
      return;
    }
    if (_headed != (uint8_t)kind) {
      _headed = (uint8_t)kind;
      _console.println();
      setInk(_console, Ink::WARN);
      printWrapped(_console, kind == Ledger::Failure::NOT_EXPLAINED
                                 ? F("FAILED, AND NO PART EXPLAINS IT")
                             : kind == Ledger::Failure::COMES_AND_GOES ? F("COMES AND GOES")
                                                                       : F("FAILED"));
    }
    setInk(_console, Ink::TEXT);
    _console.print(' ');
    _console.println(what);
  }

  void next(Diagnosis::Test test, uint16_t decides, uint8_t then) override {
    if (_parts) {
      return;
    }
    asked = test;
    offered = then;
    if (_partial) {
      setInk(_console, Ink::TEXT);
      printWrapped(_console, F("~ explains part of what failed: more than one fault."));
    }
    if (_more) {
      setInk(_console, Ink::TEXT);
      printWrapped(_console, F("+N: and N more failures it explains."));
    }
    if (test == Diagnosis::Test::NONE || runAgain != SwapCheck::NO_AREA) {
      return;  // the screen says what else there is to run, or the swap has
    }
    if ((uint8_t)test >= Diagnosis::FIRST_OPERATOR_TEST && then != Ledger::NO_SUITE_OFFERED) {
      return;  // a suite goes first, and the screen offers it
    }
    _console.println();
    setInk(_console, Ink::PROMPT);
    _console.print(F("NEXT: "));
    _console.print(Ledger::testName(test));
    _console.print(F(" (RIGHT): decides "));
    _console.print(decides);
    _console.println(F(" faults"));
  }

  void stateBegin(Diagnosis::PartState state, uint8_t count) override {
    if (!_parts) {
      return;
    }
    _console.println();
    setInk(_console, state == Diagnosis::PartState::TESTED_GOOD   ? Ink::PASS
                     : state == Diagnosis::PartState::NOT_REACHED ? Ink::TEXT
                                                                  : Ink::WARN);
    _console.print(Ledger::stateName(state));
    _console.print(F(" ("));
    _console.print(count);
    _console.println(')');
    setInk(_console, Ink::TEXT);
    _used = 0;
  }

  void word(const char* text) override {
    if (!_parts) {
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
    if (!_parts) {
      return;
    }
    if (_used != 0) {
      _console.println();
    }
  }

 private:
  // The console's columns (consoleColumns(), Texts.h).
  static uint16_t _columns() {
    return consoleColumns();
  }

  // A count on the line so far where label and number fit; otherwise on a
  // line of its own, without the spaces that part it from the one before.
  void _count(const __FlashStringHelper* label, uint8_t count, uint16_t inkWhenAny) {
    const char* text = (const char*)label;
    uint8_t length = (uint8_t)strlen_P(text);
    const uint8_t digits = (uint8_t)(count >= 100 ? 3 : count >= 10 ? 2 : 1);
    if (_used != 0 && (uint16_t)(_used + length + digits) > _columns()) {
      _endLine();
    }
    if (_used == 0) {
      while (pgm_read_byte(text) == ' ') {
        text++;
        length--;
      }
    }
    setInk(_console, Ink::TEXT);
    _console.print((const __FlashStringHelper*)text);
    setInk(_console, count != 0 ? inkWhenAny : Ink::TEXT);
    _console.print(count);
    _used = (uint8_t)(_used + length + digits);
  }

  void _endLine() {
    _console.println();
    _used = 0;
  }

  ConsoleScreen& _console;
  bool _parts;  // the lists of parts, and nothing else
  uint8_t _suspects;
  bool _partial;    // a suspect was marked as explaining only part
  bool _more;       // a suspect's failures were the first and a count
  uint8_t _headed;  // the kind of failure whose heading is printed
  uint8_t _used;    // columns used on the line of words
};

DiagnosisConsole::DiagnosisConsole()
    : ConsoleScreen(),
      _next(SwapCheck::NO_AREA),
      _offerFrom(SwapCheck::NO_PART),
      _offerWith(SwapCheck::NO_PART),
      _stayed(false),
      _parts(false),
      _mode(Mode::LEDGER),
      _board(0) {
  setTitleF(ScreenName::diagnosis());
  // RT and SEL join once the ledger has been read (_showFooter).
  const __FlashStringHelper* buttons[] = {Hint::back(), F("LT:Clear")};
  setButtonItemsF(buttons, countOf(buttons));
}

DiagnosisConsole::DiagnosisConsole(Mode mode, uint8_t board)
    : ConsoleScreen(),
      _next(SwapCheck::NO_AREA),
      _offerFrom(SwapCheck::NO_PART),
      _offerWith(SwapCheck::NO_PART),
      _stayed(false),
      _parts(false),
      _mode(mode),
      _board(board) {
  if (mode == Mode::MAP || mode == Mode::LINK) {
    setTitleF(F("Map"));  // drawn over: the map takes the whole panel
  } else if (mode == Mode::CLEAR) {
    setTitleF(F("Clear"));
    const __FlashStringHelper* buttons[] = {F("M:Keep"), F("RT:Clear")};
    setButtonItemsF(buttons, countOf(buttons));
  } else if (mode == Mode::PARTS) {
    setTitleF(F("Parts"));
    const __FlashStringHelper* buttons[] = {Hint::back()};
    setButtonItemsF(buttons, countOf(buttons));
  } else {
    setTitleF(ScreenName::diagnosis());
    // RT and SEL join once the ledger has been read (_showFooter).
    const __FlashStringHelper* buttons[] = {Hint::back(), F("LT:Clear")};
    setButtonItemsF(buttons, countOf(buttons));
  }
}

DiagnosisConsole::DiagnosisConsole(uint8_t from, uint8_t with, bool stayed)
    : ConsoleScreen(),
      _next(SwapCheck::NO_AREA),
      _offerFrom(from),
      _offerWith(with),
      _stayed(stayed),
      _parts(false),
      _mode(Mode::SWAP),
      _board(0) {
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

  setInk(*this, Ink::STEP);
  print(F("SWAP "));
  print(from);
  print(F(" AND "));
  println(with);
  setInk(*this, Ink::TEXT);
  print(F("Both are "));
  print(value);
  print(F("; "));
  print(with);
  println(F(" is tested good."));
  println();
  printWrapped(*this, onInterface ? F("1. Switch the Expansion Interface off, and the Model I.")
                                  : F("1. Switch the Model I off."));
  printWrapped(*this, F("2. Swap the two chips, if both sit in sockets. Mind the notch."));
  printWrapped(*this, F("3. Switch on again. Leave the harness on: it remembers what failed."));
  println();
  printWrapped(*this, F("Then the tests run again, and Diagnosis says whether the fault went "
                        "with the chip. One fault at a time is assumed."));
  println();
  setInk(*this, Ink::PROMPT);
  printWrapped(*this, F("RIGHT: they are swapped. MENU: not now."));
  Globals.logger.infoF(F("Swap: offered %s and %s (%s)"), from, with, value);
}

// Every part, state by state: the ledger read again, not logged again.
void DiagnosisConsole::_printParts() {
  setPagingMode(PAGING_WAIT_BUTTON);
  Page page(*this, true);
  Ledger::read(page);
  println();
  setInk(*this, Ink::PROMPT);
  printWrapped(*this, F("Any button: back to the ledger."));
}

// The third page: whether to clear the ledger.
void DiagnosisConsole::_printClear() {
  setPagingMode(PAGING_WAIT_BUTTON);
  setInk(*this, Ink::WARN);
  printWrapped(*this, Ledger::hasAnything()
                          ? F("Clear the ledger? Everything the tests recorded is forgotten, "
                              "with the results beside the menu rows and a swap being judged.")
                          : F("Clear the ledger? Nothing is recorded."));
  println();
  setInk(*this, Ink::PROMPT);
  printWrapped(*this, F("RIGHT: clear it. MENU: keep it."));
  Globals.logger.infoF(F("Ledger: clear asked"));
}

void DiagnosisConsole::_executeOnce() {
  // Not cls(): after a page filled exactly it would wait for a button first.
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
      setInk(*this, Ink::WARN);
      printWrapped(*this, F("No link for this board."));
    }
    return;
  }
#endif
  // The ledger is read, not watched: a full page waits for a button.
  setPagingMode(PAGING_WAIT_BUTTON);

  // Whose parts: the main board that is set, an Expansion Interface's, or
  // those of both.
  const Target::Kind target = Globals.getTarget();
  setInk(*this, Ink::STEP);
  print(F("PARTS LEDGER  "));
  if (target == Target::Kind::EI_ALONE) {
    println(Globals.getTargetString());
  } else {
    print(Globals.getBoardRevisionString());
    println(target == Target::Kind::MODEL_I_WITH_EI ? F(" + EI") : F(""));
  }

  // After a swap nothing is recorded either, and the ledger says what to
  // run again.
  if (!Ledger::hasAnything()) {
    setInk(*this, Ink::TEXT);
    // An interface alone has no main board for HW Detection to probe: its
    // own check is the second test that says most there.
    printWrapped(*this, Globals.getTarget() == Target::Kind::EI_ALONE
                            ? F("Nothing is recorded yet. Bus Check and EI Check are the two that "
                                "say most; RIGHT opens the first.")
                            : F("Nothing is recorded yet. Bus Check and HW Detection are the two "
                                "that say most; RIGHT opens the first."));
    _next = (uint8_t)TestArea::BUS_CHECK;
    Ledger::logEmpty();
    printWrapped(*this, Text::pressMenuForBack());
    _showFooter();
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

  _offerFrom = page.offerFrom;
  _offerWith = page.offerWith;
  _stayed = page.stayed;
  _next = page.runAgain != SwapCheck::NO_AREA   ? page.runAgain
          : page.asked != Diagnosis::Test::NONE ? (uint8_t)SwapCheck::areaOfTest(page.asked)
                                                : SwapCheck::NO_AREA;
  // Where the ledger's test does not stand - none asked, or one that has
  // run and decided nothing - the suite it offers instead, which the log
  // has named too (Ledger::suiteOffered).
  if (page.offered != Ledger::NO_SUITE_OFFERED) {
    _next = page.offered;
    println();
    setInk(*this, Ink::PROMPT);
    if (_next == SwapCheck::NO_AREA) {
      println(F("NEXT: nothing is left to ask."));
    } else {
      print(F("NEXT: "));
      print(Ledger::areaName((TestArea)_next));
      println(F(" (RIGHT): every cell"));
    }
  }

  println();
  setInk(*this, Ink::TEXT);
  // The lower-case chip is not in the tables, which are made for a stock
  // board: its bit is not handed to them (ProbeEvidence::keepForBoard).
  if (page.hasTable && Globals.getHasLowerCaseMod() &&
      familyOf(Globals.getBoardRevision()) == BoardFamily::US) {
    printWrapped(*this, F("The lower-case chip (video bit 6) is not in the table: test it "
                          "with VRAM Tests."));
  }
  if (page.hasTable) {
    printWrapped(*this, F("Tested good means: not stuck, open or missing, at the harness's "
                          "speed. A slow or a warm-only fault passes."));
  }
  // The smallest panels have no footer to say so.
  printWrapped(*this, _next != SwapCheck::NO_AREA
                          ? F("RIGHT: the next test. LEFT: clear the ledger. MENU: back.")
                          : F("LEFT: clear the ledger. MENU: back."));
  if (_parts) {
    printWrapped(*this, F("DOWN: every part, by state."));
#if HARNESS_BOARD_MAP
    printWrapped(*this, F("UP: the board map."));
#endif
  }
  if (_offerFrom != SwapCheck::NO_PART) {
    setInk(*this, Ink::PROMPT);
    print(F("SELECT: swap "));
    println(page.offer);
  }
  _showFooter();
}

// The footer once the ledger has been read: RIGHT only where it opens a
// test, SELECT only where a swap is offered (conventions 2.4), DOWN where
// there are parts and room. The page says all of them.
void DiagnosisConsole::_showFooter() {
  const __FlashStringHelper* buttons[4] = {Hint::back(), F("LT:Clear")};
  uint8_t count = 2;
  if (_next != SwapCheck::NO_AREA) {
    buttons[count++] = F("RT:Next");
  }
  if (_offerFrom != SwapCheck::NO_PART) {
    buttons[count++] = F("SEL:Swap");
  }
  if (_parts && count < 4) {
    buttons[count++] = F("DN:Parts");
  }
#if HARNESS_BOARD_MAP
  if (_parts && count < 4) {
    buttons[count++] = F("UP:Map");
  }
#endif
  setButtonItemsF(buttons, count);
  _drawFooter();
  M1Shield.display();
}

Screen* DiagnosisConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  // The screen first, and what changes only once it is there
  // (ScreenFactory.h). Its constructor reads nothing and logs nothing.
  if (isJoystickRepeat(action, _joystickRepeat)) {
    return nullptr;  // a joystick held to one side steps once per interval
  }
  if (_mode == Mode::CLEAR) {
    if (action & BUTTON_MENU) {
      Globals.logger.infoF(F("Ledger: kept"));
      return makeScreen<DiagnosisConsole>();
    }
    if ((action & RIGHT_ANY) && pressIsDeliberate()) {
      Screen* next = makeScreen<DiagnosisConsole>();  // the empty ledger
      if (next != nullptr) {
        Globals.clearEvidence();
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
    if (action & BUTTON_MENU) {
      return makeScreen<DiagnosisConsole>(Mode::LEDGER_SEEN);
    }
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
    if (action & BUTTON_MENU) {
      return makeScreen<DiagnosisConsole>();
    }
    if ((action & RIGHT_ANY) && pressIsDeliberate()) {
      Screen* next = makeScreen<DiagnosisConsole>();
      if (next != nullptr) {
        char from[LedgerText::WORD_SIZE];
        char with[LedgerText::WORD_SIZE];
        char value[SwapCheck::VALUE_SIZE];
        bool onInterface = false;
        Ledger::describePart(_offerFrom, from, sizeof(from), value, sizeof(value), onInterface);
        Ledger::describePart(_offerWith, with, sizeof(with), value, sizeof(value), onInterface);
        Globals.logger.infoF(F("Swap: entered %s and %s"), from, with);
        Globals.beginSwap(_offerFrom, _offerWith, _stayed);
      }
      return next;
    }
    return nullptr;
  }
  if (action & BUTTON_MENU) {
    return makeScreen<MainMenu>();
  }
  if (action & LEFT_ANY) {
    return makeScreen<DiagnosisConsole>(Mode::CLEAR);
  }
  if ((action & DOWN_ANY) && _parts) {
    return makeScreen<DiagnosisConsole>(Mode::PARTS);
  }
#if HARNESS_BOARD_MAP
  if ((action & UP_ANY) && _parts) {
    return makeScreen<DiagnosisConsole>(Mode::MAP);
  }
#endif
  if ((action & BUTTON_SELECT) && _offerFrom != SwapCheck::NO_PART) {
    return makeScreen<DiagnosisConsole>(_offerFrom, _offerWith, _stayed);
  }
  if ((action & RIGHT_ANY) && _next != SwapCheck::NO_AREA) {
    Screen* test = _openNext();
    if (test != nullptr) {
      Globals.setOpenedFromDiagnosis(true);  // its MENU leads back here
    }
    return test;
  }
  return nullptr;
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
      return makeScreen<DRAMTestSuiteConsole>();
    case TestArea::VRAM:
      return makeScreen<VRAMTestSuiteConsole>();
    default:
      return makeScreen<EiRamTestSuiteConsole>();
  }
}

Screen* backToDiagnosis() {
  return Globals.takeOpenedFromDiagnosis() ? makeScreen<DiagnosisConsole>() : nullptr;
}
