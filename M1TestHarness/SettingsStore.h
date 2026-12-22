#ifndef SETTINGS_STORE_H
#define SETTINGS_STORE_H

// What outlives a reset of the harness, kept in the Mega's EEPROM (4 KB): the
// settings the operator made, and - each block checked on its own - what the
// tests found, and C146's run of all tests. The layout follows the design in
// docs/architecture/roles-and-modes.md ("EEPROM layout"): a magic, a version
// and a crc8 for each block, and the run's state from 0x0040.
//
//   0x0000  settings  'M','1', version, board revision, DRAM size chosen,
//                     TESTMod, a byte kept for the lower-case flag, crc8
//   0x0040  the run of all tests (C146 defines it), to 0x00FF
//   0x0100  results   'M','E', version, the tables' hash, what the tests
//                     found (StoredResults.h), crc8
//
// A block whose first byte reads FF was never written, or was erased: it is
// absent, not invalid. Any other block that does not check out - another
// magic, another version, a wrong crc8, a field out of range, or results of
// other tables - is invalid and is not used.
//
// The bytes are made and read here, as pure functions over a byte array;
// what reads and writes the EEPROM is a type with read(at) and write(at,
// byte) (SettingsStore.cpp's over avr/eeprom.h, the host tests' fake one).
// store() writes only the bytes that differ.
//
// No Arduino dependency: test/test_settings_store runs it.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "./BoardRevision.h"
#include "./memory_map.h"

// Whether the TESTMod fix is on the board - TEST* to the bus buffers cut,
// BUSAK* in its place (the library's docs/TESTMod.md). The harness cannot see
// it: BUSAK* is not on the edge connector. The operator says so in the main
// menu, and until then it is not known.
enum class TestMod : uint8_t { UNKNOWN, NO, YES };
const uint8_t TEST_MOD_COUNT = 3;

// The answer after a press on the main menu's TESTMod row: forward (RIGHT,
// SELECT) Unknown, No, Yes and round again; back (LEFT) Yes, No, Unknown,
// where it stays. No comes before Yes, and LEFT does not come round to Yes:
// a press too many does not say the fix is there.
inline TestMod stepTestMod(TestMod mod, bool back) {
  if (back) {
    return mod == TestMod::UNKNOWN ? TestMod::UNKNOWN : (TestMod)((uint8_t)mod - 1);
  }
  return (TestMod)(((uint8_t)mod + 1) % TEST_MOD_COUNT);
}

namespace SettingsStore {

const uint16_t EEPROM_SIZE = 4096;

// Where each block begins.
const uint16_t SETTINGS_AT = 0x0000;
const uint16_t RUN_AT = 0x0040;
const uint16_t RESULTS_AT = 0x0100;

// The first byte of every block, and the second, which says which block it
// is: '1' for the settings, as the design has it.
const uint8_t MARK = 'M';
const uint8_t SETTINGS_KIND = '1';
const uint8_t RESULTS_KIND = 'E';
// A block's first byte as never written, or erased.
const uint8_t BLANK = 0xFF;

// The first 32 bits of the sha256 that the generated fault tables carry
// ("Sources: sha256 ..." in M1TestHarness/dictionaries/*.h): what the tests
// found is stored as the probes and the parts of these tables number them,
// and means nothing with others. test_settings_store holds it to the tables;
// a regeneration of the tables changes it.
const uint32_t TABLES_HASH = 0x09c423c5UL;

// What a block was found to be.
enum class Status : uint8_t {
  VALID,
  ABSENT,   // never written, or erased: its first byte reads FF
  MAGIC,    // not a block of this harness, or another block
  VERSION,  // written by a firmware with another layout
  CRC,      // its bytes are not the ones written
  LAYOUT,   // results of other tables
  FIELD     // a value this firmware does not know
};

// CRC-8 with the polynomial 0x07, as avr-libc's _crc8_ccitt_update().
inline uint8_t crc8(const uint8_t* bytes, uint8_t count) {
  uint8_t crc = 0;
  while (count-- != 0) {
    crc = (uint8_t)(crc ^ *bytes++);
    for (uint8_t bit = 0; bit < 8; bit++) {
      crc = (uint8_t)((crc & 0x80) != 0 ? (crc << 1) ^ 0x07 : crc << 1);
    }
  }
  return crc;
}

// A block of `size` bytes: the magic and its kind, the version, what the
// caller has put from byte 3 on, and the crc8 of all of it in its last byte.
inline void seal(uint8_t* block, uint8_t kind, uint8_t version, uint8_t size) {
  block[0] = MARK;
  block[1] = kind;
  block[2] = version;
  block[size - 1] = crc8(block, (uint8_t)(size - 1));
}

// Whether a block read back is one seal() made with that kind and version.
// Not inlined: the settings and the results ask it.
__attribute__((noinline)) inline Status check(const uint8_t* block, uint8_t kind, uint8_t version,
                                              uint8_t size) {
  if (block[0] == BLANK) {
    return Status::ABSENT;
  }
  if (block[0] != MARK || block[1] != kind) {
    return Status::MAGIC;
  }
  if (block[2] != version) {
    return Status::VERSION;
  }
  if (crc8(block, (uint8_t)(size - 1)) != block[size - 1]) {
    return Status::CRC;
  }
  return Status::VALID;
}

// ---------------------------------------------------------------------------
// The settings
// ---------------------------------------------------------------------------

const uint8_t SETTINGS_VERSION = 1;

// What is kept of them. Target is not: what is on the cable is asked at every
// start (roles-and-modes.md). Nor is the lower-case modification until the
// design has a field for it: its byte is kept, FF.
struct Settings {
  BoardRevision board;
  uint8_t dramKB;  // the size chosen in the DRAM menu, a standard one; 0 none
  TestMod testMod;
};

// The settings block, byte by byte.
enum SettingsByte : uint8_t {
  SETTINGS_BOARD = 3,
  SETTINGS_DRAM,
  SETTINGS_TEST_MOD,
  SETTINGS_LOWER_CASE,  // kept for the lower-case flag
  SETTINGS_CRC,
  SETTINGS_SIZE
};
static_assert(SETTINGS_AT + SETTINGS_SIZE <= RUN_AT, "the settings end before the run's state");

// A DRAM size the store keeps: none, or one the DRAM menu steps through. One
// the operator took from detection, which is not standard, is not kept:
// detection finds it again.
inline bool keepsDramKB(uint16_t sizeKB) {
  return sizeKB == 0 || MemoryMap::standardDramSizeIndex(sizeKB) >= 0;
}

inline void encode(const Settings& settings, uint8_t (&block)[SETTINGS_SIZE]) {
  block[SETTINGS_BOARD] = (uint8_t)settings.board;
  block[SETTINGS_DRAM] = keepsDramKB(settings.dramKB) ? settings.dramKB : 0;
  block[SETTINGS_TEST_MOD] = (uint8_t)settings.testMod;
  block[SETTINGS_LOWER_CASE] = BLANK;
  seal(block, SETTINGS_KIND, SETTINGS_VERSION, SETTINGS_SIZE);
}

// `settings` is set only where the block is VALID.
inline Status decode(const uint8_t (&block)[SETTINGS_SIZE], Settings& settings) {
  const Status status = check(block, SETTINGS_KIND, SETTINGS_VERSION, SETTINGS_SIZE);
  if (status != Status::VALID) {
    return status;
  }
  if (block[SETTINGS_BOARD] >= BOARD_REVISION_COUNT || !keepsDramKB(block[SETTINGS_DRAM]) ||
      block[SETTINGS_TEST_MOD] >= TEST_MOD_COUNT) {
    return Status::FIELD;
  }
  settings.board = (BoardRevision)block[SETTINGS_BOARD];
  settings.dramKB = block[SETTINGS_DRAM];
  settings.testMod = (TestMod)block[SETTINGS_TEST_MOD];
  return Status::VALID;
}

// ---------------------------------------------------------------------------
// The results: their header, before what the tests found (C145)
// ---------------------------------------------------------------------------

// The tables' hash, after the version.
const uint8_t RESULTS_HASH = 3;
const uint8_t RESULTS_HEADER = RESULTS_HASH + 4;

// A results block of `size` bytes, what the tests found from RESULTS_HEADER
// on: with the hash of the tables `hash` and sealed.
inline void sealResults(uint8_t* block, uint8_t version, uint32_t hash, uint8_t size) {
  for (uint8_t i = 0; i < 4; i++) {
    block[RESULTS_HASH + i] = (uint8_t)(hash >> (8 * i));
  }
  seal(block, RESULTS_KIND, version, size);
}

// Whether a results block read back is one sealResults() made with that
// version for the tables of `hash`. Not inlined: the start and Diagnosis
// ask it.
__attribute__((noinline)) inline Status checkResults(const uint8_t* block, uint8_t version,
                                                     uint32_t hash, uint8_t size) {
  const Status status = check(block, RESULTS_KIND, version, size);
  if (status != Status::VALID) {
    return status;
  }
  for (uint8_t i = 0; i < 4; i++) {
    if (block[RESULTS_HASH + i] != (uint8_t)(hash >> (8 * i))) {
      return Status::LAYOUT;
    }
  }
  return Status::VALID;
}

// ---------------------------------------------------------------------------
// The EEPROM
// ---------------------------------------------------------------------------

// Reads `size` bytes from `at`.
template <class Eeprom>
void load(Eeprom& eeprom, uint16_t at, uint8_t* bytes, uint8_t size) {
  for (uint8_t i = 0; i < size; i++) {
    bytes[i] = eeprom.read((uint16_t)(at + i));
  }
}

// Writes `size` bytes at `at`, only those that differ from what the EEPROM
// holds: how many were written, 0 where it held them all. A cell takes about
// 3.3 ms to write and some 100,000 writes before it wears; a setting changed
// by hand, and results that change when a test finds something new, write a
// few cells each.
template <class Eeprom>
uint8_t store(Eeprom& eeprom, uint16_t at, const uint8_t* bytes, uint8_t size) {
  uint8_t written = 0;
  for (uint8_t i = 0; i < size; i++) {
    const uint16_t cell = (uint16_t)(at + i);
    if (eeprom.read(cell) != bytes[i]) {
      eeprom.write(cell, bytes[i]);
      written++;
    }
  }
  return written;
}

}  // namespace SettingsStore

#endif  // SETTINGS_STORE_H
