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
#include "./BridgedLines.h"
#include "./Diagnosis.h"
#include "./HeldLines.h"
#include "./PackedTexts.h"
#include "./ProbeEvidence.h"
#include "./RunAll.h"
#include "./SettingsStore.h"
#include "./StoredResults.h"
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
// All of it is RAM. The settings the operator makes - the board revision,
// the DRAM size chosen, TESTMod - are kept in EEPROM as well
// (SettingsStore.h): read at start-up, written back when one has changed
// (loadStoredSettings(), storeChanges() below). So is what the tests found
// (StoredResults.h), which Diagnosis offers after a reset. What is on the
// cable, the lower-case modification and the lines the last Bus Check found
// held start again with every reset.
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
  // How it was built: "PlatformIO", or "Arduino" for the Arduino IDE and
  // arduino-cli. The boot line and the report write it beside BUILD_ID.
  static const __FlashStringHelper* buildPath();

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

  // Whether the TESTMod fix is on the board, as the operator says: the
  // harness cannot see it (SettingsStore.h). With Yes a takeover is refused
  // while WAIT* reads LOW (BusScope.h).
  TestMod getTestMod() const;
  void setTestMod(TestMod mod);
  const __FlashStringHelper* getTestModString() const;  // "Unknown", "No" or "Yes"

  // What the store keeps of the settings (SettingsStore::Settings): the size
  // chosen in the DRAM menu, not one detection set.
  SettingsStore::Settings getStoredSettings() const;
  // Something the store keeps has changed since it last wrote it: marked by
  // each setter, taken - asked once and forgotten - by storeChanges().
  void markUnsaved();
  bool takeUnsaved();

  // What the tests found, in one piece, as the store keeps it
  // (StoredResults.h).
  const StoredResults::Results& getResults() const;
  // Results stored before this start, which Diagnosis offers and the
  // operator has not answered yet: until then the store does not write over
  // them. Set at start-up where a block was found (loadStoredSettings()).
  bool resultsOffered() const;
  void setResultsOffered(bool offered);
  // RIGHT on Diagnosis's offer: what was stored is added to what the session
  // has found (StoredResults::restore()), and stored again.
  void restoreResults(const StoredResults::Results& stored);

  uint16_t getDetectedDRAMSizeKB() const;
  void setDetectedDRAMSizeKB(uint16_t sizeKB);

  // The row a menu was left from; 0 until it has been left.
  uint8_t getMenuItem(MenuId menu) const;
  void setMenuItem(MenuId menu, uint8_t index);

  // What a test said when it last ran (keptOf(), test_types.h). A run
  // without a verdict - skipped, stopped - replaces it too, as SKIPPED or
  // ABORTED: the earlier result no longer describes the machine as the run
  // left it. clear...(): none, until a run that has begun has its verdict.
  void setLastOutcome(TestArea area, TestOutcome outcome);
  void setLastOutcome(TestArea area, NoVerdict why);
  void clearLastOutcome(TestArea area);
  // For the value column of a menu row: "PASS", "FAIL", "INC." for
  // INCONCLUSIVE - four characters are what a row has left - or null when
  // there is no verdict.
  const __FlashStringHelper* getLastOutcomeMark(TestArea area) const;
  // The same in full, for the report: "PASS", "FAIL", "INCONCLUSIVE",
  // "skipped", "aborted", or "none".
  const __FlashStringHelper* getLastOutcomeWord(TestArea area) const;
  // Whether the area has a verdict from its last run: skipped and aborted
  // are none.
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
  bool isOpenedFromDiagnosis() const;

  // A run of all tests from Diagnosis (RunAll.h): where it is, and the tests
  // it has had a verdict from. Kept in EEPROM with what the tests found
  // (storeChanges()): setRun() marks it unsaved. The verdict of a test
  // Diagnosis opened lands in it (setLastOutcome()); takeRunLanded() asks
  // once whether one has, for the test's countdown (runAllForward(),
  // DiagnosisConsole.h).
  const RunAll::Run& getRun() const;
  void setRun(RunAll::Run run);
  bool takeRunLanded();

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
  // it right, or not: the evidence there is for the video chain. The answer
  // is kept here, the one place the Test Screens' answer lives, and
  // forgotten with the evidence; the ledger's evidence has a picture found
  // right (Diagnosis::Evidence::pictureGood), and for one found wrong the
  // ledger names the video chain's parts to look at (Ledger::lookAtWords()).
  void setPictureJudged(bool right);
  Picture getPictureJudged() const;
  // The ROM set the last ROM Detection or HW Detection recognised, a name in
  // the library's flash; null where none was, or none has run. Forgotten
  // with the evidence: it is about the machine on the cable.
  const __FlashStringHelper* getRomSet() const;
  void setRomSet(const __FlashStringHelper* name);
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
  const HeldLines::Record& getHeldLines() const;
  // A takeover has logged that it drove one of them: once a Bus Check.
  void setHeldLineDrivenSaid();
  void setHeldLines(const HeldLines::Record& lines);
  // The lines the last Bus Check found following each other
  // (BridgedLines.h): said by Diagnosis, the ledger's log and the report,
  // judged by nothing. Each Bus Check sets it from its crosstalk check's
  // result, or nullptr where that did not run; clearEvidence() forgets it.
  const BridgedLines::Record& getBridgedLines() const;
  void setBridgedLines(const Crosstalk::Result* found);

 private:
  void _forgetEvidence();
  void _landed(TestArea area);  // a verdict, for a run of all tests
  void _forgetSwap();           // a swap being judged is dropped, and logged
  // What does not hold for the board as set now is dropped; `setting` names
  // the setting that changed, for the log.
  void _forgetForBoard(const __FlashStringHelper* setting);

  BoardRevision _boardRevision;
  Target::Kind _target;
  bool _hasLowerCaseMod;
  CharGen _charGenWritten;
  CharMode _charModeWritten;
  uint16_t _dramSizeKB;                // what the tests and the viewer use; 0: not set
  bool _dramSizeChosen;                // set by the operator, not by detection
  const __FlashStringHelper* _romSet;  // see getRomSet()
  bool _openedFromDiagnosis;           // see setOpenedFromDiagnosis()
  uint8_t _stored;   // TESTMod in bits 0-1, markUnsaved()'s and setResultsOffered()'s bits
  RunAll::Run _run;  // see getRun()
  uint8_t _menuItem[MENU_ID_COUNT];
  // What the tests found - the evidence, the results, a swap, what HW
  // Detection saw, the lines that follow each other, the answer on Test
  // Screens - as the store keeps it.
  StoredResults::Results _results;
  HeldLines::Record _heldLines;
};

extern GlobalsClass Globals;

// A run's verdict, kept: the LED shows it (StatusLed.h) and the menu row of
// `area` marks it (GlobalsClass::setLastOutcome()). And a run that ended
// without one, skipped or stopped: the LED off, no mark, and the report says
// which. Free functions, so that Globals itself drives no LED.
void keepOutcome(TestArea area, TestOutcome outcome);
void keepNoOutcome(TestArea area, NoVerdict why);

// The settings in EEPROM (SettingsStore.h), in SettingsStore.cpp. Read once,
// at start-up before the first screen: those kept are applied through the
// setters, which log each that changes, after one line that says where they
// come from; an invalid block is said in one line and not used - the
// Welcome page shows what it found (WelcomeConsole.h). The results
// beside them (StoredResults.h) are only checked there: Diagnosis offers
// them. Written from loop(), never from setup() and never while the harness
// holds the bus - a BusScope's hold or a raw one (harnessHoldsBus()): only
// when a setter or a record point has marked them, and then only the bytes
// that differ, with one line in the log.
SettingsStore::Status loadStoredSettings();
void storeChanges();
// Diagnosis's offer of the results stored before this start
// (DiagnosisConsole.h). ASK: whether they add something to what the session
// has found, on the boards it is set to (StoredResults::offers()) - where
// not, the offer goes. KEEP, RIGHT: added to the session's
// (restoreResults()); FORGET, LEFT: not; the log says which. Once the offer
// has gone, the session's own results are stored over them. True only for
// an ASK that offers.
enum class StoredAnswer : uint8_t { ASK, KEEP, FORGET };
bool storedResults(StoredAnswer answer);

// " assumed" after a DRAM size in the log where detection set it to other
// than what answered - the fallback where nothing did, or the 16K bank a fault
// ended the scan in - not what it measured or the operator set; "". And
// whether it is so.
const __FlashStringHelper* dramSizeAssumedText();
bool dramSizeAssumed();

// The serial log's calls - logInfo() and the others, LOG_DEBUG - for every
// file that includes this one.
#include "./Log.h"

#endif  // GLOBALS_H
