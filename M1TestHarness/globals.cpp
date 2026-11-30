#include "./globals.h"

#include <ConsoleScreen.h>

#include "./AutoForward.h"
#include "./BusCanary.h"
#include "./BusScope.h"
#include "./ConsoleStyle.h"
#include "./Ledger.h"
#include "./LedgerText.h"
#include "./ScreenFactory.h"
#include "./StatusLed.h"
#include "./Texts.h"

// Store version string in PROGMEM to save RAM
const char GlobalsClass::VERSION[] PROGMEM = "1.3.0";

// HARNESS_BUILD_ID (config.h): from the command line, or from the header
// that scripts/build_id.py generates for a PlatformIO build, or "dev".
#if !defined(HARNESS_BUILD_ID) && defined(__has_include)
#if __has_include(<harness_build_id.h>)
#include <harness_build_id.h>
#endif
#endif
#ifndef HARNESS_BUILD_ID
#define HARNESS_BUILD_ID "dev"
#endif
const char GlobalsClass::BUILD_ID[] PROGMEM = HARNESS_BUILD_ID;

// HARNESS_LIBRARY_ID (config.h): the library's commit, from the same places.
#ifndef HARNESS_LIBRARY_ID
#define HARNESS_LIBRARY_ID "unknown"
#endif
namespace {
const char LIBRARY_ID[] PROGMEM = HARNESS_LIBRARY_ID;
}  // namespace

GlobalsClass Globals;

// See ScreenFactory.h. Written straight to the serial port, in the logger's
// format, because the logger's own formatting needs stack that may not be
// there when an allocation has just failed. size=: what the screen's object
// needs; free=: the gap between the heap and the stack now, which a screen
// cannot take whole (the heap's blocks and the stack's next calls).
void reportScreenAllocationFailure(size_t size) {
  Serial.print(F("[ERR ] UI: out of memory, screen not opened size="));
  Serial.print((unsigned int)size);
  Serial.print(F(" free="));
  Serial.println(freeRamBytes());
}

// See BusScope.h.
void reportBusRefused(const __FlashStringHelper* who) {
  Globals.logger.errF(F("Bus: not taken (%S), TEST* is already LOW"), who);
}
void reportTestStaysHigh(const __FlashStringHelper* who) {
  Globals.logger.errF(F("Bus: not taken (%S), TEST* does not go LOW when driven"), who);
}

bool busMustNotBeTaken(const __FlashStringHelper* who) {
  if (Globals.getTarget() != Target::Kind::PASS_THROUGH) {
    return false;
  }
  Globals.logger.errF(F("Bus: not taken (%S), the target is an interface's outward connector"),
                      who);
  return true;
}

// See AutoForward.h. The text names the duration, so the two are tied here.
static_assert(BOOT_AUTO_FORWARD_MS == 5000, "the auto-forward notice says 5 seconds");
void announceAutoForward(ConsoleScreen& console) {
  // 18 characters: a notification is 12 pixels to the character, and a
  // 240-pixel panel shows 19 of them.
  const __FlashStringHelper* notice = F("Next screen in 5 s");
  if (console.isSmallDisplay()) {
    console.println(notice);
  } else {
    console.notifyF(notice, BOOT_AUTO_FORWARD_MS);
  }
}

namespace {

// What the canary read at earlier takeovers. One for the session: it is the
// machine that is compared with itself.
BusCanary::Known busCanaryKnown = {false, 0};

struct CanaryIo {
  uint8_t read(uint16_t address) {
    return Model1.readMemory(address);
  }
};

}  // namespace

// The same two readings as BusCanary::check(), kept for the log: both sides
// of what was compared. `again`: the same test asks a second time, and what
// cannot be judged has been said once already.
bool busCanaryAgrees(const __FlashStringHelper* who, bool again) {
  CanaryIo io;
  const BusCanary::Known before = busCanaryKnown;
  const BusCanary::Reading first = BusCanary::read(io);
  const BusCanary::Reading second = BusCanary::read(io);
  const BusCanary::Verdict verdict = BusCanary::judge(busCanaryKnown, first, second);
  switch (verdict) {
    case BusCanary::Verdict::UNSTABLE:
      Globals.logger.warnF(F("Bus: ROM canary unstable (%S), read %04X then %04X"), who,
                           first.signature, second.signature);
      break;
    case BusCanary::Verdict::CHANGED:
      // A ROM that reads otherwise, or one that no longer answers: the
      // machine switched off, the cable come loose.
      if (first.oneValue) {
        Globals.logger.warnF(F("Bus: ROM canary changed (%S), was %04X now silent"), who,
                             before.signature);
      } else {
        Globals.logger.warnF(F("Bus: ROM canary changed (%S), was %04X now %04X"), who,
                             before.signature, first.signature);
      }
      break;
    case BusCanary::Verdict::NO_ROM:
      if (!again) {
        Globals.logger.infoF(F("Bus: ROM canary cannot judge (%S), no ROM answers"), who);
      }
      break;
    default:  // SAME
      if (!before.valid) {
        Globals.logger.infoF(F("Bus: ROM canary learnt (%S), %04X"), who, first.signature);
      }
      break;
  }
  return BusCanary::trustworthy(verdict);
}

const __FlashStringHelper* busUnreliableText() {
  return F(
      "The ROM read differently than before: the bus is not reliable right now. Run this "
      "again; if it repeats, run Bus Check.");
}

const __FlashStringHelper* powerCycleShort() {
  return F("Power-cycle Model I");
}

const __FlashStringHelper* powerCycleNotice() {
  return F("Power-cycle Model I after tests");
}

namespace {

// A notification is 12 pixels to the character: 19 of them fit a 240-pixel
// panel.
const char BUS_REFUSED[] PROGMEM = "Bus not available";
const char BUS_REFUSED_OUTWARD[] PROGMEM = "No bus: EI outward";
static_assert(sizeof(BUS_REFUSED) <= 20 && sizeof(BUS_REFUSED_OUTWARD) <= 20,
              "a refusal fits a notification");

}  // namespace

const __FlashStringHelper* busRefusedText() {
  return (const __FlashStringHelper*)(Globals.getTarget() == Target::Kind::PASS_THROUGH
                                          ? BUS_REFUSED_OUTWARD
                                          : BUS_REFUSED);
}

const __FlashStringHelper* busRefusedRowValue() {
  return F("No bus");
}

void printBusRefused(ConsoleScreen& screen) {
  setInk(screen, Ink::FAIL);
  screen.println(busRefusedText());
  setInk(screen, Ink::TEXT);
  printWrapped(screen, Globals.getTarget() == Target::Kind::PASS_THROUGH
                           ? F("Target is EI outward: move the cable, then run Target.")
                           : F("TEST* reads LOW, or does not go LOW: Bus Check says which."));
}

void showBusRefused(ConsoleScreen& screen, const __FlashStringHelper* tag) {
  printBusRefused(screen);
  Globals.logger.errF(F("%S: RESULT SKIPPED bus not available"), tag);
  StatusLed::off();
  setInk(screen, Ink::TEXT);
  printWrapped(screen, Text::pressMenuForBack());
}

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
  logger.infoF(F("Config: board revision %S -> %S"), getBoardRevisionString(),
               getBoardRevisionString(rev));
  // The evidence stays. It is about the machine on the cable, which is the
  // same one; the revision says which parts stand behind it, and it is set
  // after the boot checks have run, every time the harness is switched on.
  // A swap does not stay: its two parts are numbers in a table of parts.
  _boardRevision = rev;
  _forgetSwap();
}

const Diagnosis::Evidence& GlobalsClass::getEvidence() const {
  return _evidence;
}

uint8_t GlobalsClass::getAreasRecorded() const {
  return _areasRecorded;
}

bool GlobalsClass::keepsEvidenceOf(TestArea area) const {
  if (area == TestArea::BUS_CHECK) {
    return true;
  }
  if (area == TestArea::EI_CHECK || area == TestArea::EI_RAM) {
    return Target::hasExpansionInterface(_target);
  }
  return Target::hasModelI(_target) || _target == Target::Kind::UNKNOWN;
}

bool GlobalsClass::recordEvidence(const Probes::Findings& findings, const __FlashStringHelper* from,
                                  TestArea area) {
  if (!keepsEvidenceOf(area)) {
    logger.warnF(F("Ledger: %S not kept, the target is %S"), from, getTargetString());
    return false;
  }
  uint8_t ran = 0;
  uint8_t failed = 0;
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    ran = (uint8_t)(ran + (findings.ran.has(probe) ? 1 : 0));
    failed = (uint8_t)(failed + (findings.failed.has(probe) ? 1 : 0));
  }
  // The test has run, whether or not it noted a probe - ROM Detection on
  // ROMs it does not know, a DRAM suite on less than 16 KB: a swap waits for
  // it no longer.
  _areasRecorded = (uint8_t)(_areasRecorded | SwapCheck::bitOf(area));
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
    _areasFailed = (uint8_t)(_areasFailed | SwapCheck::bitOf(area));
  }
  if (failed == 0) {
    logger.infoF(F("Ledger: %S, %u probes, %u failed"), from, ran, failed);
  } else {
    // What failed first, by the ledger's name, and how many more. A warning,
    // not an error: a board set to Rev A records the three lines it holds.
    char first[LedgerText::FAILURE_SIZE + 5];
    LedgerText::failures(findings.failed, first, sizeof(first));
    logger.warnF(F("Ledger: %S, %u probes, %u failed: %s"), from, ran, failed, first);
  }
  return true;
}

void GlobalsClass::noteMachineRan(const __FlashStringHelper* how) {
  if (!_evidence.machineRan) {
    logger.infoF(F("Ledger: machine seen running its ROM (%S)"), how);
  }
  _evidence.machineRan = true;
}

void GlobalsClass::setPictureJudged(bool right) {
  if (right) {
    logger.infoF(F("Ledger: picture judged right by the operator"));
  } else {
    logger.warnF(F("Ledger: picture judged wrong by the operator"));
  }
  _evidence.pictureGood = right;
}

void GlobalsClass::_forgetEvidence() {
  if (!_evidence.empty()) {
    logger.infoF(F("Ledger: cleared"));
  }
  _evidence.clear();
  _areasRecorded = 0;
  _areasFailed = 0;
  _ramSuites.clear();
}

// A swap being judged that goes says so: "Ledger: cleared" is written only
// when there was evidence, and right after "Swap: entered" there is none.
void GlobalsClass::_forgetSwap() {
  if (_swap.pending) {
    logger.infoF(F("Swap: dropped"));
  }
  _swap.clear();
}

void GlobalsClass::clearEvidence() {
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
  busCanaryKnown.valid = false;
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
  busCanaryKnown.valid = false;
}

namespace {

// Tables, not switches: a switch that only returns addresses becomes a table
// of its own, in RAM (Texts.cpp). By BoardRevision, "Unknown" first.
const char BOARD_REVISION_NAMES[BOARD_REVISION_COUNT][8] PROGMEM = {
    "Unknown", "Rev A", "Rev D", "Rev E", "Rev G", "TEC 10", "TEC 20", "TEC 30", "TEC 40", "TEC 50",
};

// By Target::Kind, "not set" first.
const char TARGET_NAMES[(uint8_t)Target::Kind::COUNT][13] PROGMEM = {
    "not set", "nothing", "Model I", "Model I + EI", "EI alone", "EI outward",
};
static_assert((uint8_t)Target::Kind::UNKNOWN == 0 && (uint8_t)Target::Kind::PASS_THROUGH == 5,
              "TARGET_NAMES is in the order of Target::Kind");

}  // namespace

const __FlashStringHelper* GlobalsClass::getBoardRevisionString(BoardRevision rev) const {
  const uint8_t row = (uint8_t)rev < BOARD_REVISION_COUNT ? (uint8_t)rev : 0;
  return (const __FlashStringHelper*)BOARD_REVISION_NAMES[row];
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
  logger.infoF(F("Config: target %S -> %S"), getTargetString(), getTargetString(target));
  _target = target;
  clearEvidence();  // what was found out was found out about something else
}

const __FlashStringHelper* GlobalsClass::getTargetString(Target::Kind target) const {
  const uint8_t row = (uint8_t)target < (uint8_t)Target::Kind::COUNT ? (uint8_t)target : 0;
  return (const __FlashStringHelper*)TARGET_NAMES[row];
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
  logger.infoF(F("Config: lower-case mod %S"), hasLowerCase ? F("No -> Yes") : F("Yes -> No"));
  _hasLowerCaseMod = hasLowerCase;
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
  logger.infoF(F("Config: DRAM size %uKB -> %uKB"), _dramSizeKB, sizeKB);  // 0KB: not set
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

namespace {

// By TestOutcome.
const char OUTCOME_MARKS[3][5] PROGMEM = {"PASS", "FAIL", "INC."};

}  // namespace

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
  return (const __FlashStringHelper*)OUTCOME_MARKS[stored - 1];
}

const __FlashStringHelper* GlobalsClass::getLastOutcomeMark(TestArea area, TestArea other) const {
  const uint8_t stored = combineKept(_lastOutcome[(uint8_t)area], _lastOutcome[(uint8_t)other]);
  if (stored == 0) {
    return nullptr;
  }
  return (const __FlashStringHelper*)OUTCOME_MARKS[stored - 1];
}

const __FlashStringHelper* GlobalsClass::getLastOutcomeWord(TestArea area) const {
  const uint8_t stored = _lastOutcome[(uint8_t)area];
  if (stored == 0) {
    return F("none");
  }
  return Text::outcomeWord((TestOutcome)(stored - 1));
}

void logSystemReport() {
  Globals.logger.infoF(F("Report: BEGIN"));
  Globals.logger.infoF(F("Report: firmware=%S build=%S library=%u.%u.%u"), GlobalsClass::VERSION,
                       GlobalsClass::BUILD_ID, Model1.getVersionMajor(), Model1.getVersionMinor(),
                       Model1.getVersionRevision());
  // How it was built: the line above names a version that two commits of
  // the library carry, and the boot line, which names the path, is gone by
  // the time a report is asked for.
  // PLATFORMIO is PlatformIO's, on every file; PLATFORMIO_COMPILATION is
  // src/main.cpp's, on the sketch alone.
  Globals.logger.infoF(F("Report: path=%S libraryId=%S"),
#ifdef PLATFORMIO
                       F("PlatformIO"),
#else
                       F("Arduino"),
#endif
                       (const __FlashStringHelper*)LIBRARY_ID);
  Globals.logger.infoF(
      F("Report: display=%s %ux%u refresh=OCR2A:%u joystick=%u experimental=%u debug=%u"),
      M1Shield.getDisplayProvider().name(), M1Shield.getScreenWidth(), M1Shield.getScreenHeight(),
      (unsigned int)OCR2A, (unsigned int)HARNESS_ENABLE_JOYSTICK,
      (unsigned int)HARNESS_EXPERIMENTAL, (unsigned int)HARNESS_DEBUG);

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
  Globals.logger.infoF(
      F("Report: target=%S board=%S lowerCase=%S dramSize=%uKB%S dramDetected=%uKB"),
      Globals.getTargetString(), Globals.getBoardRevisionString(),
      Globals.getHasLowerCaseMod() ? F("Yes") : F("No"), Globals.getDRAMSizeKB(),
      dramSizeAssumedText(), Globals.getDetectedDRAMSizeKB());
  Globals.logger.infoF(F("Report: charGen=%S charMode=%S"), charGen, charMode);

  // What each test said when it last ran; "none" where it has not, or where
  // its last run was stopped.
  Globals.logger.infoF(
      F("Report: busCheck=%S detection=%S dram=%S vram=%S rom=%S eiCheck=%S eiRam=%S"),
      Globals.getLastOutcomeWord(TestArea::BUS_CHECK),
      Globals.getLastOutcomeWord(TestArea::DETECTION), Globals.getLastOutcomeWord(TestArea::DRAM),
      Globals.getLastOutcomeWord(TestArea::VRAM), Globals.getLastOutcomeWord(TestArea::ROM),
      Globals.getLastOutcomeWord(TestArea::EI_CHECK), Globals.getLastOutcomeWord(TestArea::EI_RAM));
  if (HARNESS_EXPERIMENTAL != 0) {  // the only builds with the cassette suite
    Globals.logger.infoF(F("Report: cassette=%S"), Globals.getLastOutcomeWord(TestArea::CASSETTE));
  }
  Globals.logger.infoF(F("Report: freeRam=%u minFree=%u uptime=%lus"), freeRamBytes(),
                       minFreeRamBytes(), millis() / 1000UL);

  // The parts ledger, as the Diagnosis screen has it.
  // The ledger, also while a swap is being judged and nothing is recorded
  // yet; "Ledger: empty" otherwise, so that a report without one can be told
  // from that of an older firmware.
  if (Ledger::hasAnything()) {
    Ledger::logBegin();
    Ledger::LineWriter ledger = Ledger::logWriter();
    Ledger::read(ledger);
    Ledger::logEnd();
  } else {
    Ledger::logEmpty();
  }
  Globals.logger.infoF(F("Report: END"));
}

const __FlashStringHelper* dramSizeAssumedText() {
  const bool assumed = Globals.getDetectedDRAMSizeKB() == 0 && !Globals.isDRAMSizeChosen() &&
                       Globals.getDRAMSizeKB() != 0;
  return assumed ? F(" assumed") : F("");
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
