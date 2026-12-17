#include "./globals.h"

#include "./BuildId.h"
#include "./BusScope.h"
#include "./FlashList.h"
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

// PLATFORMIO is PlatformIO's, on every file; PLATFORMIO_COMPILATION is
// src/main.cpp's, on the sketch alone. Either says the same of a build.
const __FlashStringHelper* GlobalsClass::buildPath() {
#ifdef PLATFORMIO
  return F("PlatformIO");
#else
  return F("Arduino");
#endif
}

GlobalsClass Globals;

GlobalsClass::GlobalsClass()
    : _boardRevision(BoardRevision::UNKNOWN),
      _target(Target::Kind::UNKNOWN),
      _hasLowerCaseMod(false),
      _charGenWritten(CharGen::UNKNOWN),
      _charModeWritten(CharMode::UNKNOWN),
      _dramSizeKB(0),
      _dramSizeChosen(false),
      _romSet(nullptr),
      _openedFromDiagnosis(false),
      _stored((uint8_t)TestMod::UNKNOWN),
      _run(),
      _menuItem(),
      _results(),
      _heldLines(HeldLines::none()) {
  // Zeros but these: a swap's parts and the pairs not checked yet.
  _results.swap.clear();
  _results.bridged = BridgedLines::notRun();
}

void GlobalsClass::begin() {
  Model1.setLogger(logger);
  M1Shield.setLogger(logger);

  cassette.setLogger(logger);
  keyboard.setLogger(logger);
  rom.setLogger(logger);
  video.setLogger(logger);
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

// By TestMod, "Unknown" first: the main menu's row and the log.
constexpr char TEST_MOD_NAMES[] PROGMEM =
    "Unknown\0"
    "No\0"
    "Yes\0";
static_assert(FlashList::entries(TEST_MOD_NAMES) == TEST_MOD_COUNT &&
                  (uint8_t)TestMod::UNKNOWN == 0 && (uint8_t)TestMod::YES == 2,
              "TEST_MOD_NAMES is in the order of TestMod");

// _stored: TESTMod in its two lowest bits, markUnsaved()'s and
// setResultsOffered()'s above them.
const uint8_t TEST_MOD_BITS = 0x03;
const uint8_t UNSAVED = 0x04;
const uint8_t OFFERED = 0x08;

const __FlashStringHelper* testModString(TestMod mod) {
  return (const __FlashStringHelper*)FlashList::nth(TEST_MOD_NAMES, (uint8_t)mod);
}

// A menu row's mark (Text::outcomeMark()) of a result kept as _results.lastOutcome
// keeps one (keptOf()), or null where it is no verdict: none, skipped,
// aborted.
const __FlashStringHelper* markOfKept(uint8_t kept) {
  if (!keptVerdict(kept)) {
    return nullptr;
  }
  return Text::outcomeMark((TestOutcome)(kept - 1));
}

}  // namespace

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
  markUnsaved();
  _forgetSwap();
  if (otherFamily) {
    _forgetForBoard(getBoardRevisionString());
  }
}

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

// Not inlined, as getLastOutcomeMark() and getLastOutcomeWord(): one copy for
// their many callers.
__attribute__((noinline)) const __FlashStringHelper* GlobalsClass::getTargetString() const {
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
  markUnsaved();
}

TestMod GlobalsClass::getTestMod() const {
  return (TestMod)(_stored & TEST_MOD_BITS);
}

void GlobalsClass::setTestMod(TestMod mod) {
  if (mod == getTestMod()) {
    return;
  }
  logInfo(TX("Config: TESTMod %S -> %S"), getTestModString(), testModString(mod));
  _stored = (uint8_t)((_stored & ~TEST_MOD_BITS) | (uint8_t)mod | UNSAVED);
}

const __FlashStringHelper* GlobalsClass::getTestModString() const {
  return testModString(getTestMod());
}

SettingsStore::Settings GlobalsClass::getStoredSettings() const {
  SettingsStore::Settings settings;
  settings.board = _boardRevision;
  settings.dramKB = _dramSizeChosen ? (uint8_t)_dramSizeKB : 0;
  settings.testMod = getTestMod();
  return settings;
}

// Not inlined: every record point of the ledger calls it.
__attribute__((noinline)) void GlobalsClass::markUnsaved() {
  _stored = (uint8_t)(_stored | UNSAVED);
}

bool GlobalsClass::takeUnsaved() {
  const bool unsaved = (_stored & UNSAVED) != 0;
  _stored = (uint8_t)(_stored & ~UNSAVED);
  return unsaved;
}

const StoredResults::Results& GlobalsClass::getResults() const {
  return _results;
}

bool GlobalsClass::resultsOffered() const {
  return (_stored & OFFERED) != 0;
}

void GlobalsClass::setResultsOffered(bool offered) {
  _stored = (uint8_t)(offered ? _stored | OFFERED : _stored & ~OFFERED);
}

void GlobalsClass::restoreResults(const StoredResults::Results& stored) {
  StoredResults::restore(_results, stored);
  markUnsaved();
}

uint16_t GlobalsClass::getDetectedDRAMSizeKB() const {
  return _results.detectedDRAMSizeKB;
}

void GlobalsClass::setDetectedDRAMSizeKB(uint16_t sizeKB) {
  // Records the detected size and nothing else. The size the tests use is a
  // setting of its own (setDRAMSizeKB()); hardware detection sets it from
  // this one where the operator has not chosen.
  _results.detectedDRAMSizeKB = sizeKB;
}

uint8_t GlobalsClass::getMenuItem(MenuId menu) const {
  return _menuItem[(uint8_t)menu];
}

void GlobalsClass::setMenuItem(MenuId menu, uint8_t index) {
  _menuItem[(uint8_t)menu] = index;
}

void GlobalsClass::setLastOutcome(TestArea area, TestOutcome outcome) {
  _results.lastOutcome[(uint8_t)area] = keptOf(outcome);
  _landed(area);
}

void GlobalsClass::setLastOutcome(TestArea area, NoVerdict why) {
  _results.lastOutcome[(uint8_t)area] = keptOf(why);
  _landed(area);
}

// A verdict has landed: stored, and in a run of all tests, where the test
// was opened from Diagnosis, counted there (RunAll::land()). Not inlined:
// both setLastOutcome() call it.
__attribute__((noinline)) void GlobalsClass::_landed(TestArea area) {
  markUnsaved();
  if (_openedFromDiagnosis) {
    RunAll::land(_run, (uint8_t)area);
  }
}

void GlobalsClass::clearLastOutcome(TestArea area) {
  _results.lastOutcome[(uint8_t)area] = KEPT_NONE;
}

__attribute__((noinline)) const __FlashStringHelper* GlobalsClass::getLastOutcomeMark(
    TestArea area) const {
  return markOfKept(_results.lastOutcome[(uint8_t)area]);
}

__attribute__((noinline)) const __FlashStringHelper* GlobalsClass::getLastOutcomeWord(
    TestArea area) const {
  return Text::keptWord(_results.lastOutcome[(uint8_t)area]);
}

bool GlobalsClass::hasLastOutcome(TestArea area) const {
  return keptVerdict(_results.lastOutcome[(uint8_t)area]);
}

const __FlashStringHelper* GlobalsClass::getExpansionRowMark() const {
  return markOfKept(expansionRowKept(_results.lastOutcome));
}

uint8_t GlobalsClass::getFittingBoards() const {
  return _results.fittingBoards;
}

void GlobalsClass::setFittingBoards(uint8_t boards) {
  _results.fittingBoards = boards;
}

void GlobalsClass::setOpenedFromDiagnosis(bool opened) {
  _openedFromDiagnosis = opened;
}

bool GlobalsClass::takeOpenedFromDiagnosis() {
  const bool opened = _openedFromDiagnosis;
  _openedFromDiagnosis = false;
  return opened;
}

bool GlobalsClass::isOpenedFromDiagnosis() const {
  return _openedFromDiagnosis;
}

const RunAll::Run& GlobalsClass::getRun() const {
  return _run;
}

void GlobalsClass::setRun(RunAll::Run run) {
  _run = run;
  markUnsaved();
}

bool GlobalsClass::takeRunLanded() {
  if (_run.phase != RunAll::Phase::LANDED) {
    return false;
  }
  _run.phase = RunAll::Phase::RUNNING;
  return true;
}

const Diagnosis::Evidence& GlobalsClass::getEvidence() const {
  return _results.evidence;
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
  markUnsaved();
  const uint8_t ran = findings.ran.count();
  const uint8_t failed = findings.failed.count();
  // The test has run, whether or not it noted a probe - ROM Detection on
  // ROMs it does not know, a DRAM suite on less than 16 KB: a swap waits for
  // it no longer. One algorithm of a RAM suite is not the suite
  // (SwapCheck.h): a swap goes on waiting for that.
  if (completesArea) {
    _results.areasRecorded = (uint16_t)(_results.areasRecorded | SwapCheck::bitOf(area));
  }
  if (ran == 0) {
    return true;
  }
  // One bad cell a quick probe missed is a failure, not a fault that comes
  // and goes (ProbeEvidence::supersedeQuickPasses).
  Probes::Findings kept = findings;
  ProbeEvidence::supersedeQuickPasses(
      area == TestArea::DRAM || area == TestArea::VRAM || area == TestArea::EI_RAM, kept,
      _results.evidence.passed, _results.ramSuites);
  _results.evidence.record(kept);
  if (failed != 0) {
    _results.areasFailed = (uint16_t)(_results.areasFailed | SwapCheck::bitOf(area));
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

uint16_t GlobalsClass::getAreasRecorded() const {
  return _results.areasRecorded;
}

void GlobalsClass::noteMachineRan(const __FlashStringHelper* how) {
  if (!_results.evidence.machineRan) {
    logInfo(TX("Ledger: machine seen running its ROM (%S)"), how);
  }
  _results.evidence.machineRan = true;
  markUnsaved();
}

void GlobalsClass::setPictureJudged(bool right) {
  if (right) {
    logInfo(TX("Ledger: picture judged right by the operator"));
  } else {
    logWarn(TX("Ledger: picture judged wrong by the operator"));
  }
  _results.picture = right ? Picture::RIGHT : Picture::WRONG;
  _results.evidence.pictureGood = right;
  markUnsaved();
}

Picture GlobalsClass::getPictureJudged() const {
  return _results.picture;
}

const __FlashStringHelper* GlobalsClass::getRomSet() const {
  return _romSet;
}

void GlobalsClass::setRomSet(const __FlashStringHelper* name) {
  _romSet = name;
}

void GlobalsClass::clearEvidence() {
  // Marks with no evidence behind them - a test that keeps none, such as the
  // cassette suite, or a target without the board - go as well: the log says
  // so here, where _forgetEvidence() has nothing to say.
  if (_results.evidence.empty()) {
    for (uint8_t area = 0; area < TEST_AREA_COUNT; area++) {
      if (keptVerdict(_results.lastOutcome[area])) {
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
  memset(_results.lastOutcome, 0, sizeof(_results.lastOutcome));
  // Nor is the start of the ROM, by which a takeover is judged, known any
  // more: another machine, or one that has been repaired. Nor what HW
  // Detection saw of its board, nor the ROM set it or ROM Detection read,
  // nor the lines Bus Check found following each other.
  forgetBusCanary();
  _results.fittingBoards = 0;
  _romSet = nullptr;
  setBridgedLines(nullptr);
}

const SwapCheck::Swap& GlobalsClass::getSwap() const {
  return _results.swap;
}

void GlobalsClass::beginSwap(uint8_t from, uint8_t with, bool stayed) {
  _results.swap.begin(from, with, _results.evidence, _results.areasFailed, stayed);
  _forgetEvidence();
  // A swap can change what the start of the ROM reads, by which a takeover
  // is judged: it is learnt again.
  forgetBusCanary();
}

const HeldLines::Record& GlobalsClass::getHeldLines() const {
  return _heldLines;
}

void GlobalsClass::setHeldLineDrivenSaid() {
  _heldLines = HeldLines::withDrivenSaid(_heldLines);
}

void GlobalsClass::setHeldLines(const HeldLines::Record& lines) {
  _heldLines = lines;
}

const BridgedLines::Record& GlobalsClass::getBridgedLines() const {
  return _results.bridged;
}

void GlobalsClass::setBridgedLines(const Crosstalk::Result* found) {
  _results.bridged = found != nullptr ? BridgedLines::of(*found) : BridgedLines::notRun();
}

void GlobalsClass::_forgetEvidence() {
  // A picture judged wrong is something to forget too (Ledger::hasAnything()).
  if (!_results.evidence.empty() || _results.picture == Picture::WRONG) {
    logInfo(TX("Ledger: cleared"));
  }
  _results.evidence.clear();
  _results.picture = Picture::NOT_JUDGED;  // as the evidence's picture
  _results.areasRecorded = 0;
  _results.areasFailed = 0;
  _results.ramSuites.clear();
  markUnsaved();
}

// A swap being judged that goes says so: "Ledger: cleared" is written only
// when there was evidence, and right after "Swap: entered" there is none.
void GlobalsClass::_forgetSwap() {
  if (_results.swap.pending) {
    logInfo(TX("Swap: dropped"));
  }
  _results.swap.clear();
}

// The evidence kept, and a swap being judged, without what does not hold for
// the board as it is set now (ProbeEvidence::forgetForBoard). The log says
// how much went, and for which setting.
void GlobalsClass::_forgetForBoard(const __FlashStringHelper* setting) {
  markUnsaved();
  const uint8_t dropped = ProbeEvidence::forgetForBoard(
      _boardRevision, _hasLowerCaseMod, _results.evidence.passed, _results.evidence.failed);
  ProbeEvidence::forgetForBoard(_boardRevision, _hasLowerCaseMod, _results.swap.ranBefore,
                                _results.swap.failedBefore);
  if (dropped != 0) {
    logInfo(TX("Ledger: dropped probes=%u, not facts of %S"), dropped, setting);
  }
}

void keepOutcome(TestArea area, TestOutcome outcome) {
  StatusLed::show(outcome);
  Globals.setLastOutcome(area, outcome);
}

void keepNoOutcome(TestArea area, NoVerdict why) {
  StatusLed::off();
  Globals.setLastOutcome(area, why);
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
