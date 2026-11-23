#include "./DiagnosisConsole.h"

#include <Arduino.h>
#include <M1Shield.h>

#include "../../Buttons.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../Ledger.h"
#include "../../ScreenFactory.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../DiagnosticConsole.h"
#include "../HardwareDetectionConsole.h"
#include "../MainMenu.h"
#include "../dram/DRAMTestSuiteConsole.h"
#include "../expansion/EiCheckConsole.h"
#include "../expansion/EiRamTestSuiteConsole.h"
#include "../rom/ROMDetectionConsole.h"
#include "../video/VRAMTestSuiteConsole.h"

// Prints the ledger as it is read, and hands every call on to the reader
// that writes the log: one pass over the evidence for both.
class DiagnosisConsole::Page : public Ledger::Reader {
 public:
  explicit Page(ConsoleScreen& console)
      : asked(Diagnosis::Test::NONE),
        hasTable(true),
        _console(console),
        _suspects(0),
        _partial(false),
        _headed(0xFF),
        _used(0) {}

  Diagnosis::Test asked;  // the test the ledger asks for
  bool hasTable;

  void noTable() override {
    _log.noTable();
    hasTable = false;
    setInk(_console, Ink::WARN);
    _console.print(F("No table of parts for "));
    _console.println(Globals.getBoardRevisionString());
    setInk(_console, Ink::TEXT);
    printWrapped(_console, F("The ledger knows the Rev G main board, with an Expansion "
                             "Interface or without, and an interface alone. If this is a "
                             "Rev G, set Board Rev in the main menu: what was recorded is "
                             "kept."));
  }

  void counts(const uint8_t* byState) override {
    _log.counts(byState);
    // The bad news first, then how far the testing has got.
    _count(F("Suspect "), byState[(uint8_t)Diagnosis::PartState::SUSPECT], Ink::FAIL);
    _count(F("  Undecided "), byState[(uint8_t)Diagnosis::PartState::UNDECIDED], Ink::WARN);
    _console.println();
    _count(F("Tested good "), byState[(uint8_t)Diagnosis::PartState::TESTED_GOOD], Ink::PASS);
    _count(F("  Partly "), byState[(uint8_t)Diagnosis::PartState::PARTLY_TESTED], Ink::WARN);
    _count(F("  Not tested "), byState[(uint8_t)Diagnosis::PartState::NOT_TESTED], Ink::WARN);
    _console.println();
    // What no test reaches, and what can be said of it all the same.
    _count(F("Out of reach "), byState[(uint8_t)Diagnosis::PartState::NOT_REACHED], Ink::TEXT);
    _count(F("  Seen working "), byState[(uint8_t)Diagnosis::PartState::SEEN_WORKING], Ink::PASS);
    _count(F("  By eye "), byState[(uint8_t)Diagnosis::PartState::BY_EYE], Ink::PASS);
    _console.println();
  }

  void nothingAnswers() override {
    _log.nothingAnswers();
    setInk(_console, Ink::WARN);
    printWrapped(_console, F("Nothing answers. Is the Model I on, and the cable seated? If it "
                             "is, read on."));
  }

  void interfaceSilent() override {
    _log.interfaceSilent();
    setInk(_console, Ink::WARN);
    printWrapped(_console, F("The Expansion Interface gives no sign of itself. Is it on the "
                             "cable, and has it power? It has a supply of its own. If it has, "
                             "read on."));
  }

  void suspect(const char* part, const char* value, const char* explains, bool alone) override {
    _log.suspect(part, value, explains, alone);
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
  }

  void moreSuspects(uint8_t count) override {
    _log.moreSuspects(count);
    setInk(_console, Ink::TEXT);
    _console.print(F("...and "));
    _console.print(count);
    _console.println(F(" more"));
  }

  void failure(const char* what, Ledger::Failure kind) override {
    _log.failure(what, kind);
    if (_headed != (uint8_t)kind) {
      _headed = (uint8_t)kind;
      _console.println();
      setInk(_console, Ink::WARN);
      _console.println(kind == Ledger::Failure::NOT_EXPLAINED ? F("FAILED, AND NO PART EXPLAINS IT")
                       : kind == Ledger::Failure::COMES_AND_GOES ? F("COMES AND GOES")
                                                                 : F("FAILED"));
    }
    setInk(_console, Ink::TEXT);
    _console.print(' ');
    _console.println(what);
  }

  void next(Diagnosis::Test test, uint16_t decides) override {
    _log.next(test, decides);
    asked = test;
    if (_partial) {
      setInk(_console, Ink::TEXT);
      printWrapped(_console, F("~ explains part of what failed: more than one fault."));
    }
    if (test == Diagnosis::Test::NONE) {
      return;  // the screen says what else there is to run
    }
    _console.println();
    setInk(_console, Ink::PROMPT);
    _console.print(F("NEXT: "));
    _console.print(Ledger::testName(test));
    _console.print(F(" (RIGHT), about "));
    _console.print(decides);
    _console.println(F(" faults"));
  }

  void stateBegin(Diagnosis::PartState state, uint8_t count) override {
    _log.stateBegin(state, count);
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
    _log.word(text);
    // The console is the display's width less a pixel at each side, and its
    // text is 6 pixels to the character (Texts.cpp).
    const uint16_t columns = (uint16_t)((M1Shield.getScreenWidth() - 2) / 6);
    const uint8_t length = (uint8_t)strlen(text);
    if (_used != 0 && (uint16_t)(_used + 1 + length) > columns) {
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
    _log.stateEnd();
    if (_used != 0) {
      _console.println();
    }
  }

 private:
  void _count(const __FlashStringHelper* label, uint8_t count, uint16_t inkWhenAny) {
    setInk(_console, Ink::TEXT);
    _console.print(label);
    setInk(_console, count != 0 ? inkWhenAny : Ink::TEXT);
    _console.print(count);
  }

  ConsoleScreen& _console;
  Ledger::LogReader _log;
  uint8_t _suspects;
  bool _partial;    // a suspect was marked as explaining only part
  uint8_t _headed;  // the kind of failure whose heading is printed
  uint8_t _used;    // columns used on the line of words
};

DiagnosisConsole::DiagnosisConsole() : ConsoleScreen(), _next(Next::NONE) {
  setTitleF(F("Diagnosis"));
  const __FlashStringHelper* buttons[] = {Hint::back(), F("LT:Clear"), F("RT:Next")};
  setButtonItemsF(buttons, countOf(buttons));
}

void DiagnosisConsole::_executeOnce() {
  cls();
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

  if (Globals.getEvidence().empty()) {
    setInk(*this, Ink::TEXT);
    printWrapped(*this, F("Nothing is recorded yet. Bus Check and HW Detection are the two "
                          "that say most; RIGHT opens the first."));
    _next = Next::BUS_CHECK;
    Globals.logger.infoF(F("Ledger: empty"));
    printWrapped(*this, Text::pressMenuForBack());
    return;
  }

  Ledger::logBegin();
  Page page(*this);
  Ledger::read(page);
  Ledger::logEnd();

  _next = page.asked == Diagnosis::Test::BUS_CHECK       ? Next::BUS_CHECK
          : page.asked == Diagnosis::Test::HW_DETECTION  ? Next::HW_DETECTION
          : page.asked == Diagnosis::Test::ROM_DETECTION ? Next::ROM_DETECTION
          : page.asked == Diagnosis::Test::EI_CHECK      ? Next::EI_CHECK
                                                         : Next::NONE;
  if (_next == Next::NONE && page.hasTable) {
    // The probes have asked what they can. The two suites go further than
    // the quick probes of hardware detection: every cell, every pattern.
    // Both are a Model I's: with an interface alone there is nothing at
    // their addresses. The interface's memory has a suite of its own.
    const bool mainBoard = target != Target::Kind::EI_ALONE;
    if (mainBoard && Globals.getLastOutcomeMark(TestArea::DRAM) == nullptr) {
      _next = Next::DRAM_TESTS;
    } else if (mainBoard && Globals.getLastOutcomeMark(TestArea::VRAM) == nullptr) {
      _next = Next::VRAM_TESTS;
    } else if (Target::hasExpansionInterface(target) &&
               Globals.getLastOutcomeMark(TestArea::EI_RAM) == nullptr) {
      _next = Next::EI_RAM_TESTS;
    }
    println();
    setInk(*this, Ink::PROMPT);
    if (_next == Next::NONE) {
      println(F("NEXT: nothing is left to ask."));
    } else {
      print(F("NEXT: "));
      print(_next == Next::DRAM_TESTS   ? F("DRAM Tests")
            : _next == Next::VRAM_TESTS ? F("VRAM Tests")
                                        : F("EI RAM"));
      println(F(" (RIGHT): every cell"));
    }
  }

  println();
  setInk(*this, Ink::TEXT);
  printWrapped(*this, F("Tested good means: not stuck, open or missing, at the harness's "
                        "speed. A slow or a warm-only fault passes."));
  // The smallest panels have no footer to say so.
  printWrapped(*this, F("RIGHT: the next test. LEFT: forget all of this. MENU: back."));
}

Screen* DiagnosisConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    return makeScreen<MainMenu>();
  }
  if (action & LEFT_ANY) {
    Globals.clearEvidence();
    return makeScreen<DiagnosisConsole>();  // the empty ledger
  }
  if (action & RIGHT_ANY) {
    switch (_next) {
      case Next::BUS_CHECK:
        return makeScreen<DiagnosticConsole>(true);
      case Next::HW_DETECTION:
        return makeScreen<HardwareDetectionConsole>();
      case Next::ROM_DETECTION:
        return makeScreen<ROMDetectionConsole>();
      case Next::EI_CHECK:
        return makeScreen<EiCheckConsole>();
      case Next::DRAM_TESTS:
        return makeScreen<DRAMTestSuiteConsole>();
      case Next::VRAM_TESTS:
        return makeScreen<VRAMTestSuiteConsole>();
      case Next::EI_RAM_TESTS:
        return makeScreen<EiRamTestSuiteConsole>();
      default:
        return nullptr;
    }
  }
  return nullptr;
}
