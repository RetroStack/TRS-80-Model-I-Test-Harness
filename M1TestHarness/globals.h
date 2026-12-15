#ifndef GLOBALS_H
#define GLOBALS_H

#include <Arduino.h>
#include <Cassette.h>
#include <Keyboard.h>
#include <M1Shield.h>
#include <Model1.h>
#include <ROM.h>
#include <SerialLogger.h>
#include <Video.h>

#include "./BoardRevision.h"
#include "./Diagnosis.h"
#include "./HeldLines.h"
#include "./PackedTexts.h"
#include "./ProbeEvidence.h"
#include "./SwapCheck.h"
#include "./Target.h"
#include "./config.h"  // the build options, for every file that includes globals.h
#include "./test_types.h"

// Two settings of the Model I's video circuit that the harness can write: the
// character generator and the number of characters per line. These are the
// values the harness wrote last, not measurements. The character generator
// cannot be read back at all, a program on the Model I can change either,
// and a power cycle of the Model I resets both.
enum class CharGen : uint8_t { UNKNOWN, A, B };
enum class CharMode : uint8_t { UNKNOWN, CHARS_32, CHARS_64 };

// The menus that other screens return to. Each remembers the row it was left
// from, so that coming back does not start at the top again.
enum class MenuId : uint8_t { MAIN, DRAM, ROM, CASSETTE, VIDEO, ADVANCED, RAM_SINGLE, EXPANSION };
const uint8_t MENU_ID_COUNT = 8;
static_assert((uint8_t)MenuId::EXPANSION + 1 == MENU_ID_COUNT, "a row kept for every menu");

// What outlives a screen: the library's objects, the settings, and what the
// tests said when they last ran. One object, `Globals`.
//
// All of it is RAM. Nothing is written to EEPROM: after a power cycle of the
// harness the board revision is unknown again, no DRAM size is set, and no
// test has a result.
//
// A setter logs the change ("Config: DRAM size 16KB -> 48KB") when the value
// really changes, so a setting is logged where it is stored and nowhere
// else.
class GlobalsClass {
 public:
  Cassette cassette;
  Keyboard keyboard;
  ROM rom;
  SerialLogger logger;
  Video video;

  // All three are in flash (PROGMEM). Print them as a flash string - with %S in a
  // log format, or cast to const __FlashStringHelper* - never as a char*.
  static const char VERSION[];   // as in the top entry of CHANGELOG.md (scripts/version.sh)
  static const char BUILD_ID[];  // which source this was built from, see config.h
  // The library's commit, see config.h: one version of the library can name
  // two commits. The boot line and the report write it.
  static const char LIBRARY_ID[];

  GlobalsClass();

  // Connects the logger to the library's objects. Called first thing in
  // setup(), after Serial.begin(). Not done in the constructor: Globals,
  // Model1 and M1Shield are static objects in different source files, the
  // order in which their constructors run is unspecified, and the library's
  // constructors clear their logger - so wiring from this constructor works
  // only if it happens to run last.
  void begin();

  BoardRevision getBoardRevision() const;
  void setBoardRevision(BoardRevision rev);
  const __FlashStringHelper* getBoardRevisionString(BoardRevision rev) const;
  const __FlashStringHelper* getBoardRevisionString() const;  // of the current setting

  // What is at the other end of the cable, as the Target screen proposed
  // and the operator took it; UNKNOWN until then. Setting another one
  // forgets what the tests recorded: it is another machine.
  Target::Kind getTarget() const;
  void setTarget(Target::Kind target);
  // rowForm: as the main menu's Target row shows it, "Model I+EI" for
  // "Model I + EI".
  const __FlashStringHelper* getTargetString(Target::Kind target, bool rowForm = false) const;
  const __FlashStringHelper* getTargetString() const;  // of the current setting

  bool getHasLowerCaseMod() const;
  void setHasLowerCaseMod(bool hasLowerCase);

  // What the harness wrote last; UNKNOWN until it has written.
  CharGen getCharGenWritten() const;
  void setCharGenWritten(CharGen charGen);
  CharMode getCharModeWritten() const;
  void setCharModeWritten(CharMode charMode);

  uint16_t getDRAMSizeKB() const;
  void setDRAMSizeKB(uint16_t sizeKB);
  // The operator has chosen the size in the DRAM menu: from then on it is
  // theirs. Until then every hardware detection sets it.
  bool isDRAMSizeChosen() const;
  void chooseDRAMSizeKB(uint16_t sizeKB);

  uint16_t getDetectedDRAMSizeKB() const;
  void setDetectedDRAMSizeKB(uint16_t sizeKB);

  // The row a menu was left from; 0 until it has been left.
  uint8_t getMenuItem(MenuId menu) const;
  void setMenuItem(MenuId menu, uint8_t index);

  // What a test said when it last ran. A run without a verdict - stopped,
  // or not started - clears it: the earlier result no longer describes the
  // machine as the run left it.
  void setLastOutcome(TestArea area, TestOutcome outcome);
  void clearLastOutcome(TestArea area);
  // For the value column of a menu row: "PASS", "FAIL", "INC." for
  // INCONCLUSIVE - four characters are what a row has left - or null when
  // there is no result.
  const __FlashStringHelper* getLastOutcomeMark(TestArea area) const;
  // The same in full, for the log: "PASS", "FAIL", "INCONCLUSIVE", or "none".
  const __FlashStringHelper* getLastOutcomeWord(TestArea area) const;
  // Whether the area has a result from its last run.
  bool hasLastOutcome(TestArea area) const;
  // getLastOutcomeMark() for the main menu's Exp Interface row, whose tests
  // are taken together (expansionRowKept()).
  const __FlashStringHelper* getExpansionRowMark() const;

  // The boards HW Detection last found to fit what it saw (RevisionHints.h);
  // 0 until it has run. Forgotten with the evidence: it is about the
  // machine on the cable.
  uint8_t getFittingBoards() const;
  void setFittingBoards(uint8_t boards);
  // The test that is open was opened from Diagnosis: its MENU leads back
  // there (backToDiagnosis(), DiagnosisConsole.h). take...() asks once and
  // forgets; the main menu forgets it as well. is...() only asks: for the
  // prompt that names where a button leads (Text::pressForWayBack()).
  void setOpenedFromDiagnosis(bool opened);
  bool takeOpenedFromDiagnosis();
  bool isOpenedFromDiagnosis() const {
    return _openedFromDiagnosis;
  }

  // What the tests have found out about the machine so far, probe by probe:
  // what the Diagnosis screen eliminates with (Diagnosis.h). It is about one
  // machine, and the operator clears it for the next one. Setting the board
  // revision does not: that changes which parts are meant, not what was
  // found.
  const Diagnosis::Evidence& getEvidence() const;
  // Whether what a test of `area` finds is kept for the parts ledger with
  // the target that is set. A main board's tests need a target with a
  // Model I - or one not set, which counts as a Model I everywhere; an
  // interface's tests need a target with an interface; the bus check is kept
  // whatever the target. A finding about a board the target says is not
  // there is no finding about one of its parts.
  bool keepsEvidenceOf(TestArea area) const;
  // Adds what a test found, where keepsEvidenceOf() says so: true when it
  // was kept. `from` names the test in the log, `area` says which test it
  // was. `completesArea`: it ran as a whole, and a swap that waits for it to
  // run again waits no longer - not so one algorithm of a RAM suite, whose
  // failures are kept all the same.
  bool recordEvidence(const Probes::Findings& findings, const __FlashStringHelper* from,
                      TestArea area, bool completesArea = true);
  // The tests that have recorded something since the evidence was last
  // cleared, a bit each (SwapCheck::bitOf).
  uint16_t getAreasRecorded() const;
  // The machine was seen running its ROM (SeenWorking.h). `how` is for the
  // log: "prompt on the screen".
  void noteMachineRan(const __FlashStringHelper* how);
  // The operator looked at a test screen on the Model I's monitor and found
  // it right, or not: the evidence there is for the video chain.
  void setPictureJudged(bool right);
  // Forgets all of it, a swap that is being judged included, and the last
  // results with it: LEFT on Diagnosis, and another target.
  void clearEvidence();

  // Two parts have changed places (SwapCheck.h): by their numbers in the
  // table of parts in use. What ran and what failed is kept to judge the
  // tests that follow by; the evidence itself is forgotten - it was found
  // about another arrangement of chips. `stayed`: the swap before this one
  // ended with the same failures.
  const SwapCheck::Swap& getSwap() const;
  void beginSwap(uint8_t from, uint8_t with, bool stayed);

  // The lines the last Bus Check found held (HeldLines.h). A screen that
  // would drive one of them opens only at a second press (HeldLineGate.h).
  // Each Bus Check that gets as far as its checks sets it; none before.
  const HeldLines::Record& getHeldLines() const {
    return _heldLines;
  }
  // A takeover has logged that it drove one of them: once a Bus Check.
  void setHeldLineDrivenSaid() {
    _heldLines = HeldLines::withDrivenSaid(_heldLines);
  }
  void setHeldLines(const HeldLines::Record& lines) {
    _heldLines = lines;
  }

 private:
  BoardRevision _boardRevision;
  Target::Kind _target;
  bool _hasLowerCaseMod;
  CharGen _charGenWritten;
  CharMode _charModeWritten;
  uint16_t _dramSizeKB;          // what the tests and the viewer use; 0: not set
  uint16_t _detectedDRAMSizeKB;  // what hardware detection found; 0: none, or not run
  bool _dramSizeChosen;          // set by the operator, not by detection
  uint8_t _fittingBoards;        // see getFittingBoards()
  bool _openedFromDiagnosis;     // see setOpenedFromDiagnosis()
  uint8_t _menuItem[MENU_ID_COUNT];
  uint8_t _lastOutcome[TEST_AREA_COUNT];  // 0: none, otherwise 1 + TestOutcome
  Diagnosis::Evidence _evidence;
  uint16_t _areasRecorded;              // the tests that have recorded evidence, a bit each
  uint16_t _areasFailed;                // and the ones that have recorded a failure
  ProbeEvidence::RamSuites _ramSuites;  // what the RAM suites found of each bit
  SwapCheck::Swap _swap;
  HeldLines::Record _heldLines;

  void _forgetEvidence();
  void _forgetSwap();  // a swap being judged is dropped, and logged
  // What does not hold for the board as set now is dropped; `setting` names
  // the setting that changed, for the log.
  void _forgetForBoard(const __FlashStringHelper* setting);
};

extern GlobalsClass Globals;

// A run's verdict, kept: the LED shows it (StatusLed.h) and the menu row of
// `area` marks it (GlobalsClass::setLastOutcome()). And a run that ended
// without one: the LED off and the mark cleared. Free functions, so that
// Globals itself drives no LED.
void keepOutcome(TestArea area, TestOutcome outcome);
void keepNoOutcome(TestArea area);

// A debug-level line in the serial log, for detail that is only wanted when
// something is being investigated:
//
//   LOG_DEBUG(F("Detect: probing %04X"), address);
//
// Every build writes them, beside the library's own [DBUG] lines.
#define LOG_DEBUG(...) Globals.logger.debugF(__VA_ARGS__)

// " assumed" after a DRAM size in the log where detection set it to other
// than what answered - the fallback where nothing did, or the 16K bank a fault
// ended the scan in - not what it measured or the operator set; "". And
// whether it is so.
const __FlashStringHelper* dramSizeAssumedText();
bool dramSizeAssumed();

// The RAM that is free right now: the gap between the top of the heap and the
// stack. Memory that was freed below the top of the heap is not in it, so
// this is the least that is free, and the figure that matters: it is what a
// deeper call or a larger screen has left.
uint16_t freeRamBytes();
void paintFreeRam();         // once, at the start of setup()
uint16_t minFreeRamBytes();  // the least free there has been since

// Writes what a support request needs to the serial log, between a
// "Report: BEGIN" and a "Report: END" line: the firmware, how it was built,
// the display, what is set, and what the tests said when they last ran.
// Nothing is read from the Model I for it. About sends it on RIGHT.
void logSystemReport();

// Whether none of a log call's arguments is a packed text: printf would
// print a packed %S argument's packed bytes (PackedText.h).
template <typename T>
struct IsPackedText {
  static const bool value = false;
};
template <>
struct IsPackedText<PackedText> {
  static const bool value = true;
};
template <typename... Args>
struct NonePacked {
  static const bool value = true;
};
template <typename First, typename... Rest>
struct NonePacked<First, Rest...> {
  static const bool value = !IsPackedText<First>::value && NonePacked<Rest...>::value;
};

// A line in the serial log from a packed format (PackedText.h), as
// Globals.logger.infoF() writes one from a format in flash:
//
//   logInfo(TX("Bus: ROM canary cannot judge (%S), no ROM answers"), who);
//
// The line is formatted as the library formats one, into a buffer of the
// same size, a conversion at a time (formatPacked()): about 40 bytes of
// stack more than an F() format (conventions 3.3). An argument cannot be a
// packed text: %S reads its text from flash as it is, so it stays F().
void logPacked(ILogger::Level level, PackedText format, ...);

// A line that is formatted already, as it is: where Globals.logger.infoF(
// F("%s"), text) would copy it into a second buffer of LOG_MESSAGE_SIZE bytes
// first (the ledger's lines, LedgerLog.h). The text is at most
// LOG_MESSAGE_SIZE - 1 characters, as that copy would cut it.
void logText(ILogger::Level level, const char* text);

template <typename... Args>
void logInfo(PackedText format, Args... args) {
  static_assert(NonePacked<Args...>::value, "a %S argument cannot be packed: F() it");
  logPacked(ILogger::LOGGER_LEVEL_INFO, format, args...);
}

template <typename... Args>
void logWarn(PackedText format, Args... args) {
  static_assert(NonePacked<Args...>::value, "a %S argument cannot be packed: F() it");
  logPacked(ILogger::LOGGER_LEVEL_WARN, format, args...);
}

template <typename... Args>
void logErr(PackedText format, Args... args) {
  static_assert(NonePacked<Args...>::value, "a %S argument cannot be packed: F() it");
  logPacked(ILogger::LOGGER_LEVEL_ERROR, format, args...);
}

// The level of an outcome's line: PASS info, INCONCLUSIVE a warning, FAIL
// an error (docs/conventions.md, 3.2). Comparisons, not a switch: a switch
// that only maps values can become a table in RAM.
inline ILogger::Level levelOf(TestOutcome outcome) {
  return outcome == TestOutcome::PASS           ? ILogger::LOGGER_LEVEL_INFO
         : outcome == TestOutcome::INCONCLUSIVE ? ILogger::LOGGER_LEVEL_WARN
                                                : ILogger::LOGGER_LEVEL_ERROR;
}

// One line at the level of an outcome (levelOf()), where only the level is
// chosen at run time: the arguments are passed once, not once for each
// level.
template <typename... Args>
void logByOutcome(TestOutcome outcome, PackedText format, Args... args) {
  static_assert(NonePacked<Args...>::value, "a %S argument cannot be packed: F() it");
  logPacked(levelOf(outcome), format, args...);
}

#endif  // GLOBALS_H
