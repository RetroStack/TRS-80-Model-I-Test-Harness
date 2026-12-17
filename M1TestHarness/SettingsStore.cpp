// The settings and the results in the Mega's EEPROM: the Arduino side of
// SettingsStore.h and StoredResults.h, which make and check the bytes. See
// loadStoredSettings() in globals.h.

#include "./SettingsStore.h"

#include <avr/eeprom.h>

#include "./BusScope.h"
#include "./FlashList.h"
#include "./RunAll.h"
#include "./StoredResults.h"
#include "./globals.h"

namespace {

// The EEPROM as SettingsStore's functions take it. A cell is written with
// eeprom_update_byte(), which leaves one that holds the byte alone - never a
// blind write; store() only writes the ones that differ already.
struct Eeprom {
  uint8_t read(uint16_t at) {
    return eeprom_read_byte((const uint8_t*)(uintptr_t)at);
  }
  void write(uint16_t at, uint8_t value) {
    eeprom_update_byte((uint8_t*)(uintptr_t)at, value);
  }
};

// Why a block is not used, by SettingsStore::Status from MAGIC on.
constexpr char INVALID_WORDS[] PROGMEM =
    "magic\0"
    "version\0"
    "crc\0"
    "tables\0"
    "field\0";
static_assert(FlashList::entries(INVALID_WORDS) ==
                  (uint8_t)SettingsStore::Status::FIELD - (uint8_t)SettingsStore::Status::MAGIC + 1,
              "a word for every invalid block");

// One line for a block that is there and does not check out: not used.
void sayInvalid(const __FlashStringHelper* what, SettingsStore::Status status) {
  logWarn(TX("Config: stored %S invalid (%S), not used"), what,
          (const __FlashStringHelper*)FlashList::nth(
              INVALID_WORDS, (uint8_t)((uint8_t)status - (uint8_t)SettingsStore::Status::MAGIC)));
}

// The boards the session's results are about (StoredResults::boardOf()).
uint8_t resultsBoard() {
  return StoredResults::boardOf(Globals.getBoardRevision(), Globals.getTarget(),
                                Globals.getHasLowerCaseMod());
}

}  // namespace

// Out of line: its blocks are on the stack while it runs, not under every
// screen for as long as the harness runs (setup() is inlined into main()).
__attribute__((noinline)) SettingsStore::Status loadStoredSettings() {
  Eeprom eeprom;
  // The results first, only checked: Diagnosis offers them, at the operator's
  // word (storedResults()). Until then the store keeps them as they are.
  StoredResults::Block results;
  SettingsStore::load(eeprom, SettingsStore::RESULTS_AT, results, sizeof(results));
  const SettingsStore::Status found = SettingsStore::checkResults(
      results, StoredResults::VERSION, SettingsStore::TABLES_HASH, StoredResults::SIZE);
  if (found == SettingsStore::Status::VALID) {
    Globals.setResultsOffered(true);
  } else if (found != SettingsStore::Status::ABSENT) {
    sayInvalid(F("results"), found);
  }
  // A run of all tests that the reset cut short: Diagnosis offers to go on
  // with it (RunAll.h). Any other is no run; one that does not check out is
  // said, and written again as none.
  uint8_t run[RunAll::BLOCK_SIZE];
  SettingsStore::load(eeprom, SettingsStore::RUN_AT, run, sizeof(run));
  RunAll::Run started;
  const SettingsStore::Status runFound = RunAll::decode(run, started);
  if (runFound != SettingsStore::Status::VALID && runFound != SettingsStore::Status::ABSENT) {
    sayInvalid(F("run"), runFound);
    Globals.markUnsaved();
  } else if (started.phase == RunAll::Phase::OFFERED) {
    Globals.setRun(started);
  }

  uint8_t block[SettingsStore::SETTINGS_SIZE];
  SettingsStore::load(eeprom, SettingsStore::SETTINGS_AT, block, sizeof(block));
  SettingsStore::Settings stored;
  const SettingsStore::Status status = SettingsStore::decode(block, stored);
  if (status == SettingsStore::Status::ABSENT) {
    return status;  // never stored: the harness starts as it always did
  }
  if (status != SettingsStore::Status::VALID) {
    sayInvalid(F("settings"), status);
    // Written again, with what is set then, at the first chance loop() has.
    Globals.markUnsaved();
    return status;
  }
  // Each setter logs what it changes, as when the operator sets it.
  logInfo(TX("Config: stored settings applied"));
  Globals.setBoardRevision(stored.board);
  if (stored.dramKB != 0) {
    Globals.chooseDRAMSizeKB(stored.dramKB);
  }
  Globals.setTestMod(stored.testMod);
  return status;
}

// Asked at every pass of loop(), and so between two runs of a screen's work:
// in a few cycles, unless something kept has changed. Not while the harness
// holds the bus - a takeover's hold, or Bus Check's and Signal Gen's raw
// ones: a cell takes 3.3 ms, which a hold must not wait for. Something is
// marked only when the operator - or the store, at start-up - sets another
// value, or a test records, and store() writes only the bytes that differ: a
// few cells for a setting changed by hand or a verdict that landed, none at
// a start whose settings were stored. Some 100,000 writes wear a cell: a
// cell of the results that changes with every verdict lasts thousands of
// sessions. Out of line: its blocks are on the stack only while it runs,
// not under every screen.
__attribute__((noinline)) void storeChanges() {
  if (harnessHoldsBus() || !Globals.takeUnsaved()) {
    return;
  }
  Eeprom eeprom;
  // One buffer, a block at a time.
  union {
    uint8_t settings[SettingsStore::SETTINGS_SIZE];
    StoredResults::Block results;
    uint8_t run[RunAll::BLOCK_SIZE];
  } block;
  SettingsStore::encode(Globals.getStoredSettings(), block.settings);
  uint8_t written = SettingsStore::store(eeprom, SettingsStore::SETTINGS_AT, block.settings,
                                         sizeof(block.settings));
  // Results stored before this start are not written over while Diagnosis
  // offers them.
  if (!Globals.resultsOffered()) {
    StoredResults::encode(Globals.getResults(), resultsBoard(), SettingsStore::TABLES_HASH,
                          block.results);
    written = (uint8_t)(written + SettingsStore::store(eeprom, SettingsStore::RESULTS_AT,
                                                       block.results, sizeof(block.results)));
  }
  // A run of all tests after the results it counts on: a reset between the
  // two leaves a verdict that the run does not count yet, which it runs
  // again, never one it counts and does not have. One offered and not
  // answered is the same bytes as the run stored.
  RunAll::encode(Globals.getRun(), block.run);
  written = (uint8_t)(written + SettingsStore::store(eeprom, SettingsStore::RUN_AT, block.run,
                                                     sizeof(block.run)));
  if (written != 0) {
    logInfo(TX("Config: EEPROM written, %u bytes"), written);
  }
}

__attribute__((noinline)) bool storedResults(StoredAnswer answer) {
  StoredResults::Block block;
  Eeprom eeprom;
  SettingsStore::load(eeprom, SettingsStore::RESULTS_AT, block, sizeof(block));
  StoredResults::Results stored;
  uint8_t board;
  const bool read = StoredResults::decode(block, SettingsStore::TABLES_HASH, stored, board) ==
                    SettingsStore::Status::VALID;
  if (answer == StoredAnswer::ASK) {
    if (read && StoredResults::offers(Globals.getResults(), stored, board, resultsBoard())) {
      return true;
    }
    // Nothing the session has not found, or found on other boards: not
    // offered.
  } else {
    if (answer == StoredAnswer::KEEP && read) {
      Globals.restoreResults(stored);
    }
    logInfo(answer == StoredAnswer::KEEP ? TX("Ledger: stored results kept")
                                         : TX("Ledger: stored results forgotten"));
  }
  // The session's own results are stored from now on, over these.
  Globals.setResultsOffered(false);
  Globals.markUnsaved();
  return false;
}
