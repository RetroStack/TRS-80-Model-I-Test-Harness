// The settings in the Mega's EEPROM: the Arduino side of SettingsStore.h,
// which makes and checks the bytes. See loadStoredSettings() in globals.h.

#include "./SettingsStore.h"

#include <avr/eeprom.h>

#include "./BusScope.h"
#include "./FlashList.h"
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

}  // namespace

void loadStoredSettings() {
  uint8_t block[SettingsStore::SETTINGS_SIZE];
  Eeprom eeprom;
  SettingsStore::load(eeprom, SettingsStore::SETTINGS_AT, block, sizeof(block));
  SettingsStore::Settings stored;
  const SettingsStore::Status status = SettingsStore::decode(block, stored);
  if (status == SettingsStore::Status::ABSENT) {
    return;  // never stored: the harness starts as it always did
  }
  if (status != SettingsStore::Status::VALID) {
    logWarn(TX("Config: stored settings invalid (%S), not used"),
            (const __FlashStringHelper*)FlashList::nth(
                INVALID_WORDS, (uint8_t)((uint8_t)status - (uint8_t)SettingsStore::Status::MAGIC)));
    // Written again, with what is set then, at the first chance loop() has.
    Globals.markUnsaved();
    return;
  }
  // Each setter logs what it changes, as when the operator sets it.
  logInfo(TX("Config: stored settings applied"));
  Globals.setBoardRevision(stored.board);
  if (stored.dramKB != 0) {
    Globals.chooseDRAMSizeKB(stored.dramKB);
  }
  Globals.setTestMod(stored.testMod);
}

// Asked at every pass of loop(), and so between two runs of a screen's work:
// in a few cycles, unless a setting has changed. Not while the harness holds
// the bus - a takeover's hold, or Bus Check's and Signal Gen's raw ones: a
// cell takes 3.3 ms, which a hold must not wait for. The setters mark a
// change only when the operator - or the store, at start-up - sets another
// value, and store() writes only the bytes that differ: a few cells for each
// change by hand, nothing at a start whose settings were stored.
void storeChanges() {
  if (harnessHoldsBus() || !Globals.takeUnsaved()) {
    return;
  }
  uint8_t block[SettingsStore::SETTINGS_SIZE];
  SettingsStore::encode(Globals.getStoredSettings(), block);
  Eeprom eeprom;
  const uint8_t written =
      SettingsStore::store(eeprom, SettingsStore::SETTINGS_AT, block, sizeof(block));
  if (written != 0) {
    logInfo(TX("Config: EEPROM written, %u bytes"), written);
  }
}
