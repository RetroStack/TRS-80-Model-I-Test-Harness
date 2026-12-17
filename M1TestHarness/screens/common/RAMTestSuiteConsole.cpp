#include "./RAMTestSuiteConsole.h"

#include <Arduino.h>
#include <Model1.h>

#include "../../BusIo.h"
#include "../../BusScope.h"
#include "../../Buttons.h"
#include "../../ConsoleAccess.h"
#include "../../ConsoleFit.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../EiChecks.h"
#include "../../FlashList.h"
#include "../../ProbeEvidence.h"
#include "../../RamTests.h"
#include "../../ScreenFactory.h"
#include "../../Soak.h"
#include "../../StatusLed.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../../memory_map.h"
#include "../diagnosis/DiagnosisConsole.h"
#include "../dram/DRAMMenu.h"
#include "../expansion/ExpansionMenu.h"
#include "../video/VideoMenu.h"
#include "./RamSingleTestMenu.h"

// What the algorithms in RamTests.h run on here: the bus (BusIo.h), and
// what the suite adds to it - one progress dot on the console for every
// phase, and each wrong byte counted in the bank it was found in.
struct RAMTestSuiteConsole::Io : Model1Io {
  explicit Io(RAMTestSuiteConsole& console)
      : _console(console),
        _tested(console._testedBits),
        _start(console._rangeStart),
        _totals(console._bankTotals) {}

  // Straight to the library, past Model1Io's guard: runSpecializedTest()
  // has kept the whole range out of both blocks WriteGuard.h refuses
  // (MemoryMap::checkTestRange) before it takes the bus, and the run's
  // timing is the test's.
  void write(uint16_t address, uint8_t value) {
    Model1.writeMemory(address, value);
  }
  uint8_t testedBits() const {
    return _tested;
  }
  void fault(uint16_t address, uint8_t diff) {
    _totals.add(RamTests::bankOf(_start, address), diff);
  }
  // A phase of a pass begins. This is also where the operator can stop the
  // run: MENU is sampled here, between the loops that read and write and
  // never inside them. A phase over 48 KB takes seconds, so the button has
  // to be held - a tap between two samples is not seen.
  bool step() {
    _console.print('.');
    if (menuHeld()) {
      _console._stopRequested = true;
    }
    return !_console._stopRequested;
  }

 private:
  RAMTestSuiteConsole& _console;
  uint8_t _tested;  // the bits that are memory in the range under test
  uint16_t _start;
  RamTests::BankTotals& _totals;
};

// What each memory is called, and where what it finds goes: what its lines
// in the serial log begin with, the probe group a wrong bit is evidence in,
// and the name the ledger's line gives the run; the title is _screenName().
// Told apart with `if`: a switch that only picks values can become a table
// in RAM.
RAMTestSuiteConsole::RAMTestSuiteConsole(TestArea memory, RamTests::PassSet passes)
    : ConsoleScreen() {
  if (memory == TestArea::VRAM) {
    _tag = F("VRAM");
    _probes = Probes::VIDEO_BIT;
    _evidence = F("VRAM test");
  } else if (memory == TestArea::EI_RAM) {
    _tag = F("EI RAM");
    _probes = Probes::DRAM_BIT;
    _evidence = F("EI RAM test");
  } else {
    _tag = F("DRAM");
    _probes = Probes::DRAM_BIT;
    _evidence = F("DRAM test");
  }
  _area = memory;
  _passes = passes;
  _eiFirstBank = 0;
  _eiBankCount = EiChecks::BANKS;
  _phase = Phase::INTRO;
  _stopRequested = false;
  _soak = false;
  _testedBits = 0xFF;
  _rangeStart = 0;
  _bankTotals.clear();
  _summary.valid = false;

  setTitleF(_screenName());

  // SELECT soaks the whole suite; one algorithm alone has no soak.
  const __FlashStringHelper* buttons[] = {Hint::back(), F("RT:Start"), F("SEL:Soak")};
  setButtonItemsF(buttons, passes == RamTests::ALL_PASSES ? countOf(buttons) : 2);
}

void RAMTestSuiteConsole::_executeOnce() {
  if (_area == TestArea::VRAM) {
    _introVram();
  } else if (_area == TestArea::EI_RAM) {
    _introEi();
  } else {
    _introDram();
  }
}

void RAMTestSuiteConsole::_runSuite() {
  if (_area == TestArea::VRAM) {
    _runVram();
  } else if (_area == TestArea::EI_RAM) {
    _runEi();
  } else {
    _runDram();
  }
}

// Told apart with `if`, as the constructor's: a switch over the areas can
// become a table in RAM.
Screen* RAMTestSuiteConsole::menuOf(TestArea memory) {
  if (memory == TestArea::VRAM) {
    return makeScreen<VideoMenu>();
  }
  if (memory == TestArea::EI_RAM) {
    return makeScreen<ExpansionMenu>();
  }
  return makeScreen<DRAMMenu>();
}

const __FlashStringHelper* RAMTestSuiteConsole::titleOf(TestArea memory, bool whole) {
  if (memory == TestArea::VRAM) {
    return whole ? ScreenName::vramTests() : ScreenName::vramSingle();
  }
  if (memory == TestArea::EI_RAM) {
    return whole ? ScreenName::eiRam() : ScreenName::eiSingle();
  }
  return whole ? ScreenName::dramTests() : ScreenName::dramSingle();
}

// The suite does not start by itself: it overwrites memory, and the operator
// says when - except in a run of all tests from Diagnosis, which the operator
// started with TESTMod Yes (RunAll.h). The memory's _executeOnce() has shown
// what is about to be tested; RIGHT asks for the run, or the run of all tests
// has, and it starts here, in loop() - a run blocks for minutes and must not
// be started from inside a button handler.
void RAMTestSuiteConsole::loop() {
  ConsoleScreen::loop();

  if (_phase == Phase::AGAIN_REQUESTED) {
    _printSummary(true);
    _phase = Phase::DONE;
    return;
  }
  if (_phase != Phase::START_REQUESTED) {
    return;
  }
  _phase = Phase::RUNNING;
  _stopRequested = false;
  showOneHint(*this, Hint::holdToStop());
  Paging::newPage(*this);
  // The lines of the passes are progress: when the page is full it is cleared
  // and the run goes on. With the default it would wait there, with the bus
  // held, for a button or five seconds.
  setAutoClearPaging(*this);
  if (_runsWholeSuite()) {
    Globals.clearLastOutcome(_area);  // until this run has a verdict
  }
  _runSuite();
  _phase = Phase::DONE;
  if (_summary.valid) {
    const __FlashStringHelper* buttons[] = {Hint::back(), F("RT:Summary")};
    showHints(*this, buttons, countOf(buttons));
  } else {
    showOneHint(*this, Hint::back());
  }
}

Screen* RAMTestSuiteConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (action & BUTTON_MENU) {
    if (Screen* back = backToDiagnosis()) {
      return back;
    }
    // A run of chosen algorithms leads back to their list, to pick the next
    // one; the whole suite to its menu.
    if (!_runsWholeSuite()) {
      return makeScreen<RamSingleTestMenu>(_area);
    }
    return menuOf(_area);
  }

  if ((action & RIGHT_ANY) && _phase == Phase::GATE && pressIsDeliberate()) {
    _phase = Phase::START_REQUESTED;  // loop() starts the run
    return nullptr;
  }
  if ((action & BUTTON_SELECT) && _phase == Phase::GATE && _runsWholeSuite() &&
      pressIsDeliberate()) {
    _soak = true;
    _phase = Phase::START_REQUESTED;
    return nullptr;
  }
  if ((action & RIGHT_ANY) && _phase == Phase::DONE && _summary.valid) {
    _phase = Phase::AGAIN_REQUESTED;  // loop() prints it, as the run did
    oneActionPerPress();              // once a press, however long it is held
    return nullptr;
  }

  return nullptr;
}

// The introduction ended without anything to start: the reason and the
// prompt to go back are on the screen, and only MENU does something. The
// suite has not run: the result of its last run goes, and the report says
// skipped.
void RAMTestSuiteConsole::_cannotStart() {
  _keepNoVerdict(NoVerdict::SKIPPED);
  StatusLed::off();
  _phase = Phase::DONE;
  showOneHint(*this, Hint::back());
}

void RAMTestSuiteConsole::_beginIntro() {
  Paging::newPage(*this);
  setTextInk(*this);
}

bool RAMTestSuiteConsole::_runsWholeSuite() const {
  return _passes == RamTests::ALL_PASSES;
}

// Not inlined: one copy for its callers.
__attribute__((noinline)) void RAMTestSuiteConsole::_keepNoVerdict(NoVerdict why) {
  if (_runsWholeSuite()) {
    Globals.setLastOutcome(_area, why);
  }
}

const __FlashStringHelper* RAMTestSuiteConsole::_screenName() const {
  return titleOf(_area, _runsWholeSuite());
}

void RAMTestSuiteConsole::_printPasses() {
  const uint8_t count = RamTests::passCount(_passes);
  print(count);
  printLine(*this, count == 1 ? TX(" pass") : TX(" passes"));
  if (_runsWholeSuite()) {
    return;
  }
  // The passes of a set that is not the suite are those of one algorithm:
  // the first of them names it.
  for (uint8_t pass = 0; pass < RamTests::PASS_COUNT; pass++) {
    if (RamTests::hasPass(_passes, pass)) {
      printText(*this, TX("Only: "));
      println(algorithmName(RamTests::passAt(pass).algorithm, isSmallDisplay()));
      return;
    }
  }
}

void RAMTestSuiteConsole::_printStartPrompt() {
  printWrappedIn(*this, Ink::WARN,
                 _area == TestArea::VRAM ? TX("This test overwrites the video RAM.")
                                         : TX("This test overwrites the tested RAM."));
  printWrapped(*this, Text::powerCycleNotice());
  println();

  setInk(*this, Ink::PROMPT);
  printWrapped(*this,
               TX("Press RIGHT to start, MENU to go back. While it runs: hold MENU to stop."));
  if (_runsWholeSuite()) {
    printWrapped(*this, TX("SELECT: run it again and again until MENU is held (soak)."));
  }
  setTextInk(*this);
  // Asked for: RIGHT starts it from here on - or a run of all tests, which
  // opened it, at once (loop()).
  _phase = RunAll::goesOn(Globals.getRun().phase) && Globals.isOpenedFromDiagnosis()
               ? Phase::START_REQUESTED
               : Phase::GATE;
}

void RAMTestSuiteConsole::close() {
  closeLedOff(*this);
}

void RAMTestSuiteConsole::_printIcReferences(RamIcNames::RamBanks banks, uint8_t bankCount) {
  for (uint8_t bank = 0; bank < bankCount; bank++) {
    if (bankCount > 1) {
      print((const __FlashStringHelper*)RamIcNames::bankAt(banks, bank)->board);
      print(F(": "));
    } else {
      printText(*this, TX("IC References: "));
    }
    // A chip's name whole, on the next line where it does not fit this one:
    // it is the chip to pull.
    uint8_t used =
        (uint8_t)(bankCount > 1 ? strlen_P(RamIcNames::bankAt(banks, bank)->board) + 2 : 15);
    const uint8_t columns = consoleColumns();
    for (uint8_t b = 0; b < 8; b++) {
      const uint8_t length = (uint8_t)strlen_P(RamIcNames::bankAt(banks, bank)->ics[b]);
      if (b > 0 && !ConsoleFit::nameFits(used, length, columns)) {
        println(',');
        print(F("  "));
        used = 2;
      } else if (b > 0) {
        print(',');
        used++;
      }
      print((const __FlashStringHelper*)RamIcNames::bankAt(banks, bank)->ics[b]);
      used = (uint8_t)(used + length);
    }
    println();
  }
}

void RAMTestSuiteConsole::_printIcNameNote() {
  // The interface's chips have the same names next to every main board, and
  // an interface alone has no board revision: the note is the main board's.
  if (_area == TestArea::EI_RAM) {
    return;
  }
  const BoardRevision revision = Globals.getBoardRevision();
  if (familyOf(revision) == BoardFamily::JAPANESE) {
    printWrapped(*this, TX("IC names: Japanese board, from the TEC 20 and 50 schematics."));
  } else if (revision == BoardRevision::UNKNOWN) {
    printWrapped(*this, TX("IC names: US board. Japanese board? Set Board Rev in the main menu."));
  }
}

namespace {

// What a pass is called, by algorithm (RamTests::Algorithm).
constexpr char RAM_ALGORITHM_NAMES[] PROGMEM =
    "Repeated Write\0"
    "Repeated Read\0"
    "Checkerboard\0"
    "Walking Ones\0"
    "Walking Zeros\0"
    "March C-\0"
    "Moving Inversion\0"
    "March SS\0"
    "March LA\0"
    "Read Destructive\0"
    "Address Uniqueness\0"
    "Retention\0";
static_assert(FlashList::entries(RAM_ALGORITHM_NAMES) == RamTests::ALGORITHM_COUNT,
              "a name for every algorithm");
const uint8_t RAM_ALGORITHM_NAME_SIZE = FlashList::longest(RAM_ALGORITHM_NAMES) + 1;

// The same for a panel that shows 21 characters to the line: with the dots
// and the result, a pass is still one line there.
constexpr char RAM_ALGORITHM_SHORT_NAMES[] PROGMEM =
    "RepWrite\0"
    "RepRead\0"
    "Checker\0"
    "Walk1\0"
    "Walk0\0"
    "MarchC-\0"
    "MovInv\0"
    "MarchSS\0"
    "MarchLA\0"
    "RdDestr\0"
    "AddrUnq\0"
    "Reten\0";
static_assert(FlashList::entries(RAM_ALGORITHM_SHORT_NAMES) == RamTests::ALGORITHM_COUNT,
              "a short name for every algorithm");
static_assert(FlashList::longest(RAM_ALGORITHM_SHORT_NAMES) <= 8,
              "a short name leaves room for the dots and the result on 21 columns");

// Room for the longest label of a pass, "Read Destructive 0xAA x5", and its
// end.
const uint8_t RAM_PASS_LABEL_SIZE = RAM_ALGORITHM_NAME_SIZE + 9;

}  // namespace

const __FlashStringHelper* RAMTestSuiteConsole::algorithmName(RamTests::Algorithm algorithm,
                                                              bool compact) {
  return (const __FlashStringHelper*)FlashList::nth(
      compact ? RAM_ALGORITHM_SHORT_NAMES : RAM_ALGORITHM_NAMES, (uint8_t)algorithm);
}

// The line a pass begins with: its name and what it is run with, as in
// "Checkerboard inverted" or "Read Destructive 0xAA x5". The dots of its
// progress and its result follow on the same line, which is why the names
// are short: 40 characters is what a 240-pixel panel shows.
//
// `out` gets the label; it must hold RAM_PASS_LABEL_SIZE characters. The
// console and the log both print it from there.
//
// compact: for a panel 21 characters wide, "RdDestr AA" - a short name, and
// the pattern without what goes without saying.
void RAMTestSuiteConsole::_passLabel(const RamTests::Pass& pass, bool compact, char* out) {
  strcpy_P(out, (PGM_P)algorithmName(pass.algorithm, compact));
  char* end = out + strlen(out);
  switch (pass.algorithm) {
    case RamTests::Algorithm::REPEATED_WRITE:
    case RamTests::Algorithm::REPEATED_READ:
    case RamTests::Algorithm::CHECKERBOARD:
      if (compact) {
        strcpy_P(end, pass.argument != 0 ? PSTR(" n") : PSTR(" i"));
      } else {
        strcpy_P(end, pass.argument != 0 ? PSTR(" normal") : PSTR(" inverted"));
      }
      break;
    case RamTests::Algorithm::READ_DESTRUCTIVE:
      if (compact) {
        snprintf_P(end, 10, PSTR(" %02X"), pass.argument);
      } else {
        snprintf_P(end, 10, PSTR(" 0x%02X x%u"), pass.argument, RamTests::READ_DESTRUCTIVE_READS);
      }
      break;
    case RamTests::Algorithm::MOVING_INVERSION:
    case RamTests::Algorithm::ADDRESS_UNIQUENESS:
    case RamTests::Algorithm::RETENTION:
      snprintf_P(end, 10, compact ? PSTR(" %02X") : PSTR(" 0x%02X"), pass.argument);
      break;
    default:
      break;
  }
}

// One pass of the suite (RamTests::PASSES) on the range.
__attribute__((noinline)) RamTests::Result RAMTestSuiteConsole::_runPass(uint8_t index,
                                                                         uint16_t start,
                                                                         uint16_t length,
                                                                         TestOutcome found) {
  // The console shows the label that fits it; the log always the full one.
  char label[RAM_PASS_LABEL_SIZE];
  _passLabel(RamTests::passAt(index), isSmallDisplay(), label);
  setInk(*this, Ink::STEP);
  print(label);
  print(' ');
  setTextInk(*this);
  _passLabel(RamTests::passAt(index), false, label);

  Io io(*this);
  const RamTests::Result result = RamTests::runPass(io, index, start, length);

  if (_stopRequested) {
    // Ended early by the operator: what it read until then, and no verdict -
    // the rest of its range was not read.
    setInk(*this, Ink::WARN);
    printText(*this, TX(" stopped"));
    if (result.totalErrors != 0) {
      print(F(" ("));
      print(result.totalErrors);
      print(')');
    }
    println();
    setTextInk(*this);
    logWarn(TX("%S: %s stopped errors=%lu"), _tag, label, (unsigned long)result.totalErrors);
    return result;
  }

  // What the pass found, on its own line: the dots are where it is read.
  const TestOutcome outcome = outcomeOf(result.totalErrors != 0);
  setInk(*this, inkOf(outcome));
  print(' ');
  print(Text::outcomeWord(outcome));
  if (outcome == TestOutcome::FAIL) {
    print(F(" ("));
    print(result.totalErrors);
    print(')');
  }
  println();
  setTextInk(*this);

  // One line per pass, as it ends: a run takes minutes, and whoever watches
  // the log sees where it is. The suites hold the bus with DRAM refresh
  // running, so the few milliseconds a line takes cost nothing. Errors at
  // the level the run has so far: a warning where the canary already
  // distrusts the takeover, as the chip lines are then (_logChips()).
  if (outcome == TestOutcome::PASS) {
    logInfo(TX("%S: %s errors=0"), _tag, label);
  } else {
    logByOutcome(found, TX("%S: %s errors=%lu first=%04X exp=%02X bits=%02X"), _tag, label,
                 (unsigned long)result.totalErrors, result.firstAddress, result.firstExpected,
                 result.firstDiff);
  }

  return result;
}

void RAMTestSuiteConsole::runSpecializedTest(uint16_t start, uint32_t requestedLength,
                                             RamIcNames::RamBanks banks, uint8_t bankCount,
                                             uint8_t testedBits) {
  _testedBits = testedBits;
  _rangeStart = start;
  _bankTotals.clear();

  // Every algorithm writes the whole range, so a range that must not be
  // written is refused before the bus is taken.
  const MemoryMap::RangeCheck check = MemoryMap::checkTestRange(start, requestedLength);
  if (check != MemoryMap::RangeCheck::OK) {
    const __FlashStringHelper* reason = F("Range touches 37E0-37FF");
    if (check == MemoryMap::RangeCheck::EMPTY) {
      reason = F("Length is 0");
    } else if (check == MemoryMap::RangeCheck::PAST_END) {
      reason = F("Range runs past FFFF");
    } else if (check == MemoryMap::RangeCheck::TOUCHES_KEYBOARD) {
      reason = F("Range touches 3800-3BFF");
    }
    printLineIn(*this, Ink::FAIL, TX("ERROR: test range refused"));
    println(reason);
    logErr(TX("%S: RESULT SKIPPED start=%04X length=%lu: %S"), _tag, start,
           (unsigned long)requestedLength, reason);
    _keepNoVerdict(NoVerdict::SKIPPED);
    StatusLed::off();
    printPrompt(*this, Text::pressMenuForBack());
    return;
  }
  const uint16_t length = (uint16_t)requestedLength;  // fits once the check has passed

  const uint8_t passesToRun = RamTests::passCount(_passes);
  // The board is part of what the IC names in the lines that follow mean;
  // soak= last, so that a search for the line's start still finds it.
  logInfo(TX("%S: START range=%04X-%04X tested=%02X passes=%u board=%S soak=%S"), _tag, start,
          (uint16_t)(start + (length - 1)), testedBits, passesToRun,
          Globals.getBoardRevisionString(), Text::yesNo(_soak));
  const unsigned long startedAt = millis();

  // Before a wrong byte is counted against a chip, and before anything is
  // written: does this takeover read the ROM as the earlier ones did? Where
  // it does not, the bus is taken again, up to twice (acquireTrusted()).
  // Asked once more when the passes are done, then without a retry. The
  // lines written while the run goes on are at the level it has so far.
  BusScope bus;
  bool busTrusted = false;
  if (!acquireTrusted(bus, _screenName(), busTrusted)) {
    _keepNoVerdict(NoVerdict::SKIPPED);
    showBusRefused(*this, _tag);
    return;
  }
  StatusLed::working();
  // The run holds the bus for minutes; a panel without a footer says in the
  // title how to stop it, until the bus is back.
  cueInTitle(*this, Hint::holdToStop());
  setTextInk(*this);
  const TestOutcome found = busTrusted ? TestOutcome::FAIL : TestOutcome::INCONCLUSIVE;

  // The per-bit totals are kept per bank in _bankTotals, filled in as the
  // algorithms report each wrong byte. Only the overall count is added up here.
  uint32_t totalErrorsOverall = 0;
  RamTests::Result firstFailed = {};  // the first pass that found something
  RamTests::PassSet failed = 0;       // the passes that found something
  uint8_t started = 0;                // how many passes have begun
  // A soak runs the passes lap after lap; a lap MENU stops is taken back,
  // and only the laps that ran to their end count (Soak.h). Stopped in its
  // first lap, nothing has counted: that lap is kept, and the soak ends as a
  // stopped run.
  Soak::Laps& laps = _summary.soak;  // what the summary says of it
  laps.clear();
  for (;;) {
    const RamTests::BankTotals lapStart = _bankTotals;
    const uint32_t errorsBefore = totalErrorsOverall;
    const RamTests::Result firstBefore = firstFailed;
    const RamTests::PassSet failedBefore = failed;
    started = 0;
    if (_soak) {
      printLaps(*this, _summary.soak, false);
    }
    for (uint8_t pass = 0; pass < RamTests::PASS_COUNT && !_stopRequested; pass++) {
      if (!RamTests::hasPass(_passes, pass)) {
        continue;
      }
      // 5% before the first pass, and short of 100% before the last.
      setProgressValue((uint8_t)(5 + (90U * started) / passesToRun));
      started++;
      const RamTests::Result result = _runPass(pass, start, length, found);
      if (result.totalErrors != 0) {
        if (failed == 0) {
          firstFailed = result;
        }
        failed |= (RamTests::PassSet)1 << pass;
      }
      totalErrorsOverall += result.totalErrors;
    }
    if (!_soak) {
      break;
    }
    const uint32_t soakMs = millis() - startedAt;
    if (_stopRequested) {
      if (laps.done != 0) {
        // What the dropped lap found is in its pass lines; summed here, as
        // the intermittent fault a soak looks for may show only in it.
        logWarn(TX("%S: SOAK lap %u dropped, stopped errors=%lu"), _tag, (uint16_t)(laps.done + 1),
                (unsigned long)(totalErrorsOverall - errorsBefore));
        _bankTotals = lapStart;
        totalErrorsOverall = errorsBefore;
        firstFailed = firstBefore;
        failed = failedBefore;
      }
      break;
    }
    const uint32_t lapErrors = totalErrorsOverall - errorsBefore;
    laps.lapEnded(lapErrors != 0, soakMs);
    if (lapErrors != 0) {
      logByOutcome(found, TX("%S: SOAK lap %u failed, minute %u errors=%lu"), _tag, laps.done,
                   Soak::minuteOf(soakMs), (unsigned long)lapErrors);
    }
    if (laps.reportDue(soakMs)) {
      logInfo(TX("%S: SOAK minute %u laps=%u failing=%u"), _tag, Soak::minuteOf(soakMs), laps.done,
              laps.failing);
    }
  }
  // A soak with laps behind it has a verdict, whatever MENU stopped.
  const bool soaked = _soak && laps.done != 0;
  if (soaked) {
    _stopRequested = false;
    started = passesToRun;
    logInfo(TX("%S: SOAK laps=%u failing=%u first=%u last=%u (minutes)"), _tag, laps.done,
            laps.failing, laps.firstMinute, laps.lastMinute);
    waitForMenuRelease();  // the press that ended the soak does not also leave the screen
  }

  // One algorithm alone that found nothing may have found nothing because
  // nothing is there: six of them pass where a chip is missing. Each bank is
  // asked whether every tested bit keeps two values; a bit that does not is
  // a fault, counted as one wrong byte in its bank (RamTests::checkTwoValues).
  if (!_stopRequested && !_runsWholeSuite() && totalErrorsOverall == 0) {
    Io io(*this);
    const uint8_t banksFound = RamTests::checkTwoValues(io, start, length);
    if (banksFound != 0) {
      logByOutcome(found, TX("%S: memory that keeps no two values in %u bank(s)"), _tag,
                   banksFound);
      totalErrorsOverall += banksFound;
    }
  }

  if (!_stopRequested) {
    busTrusted = busCanaryAgrees(_screenName(), true) && busTrusted;
  }

  // All reads and writes are done: give the bus back before the summary,
  // which can wait at a paging prompt.
  bus.release();
  cueInTitle(*this, _screenName());
  const unsigned long elapsedMs = millis() - startedAt;

  // What the summary is printed from, now and again on RIGHT.
  uint8_t banksTested = RamTests::bankCount(length);
  if (banksTested > bankCount) {
    banksTested = bankCount;
  }
  _summary.valid = true;
  _summary.stopped = _stopRequested;
  _summary.busTrusted = busTrusted;
  _summary.kept = true;
  _summary.outcome = TestOutcome::INCONCLUSIVE;
  _summary.banks = banks;
  _summary.banksTested = banksTested;
  _summary.passesToRun = passesToRun;
  _summary.started = started;
  _summary.length = length;
  _summary.totalErrors = totalErrorsOverall;
  _summary.failed = failed;
  _summary.firstAddress = firstFailed.firstAddress;
  _summary.firstExpected = firstFailed.firstExpected;
  _summary.firstDiff = firstFailed.firstDiff;
  _finishRun(start, elapsedMs);
}

// What follows the passes, from _summary: the verdict, the evidence for the
// ledger, the log's RESULT line and the summary on the screen. Not inlined:
// in runSpecializedTest's frame, behind its arrays, every local of it would
// be out of the reach of the AVR's short loads and stores.
__attribute__((noinline)) void RAMTestSuiteConsole::_finishRun(uint16_t start,
                                                               unsigned long elapsedMs) {
  if (_stopRequested) {
    // Stopped by the operator in pass `started` (counted from 1). There is no
    // verdict: passes that did not run have not found anything, which is not
    // the same as there being nothing to find. What the passes that ran
    // counted is kept, chip by chip, in the log and on the screen - with no
    // mark and nothing for the ledger. The line a log is searched for last.
    StatusLed::off();  // no verdict: nothing to report
    _keepNoVerdict(NoVerdict::ABORTED);
    // The chips at the error level: what the passes counted are real reads.
    _logChips(TestOutcome::FAIL);
    logWarn(TX("%S: RESULT ABORTED pass=%u errors=%lu ms=%lu"), _tag, _summary.started,
            (unsigned long)_summary.totalErrors, elapsedMs);
    // The lines of the passes that ran stay on the screen, with what each
    // of them found.
    _printSummary(false);
    waitForMenuRelease();  // the press that stopped the run does not also leave the screen
    return;
  }
  setProgressValue(100);

  // A takeover that reads the ROM differently says nothing about the RAM,
  // whether it found errors or none.
  const TestOutcome outcome =
      _summary.busTrusted ? outcomeOf(_summary.totalErrors != 0) : TestOutcome::INCONCLUSIVE;
  _summary.outcome = outcome;
  if (_runsWholeSuite()) {
    Globals.setLastOutcome(_area, outcome);
  }

  // The LED and the log have the verdict before the screen has all of it:
  // the summary below waits for a button at every page break, and three
  // banks are more than a page. Neither someone who watches the LED nor a
  // captured log may wait with it. The chips first, the line a log is
  // searched for last.
  StatusLed::show(outcome);
  _logChips(outcome);
  // For the diagnosis, bit by bit and bank by bank - unless the takeover is
  // not to be trusted. A bit without errors counts as passed only when the
  // whole suite ran over the whole bank.
  if (_summary.busTrusted) {
    Probes::Findings findings;
    findings.clear();
    // The Expansion Interface's memory is DRAM as well: its banks follow the
    // main board's.
    const bool isDram = _probes == Probes::DRAM_BIT;
    const uint8_t firstBank =
        isDram ? (uint8_t)((start - MemoryMap::DRAM_START) / RamTests::BANK_BYTES) : 0;
    for (uint8_t bank = 0; bank < _summary.banksTested; bank++) {
      uint8_t wrong = 0;
      for (uint8_t b = 0; b < 8; b++) {
        wrong = (uint8_t)(wrong | (_bankTotals.bitErrors[bank][b] != 0 ? (1 << b) : 0));
      }
      const bool whole = _runsWholeSuite() &&
                         (isDram ? _summary.length >= (uint32_t)(bank + 1) * RamTests::BANK_BYTES
                                 : _summary.length == (uint32_t)(MemoryMap::VIDEO_RAM_END -
                                                                 MemoryMap::VIDEO_RAM_START));
      if (firstBank + bank < Probes::DRAM_BANKS) {
        ProbeEvidence::ofRamBank(_probes, (uint8_t)(firstBank + bank), _testedBits, wrong, whole,
                                 findings);
      }
    }
    ProbeEvidence::keepForBoard(Globals.getBoardRevision(), Globals.getHasLowerCaseMod(), findings);
    // Only the whole suite ends a swap's wait for it (SwapCheck::runAgain()).
    _summary.kept = Globals.recordEvidence(findings, _evidence, _area, _runsWholeSuite());
  }

  if (outcome == TestOutcome::INCONCLUSIVE) {
    logWarn(TX("%S: RESULT INCONCLUSIVE errors=%lu ms=%lu, ROM canary"), _tag,
            (unsigned long)_summary.totalErrors, elapsedMs);
  } else if (outcome == TestOutcome::PASS) {
    logInfo(TX("%S: RESULT PASS errors=0 ms=%lu"), _tag, elapsedMs);
  } else if (_summary.failed == 0) {
    // No pass found anything; the check of two values after them did.
    logErr(TX("%S: RESULT FAIL errors=%lu no two values kept ms=%lu"), _tag,
           (unsigned long)_summary.totalErrors, elapsedMs);
  } else {
    logErr(TX("%S: RESULT FAIL errors=%lu first=%04X exp=%02X bits=%02X failedPasses=%u ms=%lu"),
           _tag, (unsigned long)_summary.totalErrors, _summary.firstAddress, _summary.firstExpected,
           _summary.firstDiff, RamTests::passCount(_summary.failed), elapsedMs);
  }

  // The result first, and what it is the result of: the introduction with
  // the range was cleared when the run began.
  _printSummary(true);
}

// The chips of the bits with errors, at the level of `outcome`: errors where
// they are, warnings where the ROM canary makes the run INCONCLUSIVE - the
// screen names no chip then, and the log does not blame one either.
void RAMTestSuiteConsole::_logChips(TestOutcome outcome) {
  for (uint8_t bank = 0; bank < _summary.banksTested; bank++) {
    for (uint8_t b = 0; b < 8; b++) {
      const uint32_t errors = _bankTotals.bitErrors[bank][b];
      if ((_testedBits & (1 << b)) != 0 && errors != 0) {
        logByOutcome(outcome, TX("%S: %S bit %u (%S) errors=%lu"), _tag,
                     RamIcNames::bankAt(_summary.banks, bank)->board, b,
                     RamIcNames::bankAt(_summary.banks, bank)->ics[b], (unsigned long)errors);
      }
    }
  }
}

// One block per bank that was tested, each with its own IC names: bit 3 of
// the first bank and bit 3 of the second are different chips on different
// boards.
void RAMTestSuiteConsole::_printBanks(bool& everyBitWrong) {
  everyBitWrong = false;
  RamIcNames::RamBanks banks = _summary.banks;
  for (uint8_t bank = 0; bank < _summary.banksTested; bank++) {
    if (_summary.banksTested > 1) {
      const uint16_t first = (uint16_t)(_rangeStart + bank * RamTests::BANK_BYTES);
      setInk(*this, Ink::STEP);
      print((const __FlashStringHelper*)RamIcNames::bankAt(banks, bank)->board);
      print(' ');
      printRange(*this, first, RamTests::bankLast(_rangeStart, _summary.length, bank));
      println();
    }
    bool allWrong = true;
    for (uint8_t b = 0; b < 8; b++) {
      // "Bit 3 (Z19): 12": 13 characters and a count, which fits 21 columns
      // up to eight digits. "n/a (not tested)" goes under it where it does
      // not fit (printLabelled(), Texts.h).
      setTextInk(*this);
      const PackedText bit = TX("Bit ");
      printText(*this, bit);
      print(b);
      print(F(" ("));
      const __FlashStringHelper* ic =
          (const __FlashStringHelper*)RamIcNames::bankAt(banks, bank)->ics[b];
      print(ic);
      print(F("): "));
      if ((_testedBits & (1 << b)) == 0) {
        // Not memory in this range, so not compared and not counted.
        const PackedText untested = TX("n/a (not tested)");
        breakForValue(*this, (uint8_t)(textLength(bit) + 1 + 2 + strlen_P((PGM_P)ic) + 3),
                      textLength(untested));
        printLineIn(*this, Ink::WARN, untested);
        continue;
      }
      const uint32_t errors = _bankTotals.bitErrors[bank][b];
      if (errors == 0) {
        allWrong = false;
      }
      setInk(*this, inkOf(outcomeOf(errors != 0)));
      println(errors);
    }
    everyBitWrong = everyBitWrong || allWrong;
  }
  setTextInk(*this);
}

namespace {

// A soak's lines (printLaps()), by whether it is the summary's and whether a
// lap failed. Each takes the four numbers: the format says which it shows.
const char LAPS_RUNNING[] PROGMEM = "Lap %u";
const char LAPS_RUNNING_FAILING[] PROGMEM = "Lap %u, %u failing";
const char LAPS_DONE[] PROGMEM = "Soak: %u laps, none failing";
const char LAPS_DONE_FAILING[] PROGMEM = "Soak: %u laps, %u failing (minutes %u-%u)";
PGM_P const LAPS_FORMATS[] PROGMEM = {LAPS_RUNNING, LAPS_RUNNING_FAILING, LAPS_DONE,
                                      LAPS_DONE_FAILING};
// The longest, every number at 65535: 53 characters.
const uint8_t LAPS_LINE_SIZE = 54;

}  // namespace

// A soak's line, from its laps: as a lap begins, "Lap 3, 1 failing" - which
// lap, and how many before it failed: in hours of pass lines nothing else
// says it - and in the summary, "Soak: 37 laps, 2 failing (minutes 14-52)",
// what the log's SOAK laps= line says, for whoever watches the panel and not
// a terminal. Out of line: its buffer is on the stack only here, not in
// runSpecializedTest()'s frame.
__attribute__((noinline)) void RAMTestSuiteConsole::printLaps(ConsoleScreen& console,
                                                              const Soak::Laps& laps,
                                                              bool summary) {
  char line[LAPS_LINE_SIZE];
  snprintf_P(line, sizeof(line),
             (PGM_P)pgm_read_ptr(&LAPS_FORMATS[(summary ? 2 : 0) + (laps.failing != 0 ? 1 : 0)]),
             summary ? laps.done : laps.done + 1, laps.failing, laps.firstMinute, laps.lastMinute);
  printWrappedRam(console, line);
}

void RAMTestSuiteConsole::_printSummary(bool clear) {
  const Summary& run = _summary;
  // Read, not watched: a full page of it waits for a button (in a run of all
  // tests, or its time).
  setPagingMode(resultsPaging());
  if (clear) {
    Paging::newPage(*this);
  }
  bool everyBitWrong = false;
  if (run.stopped) {
    printNoVerdict(*this, Text::aborted());
    printWrapped(*this, Sentence()
                            .add(TX("Stopped in pass "))
                            .add(run.started)
                            .add(TX(" of "))
                            .add(run.passesToRun)
                            .add(TX("; no verdict.")));
    if (run.totalErrors != 0) {
      _printBanks(everyBitWrong);  // what the passes that ran counted
    }
    printWrapped(*this, Sentence().add(TX("Wrong reads until then: ")).add(run.totalErrors));
  } else {
    printVerdict(*this, run.outcome);
    printRange(*this, _rangeStart, (uint16_t)(_rangeStart + (run.length - 1)));
    print(F(", "));
    _printPasses();
    if (run.soak.done != 0) {
      printLaps(*this, run.soak, true);
    }
    _printBanks(everyBitWrong);

    // One wrong read is counted once here and once for each of its wrong
    // bits above. A cell that is bad is read wrong by most of the passes, so
    // this is not a number of bad cells.
    printText(*this, TX("Wrong reads: "));
    setInk(*this, inkOf(run.outcome));
    println(run.totalErrors);
    setTextInk(*this);

    if (!run.busTrusted) {
      // In place of the advice on chips: the counts above are what was read,
      // not what the chips are.
      printWrappedIn(*this, Ink::WARN, busUnreliableText());
      setTextInk(*this);
    }
    if (run.outcome == TestOutcome::FAIL && run.failed == 0) {
      // The algorithm found nothing; the bits counted above keep no two values.
      printWrapped(*this, TX("Those bits keep no two values: no chip answers there."));
      _printIcNameNote();
    } else if (run.outcome == TestOutcome::FAIL) {
      // Where the first wrong read was: a count alone cannot tell one stuck
      // cell from a row of them.
      // "First: 4000 exp 0x55 wrong bits 0x08": on 21 columns the bits on
      // the next line.
      const PackedText first = TX("First: ");
      const PackedText expected = TX(" exp 0x");
      const PackedText bits = TX("wrong bits 0x");
      printText(*this, first);
      printHex(*this, run.firstAddress, 4);
      printText(*this, expected);
      printHex(*this, run.firstExpected, 2);
      print(' ');
      breakForValue(*this, (uint8_t)(textLength(first) + 4 + textLength(expected) + 2 + 1),
                    (uint8_t)(textLength(bits) + 2));
      printText(*this, bits);
      printHex(*this, run.firstDiff, 2);
      println();

      // Which passes found something: an algorithm looks for one kind of
      // fault, and a chip that is dead fails them all.
      if (run.passesToRun > 1) {
        // "Failed passes: 3 of 19", the count under its label where the two
        // do not fit.
        const PackedText failedPasses = TX("Failed passes: ");
        if (run.failed == _passes) {
          const PackedText all = TX("all ");
          printLabelFor(*this, failedPasses, Ink::TEXT,
                        (uint8_t)(textLength(all) + ConsoleFit::digits(run.passesToRun)));
          printText(*this, all);
          println(run.passesToRun);
        } else {
          const PackedText of = TX(" of ");
          const uint8_t failedCount = RamTests::passCount(run.failed);
          printLabelFor(*this, failedPasses, Ink::TEXT,
                        (uint8_t)(ConsoleFit::digits(failedCount) + textLength(of) +
                                  ConsoleFit::digits(run.passesToRun)));
          print(failedCount);
          printText(*this, of);
          println(run.passesToRun);
          for (uint8_t pass = 0; pass < RamTests::PASS_COUNT; pass++) {
            if (RamTests::hasPass(run.failed, pass)) {
              char label[RAM_PASS_LABEL_SIZE];
              _passLabel(RamTests::passAt(pass), isSmallDisplay(), label);
              print(F("  "));
              println(label);
            }
          }
        }
      }
      if (everyBitWrong) {
        // Eight chips do not fail together. What they share does.
        printWrapped(*this, TX("Every bit has errors."));
        printWrapped(*this, Text::isModelIOn());
        printWrapped(*this, TX("Then the address lines, RAS*, CAS* and MUX."));
      } else {
        printWrapped(*this, TX("Check the ICs with a count above."));
      }
      _printIcNameNote();
    }
    if (!run.kept) {
      printWrappedIn(*this, Ink::WARN, Text::notKeptForDiagnosis());
    }
  }
  printWrappedIn(*this, Ink::WARN, Text::powerCycleNotice());
  // The smallest panels have no footer to say so.
  printPrompt(*this, TX("RIGHT: this summary again. MENU: back."));
}
