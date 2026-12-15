#include "./globals.h"

#include "./BuildId.h"
#include "./BusScope.h"
#include "./FlashList.h"
#include "./Ledger.h"
#include "./LedgerText.h"
#include "./StatusLed.h"
#include "./Texts.h"

// Store version string in PROGMEM to save RAM
const char GlobalsClass::VERSION[] PROGMEM = "1.8.0";

// HARNESS_BUILD_ID and HARNESS_LIBRARY_ID (config.h): the firmware's commit
// and the library's, each from the command line, or from the header that
// scripts/build_id.py generates for a PlatformIO build, or "dev" and
// "unknown" (BuildId.h).
const char GlobalsClass::BUILD_ID[] PROGMEM = HARNESS_BUILD_ID;
const char GlobalsClass::LIBRARY_ID[] PROGMEM = HARNESS_LIBRARY_ID;

GlobalsClass Globals;

GlobalsClass::GlobalsClass()
    : _boardRevision(BoardRevision::UNKNOWN),
      _target(Target::Kind::UNKNOWN),
      _hasLowerCaseMod(false),
      _charGenWritten(CharGen::UNKNOWN),
      _charModeWritten(CharMode::UNKNOWN),
      _dramSizeKB(0),
      _detectedDRAMSizeKB(0),
      _dramSizeChosen(false),
      _fittingBoards(0),
      _openedFromDiagnosis(false),
      _menuItem(),
      _lastOutcome(),
      _areasRecorded(0),
      _areasFailed(0),
      _heldLines(HeldLines::none()) {
  _evidence.clear();
  _ramSuites.clear();
  _swap.clear();
}

void GlobalsClass::begin() {
  Model1.setLogger(logger);
  M1Shield.setLogger(logger);

  cassette.setLogger(logger);
  keyboard.setLogger(logger);
  rom.setLogger(logger);
  video.setLogger(logger);
}

BoardRevision GlobalsClass::getBoardRevision() const {
  return _boardRevision;
}

// A setting is logged here, where it is stored, and only when it changes:
// whoever sets it - a menu, hardware detection - the log has the line, and
// has it once (docs/conventions.md, section 3.1).
void GlobalsClass::setBoardRevision(BoardRevision rev) {
  if (rev == _boardRevision) {
    return;
  }
  logInfo(TX("Config: board revision %S -> %S"), getBoardRevisionString(),
          getBoardRevisionString(rev));
  // The evidence stays. It is about the machine on the cable, which is the
  // same one; the revision says which parts stand behind it, and it is set
  // after the boot checks have run, every time the harness is switched on.
  // But what is a fact of one family of boards and not of the other goes
  // with a change of family: a Japanese board set after the start lists no
  // answer at 3000, where its ROM socket D is. A swap does not stay: its two
  // parts are numbers in a table of parts.
  const bool otherFamily = familyOf(rev) != familyOf(_boardRevision);
  _boardRevision = rev;
  _forgetSwap();
  if (otherFamily) {
    _forgetForBoard(getBoardRevisionString());
  }
}

const Diagnosis::Evidence& GlobalsClass::getEvidence() const {
  return _evidence;
}

uint16_t GlobalsClass::getAreasRecorded() const {
  return _areasRecorded;
}

bool GlobalsClass::keepsEvidenceOf(TestArea area) const {
  if (area == TestArea::BUS_CHECK) {
    return true;
  }
  if (area == TestArea::EI_CHECK || area == TestArea::EI_RAM || area == TestArea::EI_WRITES) {
    return Target::hasExpansionInterface(_target);
  }
  return Target::hasModelI(_target) || _target == Target::Kind::UNKNOWN;
}

bool GlobalsClass::recordEvidence(const Probes::Findings& findings, const __FlashStringHelper* from,
                                  TestArea area, bool completesArea) {
  if (!keepsEvidenceOf(area)) {
    logWarn(TX("Ledger: %S not kept, the target is %S"), from, getTargetString());
    return false;
  }
  const uint8_t ran = findings.ran.count();
  const uint8_t failed = findings.failed.count();
  // The test has run, whether or not it noted a probe - ROM Detection on
  // ROMs it does not know, a DRAM suite on less than 16 KB: a swap waits for
  // it no longer. One algorithm of a RAM suite is not the suite
  // (SwapCheck.h): a swap goes on waiting for that.
  if (completesArea) {
    _areasRecorded = (uint16_t)(_areasRecorded | SwapCheck::bitOf(area));
  }
  if (ran == 0) {
    return true;
  }
  // One bad cell a quick probe missed is a failure, not a fault that comes
  // and goes (ProbeEvidence::supersedeQuickPasses).
  Probes::Findings kept = findings;
  ProbeEvidence::supersedeQuickPasses(
      area == TestArea::DRAM || area == TestArea::VRAM || area == TestArea::EI_RAM, kept,
      _evidence.passed, _ramSuites);
  _evidence.record(kept);
  if (failed != 0) {
    _areasFailed = (uint16_t)(_areasFailed | SwapCheck::bitOf(area));
  }
  if (failed == 0) {
    logInfo(TX("Ledger: %S, %u probes, %u failed"), from, ran, failed);
  } else {
    // What failed first, by the ledger's name, and how many more. A warning,
    // not an error: a board set to Rev A records the three lines it holds.
    char first[LedgerText::FAILURE_SIZE + 5];
    LedgerText::failures(findings.failed, first, sizeof(first));
    logWarn(TX("Ledger: %S, %u probes, %u failed: %s"), from, ran, failed, first);
  }
  return true;
}

void GlobalsClass::noteMachineRan(const __FlashStringHelper* how) {
  if (!_evidence.machineRan) {
    logInfo(TX("Ledger: machine seen running its ROM (%S)"), how);
  }
  _evidence.machineRan = true;
}

void GlobalsClass::setPictureJudged(bool right) {
  if (right) {
    logInfo(TX("Ledger: picture judged right by the operator"));
  } else {
    logWarn(TX("Ledger: picture judged wrong by the operator"));
  }
  _evidence.pictureGood = right;
}

void GlobalsClass::_forgetEvidence() {
  if (!_evidence.empty()) {
    logInfo(TX("Ledger: cleared"));
  }
  _evidence.clear();
  _areasRecorded = 0;
  _areasFailed = 0;
  _ramSuites.clear();
}

// The evidence kept, and a swap being judged, without what does not hold for
// the board as it is set now (ProbeEvidence::forgetForBoard). The log says
// how much went, and for which setting.
void GlobalsClass::_forgetForBoard(const __FlashStringHelper* setting) {
  const uint8_t dropped = ProbeEvidence::forgetForBoard(_boardRevision, _hasLowerCaseMod,
                                                        _evidence.passed, _evidence.failed);
  ProbeEvidence::forgetForBoard(_boardRevision, _hasLowerCaseMod, _swap.ranBefore,
                                _swap.failedBefore);
  if (dropped != 0) {
    logInfo(TX("Ledger: dropped probes=%u, not facts of %S"), dropped, setting);
  }
}

// A swap being judged that goes says so: "Ledger: cleared" is written only
// when there was evidence, and right after "Swap: entered" there is none.
void GlobalsClass::_forgetSwap() {
  if (_swap.pending) {
    logInfo(TX("Swap: dropped"));
  }
  _swap.clear();
}

void GlobalsClass::clearEvidence() {
  // Marks with no evidence behind them - a test that keeps none, such as the
  // cassette suite, or a target without the board - go as well: the log says
  // so here, where _forgetEvidence() has nothing to say.
  if (_evidence.empty()) {
    for (uint8_t area = 0; area < TEST_AREA_COUNT; area++) {
      if (_lastOutcome[area] != 0) {
        logInfo(TX("Ledger: cleared"));
        break;
      }
    }
  }
  _forgetEvidence();
  _forgetSwap();
  // The marks of the last results say "this test has run on this machine":
  // the ledger offers a swap, and Diagnosis the suites, by them. Forgetting
  // everything forgets them too. A swap keeps them (beginSwap()): it is the
  // same machine, and the tests that ran are what it is judged by.
  memset(_lastOutcome, 0, sizeof(_lastOutcome));
  // Nor is the start of the ROM, by which a takeover is judged, known any
  // more: another machine, or one that has been repaired. Nor what HW
  // Detection saw of its board.
  forgetBusCanary();
  _fittingBoards = 0;
}

const SwapCheck::Swap& GlobalsClass::getSwap() const {
  return _swap;
}

void GlobalsClass::beginSwap(uint8_t from, uint8_t with, bool stayed) {
  _swap.begin(from, with, _evidence, _areasFailed, stayed);
  _forgetEvidence();
  // A swap can change what the start of the ROM reads, by which a takeover
  // is judged: it is learnt again.
  forgetBusCanary();
}

namespace {

// Lists, not switches: a switch that only returns addresses becomes a table
// of its own, in RAM (Texts.cpp). By BoardRevision, "Unknown" first.
constexpr char BOARD_REVISION_NAMES[] PROGMEM =
    "Unknown\0"
    "Rev A\0"
    "Rev D\0"
    "Rev E\0"
    "Rev G\0"
    "TEC 10\0"
    "TEC 20\0"
    "TEC 30\0"
    "TEC 40\0"
    "TEC 50\0";
static_assert(FlashList::entries(BOARD_REVISION_NAMES) == BOARD_REVISION_COUNT,
              "a name for every BoardRevision");

// By Target::Kind, "not set" first.
constexpr char TARGET_NAMES[] PROGMEM =
    "not set\0"
    "nothing\0"
    "Model I\0"
    "Model I + EI\0"
    "EI alone\0"
    "EI outward\0";
static_assert(FlashList::entries(TARGET_NAMES) == (uint8_t)Target::Kind::COUNT &&
                  (uint8_t)Target::Kind::UNKNOWN == 0 && (uint8_t)Target::Kind::PASS_THROUGH == 5,
              "TARGET_NAMES is in the order of Target::Kind");

}  // namespace

const __FlashStringHelper* GlobalsClass::getBoardRevisionString(BoardRevision rev) const {
  const uint8_t row = (uint8_t)rev < BOARD_REVISION_COUNT ? (uint8_t)rev : 0;
  return (const __FlashStringHelper*)FlashList::nth(BOARD_REVISION_NAMES, row);
}

const __FlashStringHelper* GlobalsClass::getBoardRevisionString() const {
  return getBoardRevisionString(_boardRevision);
}

Target::Kind GlobalsClass::getTarget() const {
  return _target;
}

void GlobalsClass::setTarget(Target::Kind target) {
  if (target == _target) {
    return;
  }
  logInfo(TX("Config: target %S -> %S"), getTargetString(), getTargetString(target));
  _target = target;
  clearEvidence();  // what was found out was found out about something else
}

const __FlashStringHelper* GlobalsClass::getTargetString(Target::Kind target, bool rowForm) const {
  // The main menu's Target row: label and value fit the 16 characters a
  // 240-pixel panel shows beside the selection mark (conventions 2.3).
  // scripts/check_menus.py reads this form.
  if (rowForm && target == Target::Kind::MODEL_I_WITH_EI) {
    return F("Model I+EI");
  }
  const uint8_t row = (uint8_t)target < (uint8_t)Target::Kind::COUNT ? (uint8_t)target : 0;
  return (const __FlashStringHelper*)FlashList::nth(TARGET_NAMES, row);
}

const __FlashStringHelper* GlobalsClass::getTargetString() const {
  return getTargetString(_target);
}

bool GlobalsClass::getHasLowerCaseMod() const {
  return _hasLowerCaseMod;
}

void GlobalsClass::setHasLowerCaseMod(bool hasLowerCase) {
  if (hasLowerCase == _hasLowerCaseMod) {
    return;
  }
  logInfo(TX("Config: lower-case mod %S"), hasLowerCase ? F("No -> Yes") : F("Yes -> No"));
  _hasLowerCaseMod = hasLowerCase;
  // Bit 6 of video RAM is then a chip that no table of parts has: what was
  // found of it before goes (ProbeEvidence::keepForBoard).
  if (hasLowerCase) {
    _forgetForBoard(F("the lower-case mod"));
  }
}

CharGen GlobalsClass::getCharGenWritten() const {
  return _charGenWritten;
}

void GlobalsClass::setCharGenWritten(CharGen charGen) {
  _charGenWritten = charGen;
}

CharMode GlobalsClass::getCharModeWritten() const {
  return _charModeWritten;
}

void GlobalsClass::setCharModeWritten(CharMode charMode) {
  _charModeWritten = charMode;
}

uint16_t GlobalsClass::getDRAMSizeKB() const {
  return _dramSizeKB;
}

void GlobalsClass::setDRAMSizeKB(uint16_t sizeKB) {
  if (sizeKB == _dramSizeKB) {
    return;
  }
  logInfo(TX("Config: DRAM size %uKB -> %uKB"), _dramSizeKB, sizeKB);  // 0KB: not set
  _dramSizeKB = sizeKB;
}

bool GlobalsClass::isDRAMSizeChosen() const {
  return _dramSizeChosen;
}

void GlobalsClass::chooseDRAMSizeKB(uint16_t sizeKB) {
  setDRAMSizeKB(sizeKB);
  _dramSizeChosen = true;
}

uint16_t GlobalsClass::getDetectedDRAMSizeKB() const {
  return _detectedDRAMSizeKB;
}

void GlobalsClass::setDetectedDRAMSizeKB(uint16_t sizeKB) {
  // Records the detected size and nothing else. The size the tests use is a
  // setting of its own (setDRAMSizeKB()); hardware detection sets it from
  // this one where the operator has not chosen.
  _detectedDRAMSizeKB = sizeKB;
}

uint8_t GlobalsClass::getMenuItem(MenuId menu) const {
  return _menuItem[(uint8_t)menu];
}

void GlobalsClass::setMenuItem(MenuId menu, uint8_t index) {
  _menuItem[(uint8_t)menu] = index;
}

void GlobalsClass::setLastOutcome(TestArea area, TestOutcome outcome) {
  _lastOutcome[(uint8_t)area] = (uint8_t)(1 + (uint8_t)outcome);
}

void GlobalsClass::clearLastOutcome(TestArea area) {
  _lastOutcome[(uint8_t)area] = 0;
}

void keepOutcome(TestArea area, TestOutcome outcome) {
  StatusLed::show(outcome);
  Globals.setLastOutcome(area, outcome);
}

void keepNoOutcome(TestArea area) {
  StatusLed::off();
  Globals.clearLastOutcome(area);
}

uint8_t GlobalsClass::getFittingBoards() const {
  return _fittingBoards;
}

void GlobalsClass::setFittingBoards(uint8_t boards) {
  _fittingBoards = boards;
}

void GlobalsClass::setOpenedFromDiagnosis(bool opened) {
  _openedFromDiagnosis = opened;
}

bool GlobalsClass::takeOpenedFromDiagnosis() {
  const bool opened = _openedFromDiagnosis;
  _openedFromDiagnosis = false;
  return opened;
}

bool GlobalsClass::hasLastOutcome(TestArea area) const {
  return _lastOutcome[(uint8_t)area] != 0;
}

const __FlashStringHelper* GlobalsClass::getLastOutcomeMark(TestArea area) const {
  const uint8_t stored = _lastOutcome[(uint8_t)area];
  if (stored == 0) {
    return nullptr;
  }
  return Text::outcomeMark((TestOutcome)(stored - 1));
}

const __FlashStringHelper* GlobalsClass::getExpansionRowMark() const {
  const uint8_t stored = expansionRowKept(_lastOutcome);
  if (stored == 0) {
    return nullptr;
  }
  return Text::outcomeMark((TestOutcome)(stored - 1));
}

const __FlashStringHelper* GlobalsClass::getLastOutcomeWord(TestArea area) const {
  const uint8_t stored = _lastOutcome[(uint8_t)area];
  if (stored == 0) {
    return F("none");
  }
  return Text::outcomeWord((TestOutcome)(stored - 1));
}

void logSystemReport() {
  logInfo(TX("Report: BEGIN"));
  logInfo(TX("Report: firmware=%S build=%S library=%u.%u.%u"), GlobalsClass::VERSION,
          GlobalsClass::BUILD_ID, Model1.getVersionMajor(), Model1.getVersionMinor(),
          Model1.getVersionRevision());
  // How it was built: the line above names a version that two commits of
  // the library carry, and the boot line, which names the path, is gone by
  // the time a report is asked for.
  // PLATFORMIO is PlatformIO's, on every file; PLATFORMIO_COMPILATION is
  // src/main.cpp's, on the sketch alone.
  logInfo(TX("Report: path=%S libraryId=%S"),
#ifdef PLATFORMIO
          F("PlatformIO"),
#else
          F("Arduino"),
#endif
          (const __FlashStringHelper*)GlobalsClass::LIBRARY_ID);
  logInfo(TX("Report: display=%s %ux%u refresh=OCR2A:%u joystick=%u"),
          M1Shield.getDisplayProvider().getName(), M1Shield.getScreenWidth(),
          M1Shield.getScreenHeight(), (unsigned int)OCR2A,
          (unsigned int)M1Shield.isJoystickActive());

  // What the harness wrote last to the two video settings; they cannot be
  // read back from the machine.
  const __FlashStringHelper* charGen = F("not written");
  if (Globals.getCharGenWritten() != CharGen::UNKNOWN) {
    charGen = Globals.getCharGenWritten() == CharGen::A ? F("A") : F("B");
  }
  const __FlashStringHelper* charMode = F("not written");
  if (Globals.getCharModeWritten() != CharMode::UNKNOWN) {
    charMode = Globals.getCharModeWritten() == CharMode::CHARS_64 ? F("64") : F("32");
  }
  // One key a value: dram= is the DRAM test's verdict, on the line below.
  logInfo(TX("Report: target=%S board=%S lowerCase=%S dramSize=%uKB%S dramDetected=%uKB"),
          Globals.getTargetString(), Globals.getBoardRevisionString(),
          Text::yesNo(Globals.getHasLowerCaseMod()), Globals.getDRAMSizeKB(), dramSizeAssumedText(),
          Globals.getDetectedDRAMSizeKB());
  logInfo(TX("Report: charGen=%S charMode=%S"), charGen, charMode);

  // What each test said when it last ran; "none" where it has not, or where
  // its last run was stopped. Two lines, each within the log's 100
  // characters with every word INCONCLUSIVE (1.8.0; one line before).
  logInfo(TX("Report: busCheck=%S detection=%S dram=%S vram=%S"),
          Globals.getLastOutcomeWord(TestArea::BUS_CHECK),
          Globals.getLastOutcomeWord(TestArea::DETECTION),
          Globals.getLastOutcomeWord(TestArea::DRAM), Globals.getLastOutcomeWord(TestArea::VRAM));
  logInfo(TX("Report: rom=%S eiCheck=%S eiRam=%S"), Globals.getLastOutcomeWord(TestArea::ROM),
          Globals.getLastOutcomeWord(TestArea::EI_CHECK),
          Globals.getLastOutcomeWord(TestArea::EI_RAM));
  logInfo(TX("Report: keyboard=%S eiWrites=%S"), Globals.getLastOutcomeWord(TestArea::KEYBOARD),
          Globals.getLastOutcomeWord(TestArea::EI_WRITES));
  logInfo(TX("Report: cassette=%S"), Globals.getLastOutcomeWord(TestArea::CASSETTE));
  logInfo(TX("Report: freeRam=%u minFree=%u uptime=%lus"), freeRamBytes(), minFreeRamBytes(),
          millis() / 1000UL);

  // The parts ledger, as the Diagnosis screen has it.
  // The ledger, also while a swap is being judged and nothing is recorded
  // yet; "Ledger: empty" otherwise, so that a report without one can be told
  // from that of an older firmware.
  // The same lines as the Diagnosis screen's, each board's map link last: the
  // 128x64 panels have no map, and replay.cpp writes them too.
  if (Ledger::hasAnything()) {
    Ledger::logLedger();
  } else {
    Ledger::logEmpty();
  }
  logInfo(TX("Report: END"));
}

const __FlashStringHelper* dramSizeAssumedText() {
  return dramSizeAssumed() ? F(" assumed") : F("");
}

bool dramSizeAssumed() {
  // Detection set it to other than what answered: the fallback, or the bank
  // a fault ended the scan in (Detection::configuredDram's "assumed").
  const uint16_t sizeKB = Globals.getDRAMSizeKB();
  return !Globals.isDRAMSizeChosen() && sizeKB != 0 && sizeKB != Globals.getDetectedDRAMSizeKB();
}

namespace {

// Never constructed, and named only to reach the logger's protected members:
// whether it takes a line of a level, and where a formatted line goes.
struct LoggerAccess : ILogger {
  using ILogger::_accepts;
  using ILogger::_logFormatted;
};

}  // namespace

// Into one line of the size the library formats into, as infoF() and the
// others do - with no copy of the format beside it (formatPacked()).
void logPacked(ILogger::Level level, PackedText format, ...) {
  ILogger& logger = Globals.logger;
  if (!(logger.*&LoggerAccess::_accepts)(level)) {
    return;  // a line the logger drops is not formatted either
  }
  char line[ILogger::LOG_MESSAGE_SIZE];
  va_list args;
  va_start(args, format);
  VaArguments arguments = {&args};
  formatPacked(line, sizeof(line), format, arguments);
  va_end(args);
  (logger.*&LoggerAccess::_logFormatted)(level, line);
}

// What infoF() and the others do with a line once it is formatted.
void logText(ILogger::Level level, const char* text) {
  ILogger& logger = Globals.logger;
  if ((logger.*&LoggerAccess::_accepts)(level)) {
    (logger.*&LoggerAccess::_logFormatted)(level, text);
  }
}

namespace {
const uint8_t RAM_PAINT = 0xA5;  // what the gap is filled with at the start
}  // namespace

// The gap between the heap and the stack filled with a pattern, at the
// start, so that the report can say how close the two have come since
// (minFreeRamBytes). It stops 64 bytes below this function's own frame:
// above that the stack is in use.
void paintFreeRam() {
  extern char __heap_start;
  extern char* __brkval;
  char here;
  uint8_t* const to = (uint8_t*)(&here - 64);
  for (uint8_t* p = (uint8_t*)(__brkval != nullptr ? __brkval : &__heap_start); p < to; p++) {
    *p = RAM_PAINT;
  }
}

// The room that neither the heap nor the stack has used since
// paintFreeRam(): the longest run of the pattern that neither has written
// over. A lower bound of the least room there has been, and often well
// below it: the heap's highest point and the stack's deepest need not have
// come at the same moment. (A byte of either that happens to be the pattern
// may join a run.)
uint16_t minFreeRamBytes() {
  extern char __heap_start;
  extern char* __brkval;
  char here;
  uint16_t longest = 0;
  uint16_t run = 0;
  for (const uint8_t* p = (const uint8_t*)(__brkval != nullptr ? __brkval : &__heap_start);
       p < (const uint8_t*)&here; p++) {
    run = *p == RAM_PAINT ? (uint16_t)(run + 1) : 0;
    longest = run > longest ? run : longest;
  }
  return longest;
}

uint16_t freeRamBytes() {
  // avr-libc declares __heap_start as `char` (the linker symbol's address is
  // what matters) and __brkval as `char*`, which is null until the first
  // allocation.
  extern char __heap_start;
  extern char* __brkval;
  char top;
  return (uint16_t)(&top - (__brkval != nullptr ? __brkval : &__heap_start));
}
