// What the harness keeps in EEPROM (M1TestHarness/SettingsStore.h).
//
// A block is used only when it is the one the firmware wrote: anything else
// - another magic, another version, a wrong crc8, a value the firmware does
// not know, results of other fault tables - is invalid, each for its own
// reason, which the log and the Welcome page give. A blank EEPROM is not
// invalid: nothing was ever stored, and the harness starts as it always did.
// And a block is written only where its bytes differ: the wear of the
// EEPROM rests on that.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include <fstream>
#include <sstream>
#include <string>

#include "SettingsStore.h"

using SettingsStore::Settings;
using SettingsStore::Status;

void setUp() {}
void tearDown() {}

namespace {

// The Mega's 4 KB as an erased part has them, counting what is written.
struct FakeEeprom {
  uint8_t cells[SettingsStore::EEPROM_SIZE];
  unsigned writes;

  FakeEeprom() : writes(0) {
    memset(cells, 0xFF, sizeof(cells));
  }
  uint8_t read(uint16_t at) {
    TEST_ASSERT_TRUE_MESSAGE(at < SettingsStore::EEPROM_SIZE, "read inside the EEPROM");
    return cells[at];
  }
  void write(uint16_t at, uint8_t value) {
    TEST_ASSERT_TRUE_MESSAGE(at < SettingsStore::EEPROM_SIZE, "written inside the EEPROM");
    cells[at] = value;
    writes++;
  }
};

typedef uint8_t SettingsBlock[SettingsStore::SETTINGS_SIZE];

Settings settingsOf(BoardRevision board, uint8_t dramKB, TestMod testMod) {
  Settings settings;
  settings.board = board;
  settings.dramKB = dramKB;
  settings.testMod = testMod;
  return settings;
}

// A block whose byte `at` is `value`, sealed again: its crc8 is right, so
// what is found is the byte, not the crc.
void resealedWith(SettingsBlock& block, uint8_t at, uint8_t value) {
  block[at] = value;
  block[SettingsStore::SETTINGS_CRC] =
      SettingsStore::crc8(block, (uint8_t)(SettingsStore::SETTINGS_SIZE - 1));
}

int statusOf(const SettingsBlock& block) {
  Settings settings = settingsOf(BoardRevision::UNKNOWN, 0, TestMod::UNKNOWN);
  return (int)SettingsStore::decode(block, settings);
}

// A results block as C145 makes them: the header, then what the tests found.
const uint8_t RESULTS_SIZE = 40;
const uint8_t RESULTS_VERSION = 1;
const uint32_t HASH = 0x12345678UL;

void resultsBlock(uint8_t (&block)[RESULTS_SIZE], uint32_t hash = HASH) {
  for (uint8_t i = SettingsStore::RESULTS_HEADER; i < RESULTS_SIZE - 1; i++) {
    block[i] = (uint8_t)(i * 7);
  }
  SettingsStore::sealResults(block, RESULTS_VERSION, hash, RESULTS_SIZE);
}

int resultsStatusOf(const uint8_t (&block)[RESULTS_SIZE]) {
  return (int)SettingsStore::checkResults(block, RESULTS_VERSION, HASH, RESULTS_SIZE);
}

}  // namespace

// The check value of CRC-8 with the polynomial 0x07, as avr-libc computes it:
// the store's sum is the documented one, not one of its own.
void test_the_crc_is_crc8_with_the_polynomial_07() {
  const uint8_t digits[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  TEST_ASSERT_EQUAL_HEX8(0xF4, SettingsStore::crc8(digits, sizeof(digits)));
  TEST_ASSERT_EQUAL_HEX8(0x00, SettingsStore::crc8(digits, 0));
}

// Every setting the harness can have comes back as it was stored.
void test_every_setting_comes_back_as_it_was_stored() {
  const uint8_t sizes[] = {0, 4, 8, 16, 32, 48};
  for (uint8_t board = 0; board < BOARD_REVISION_COUNT; board++) {
    for (uint8_t s = 0; s < sizeof(sizes); s++) {
      for (uint8_t mod = 0; mod < TEST_MOD_COUNT; mod++) {
        SettingsBlock block;
        SettingsStore::encode(settingsOf((BoardRevision)board, sizes[s], (TestMod)mod), block);
        Settings back = settingsOf(BoardRevision::UNKNOWN, 0, TestMod::UNKNOWN);
        TEST_ASSERT_EQUAL_INT((int)Status::VALID, (int)SettingsStore::decode(block, back));
        TEST_ASSERT_EQUAL_UINT8(board, (uint8_t)back.board);
        TEST_ASSERT_EQUAL_UINT8(sizes[s], back.dramKB);
        TEST_ASSERT_EQUAL_UINT8(mod, (uint8_t)back.testMod);
      }
    }
  }
}

// The TESTMod row (MainMenu): RIGHT and SELECT go Unknown, No, Yes and round
// again; LEFT goes back from Yes to No to Unknown and stays there. From
// Unknown no press but one forward from No says the fix is there.
void test_testmod_steps_forward_round_and_back_as_far_as_unknown() {
  TEST_ASSERT_EQUAL_UINT8((uint8_t)TestMod::NO, (uint8_t)stepTestMod(TestMod::UNKNOWN, false));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)TestMod::YES, (uint8_t)stepTestMod(TestMod::NO, false));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)TestMod::UNKNOWN, (uint8_t)stepTestMod(TestMod::YES, false));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)TestMod::NO, (uint8_t)stepTestMod(TestMod::YES, true));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)TestMod::UNKNOWN, (uint8_t)stepTestMod(TestMod::NO, true));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)TestMod::UNKNOWN, (uint8_t)stepTestMod(TestMod::UNKNOWN, true));
}

// The block as the design lays it out: the magic 'M','1', the version, the
// three settings, the lower-case flag's byte kept blank, the crc8 last.
void test_the_settings_block_is_laid_out_as_the_design_says() {
  SettingsBlock block;
  SettingsStore::encode(settingsOf(BoardRevision::REV_G, 48, TestMod::YES), block);
  TEST_ASSERT_EQUAL_UINT8('M', block[0]);
  TEST_ASSERT_EQUAL_UINT8('1', block[1]);
  TEST_ASSERT_EQUAL_UINT8(SettingsStore::SETTINGS_VERSION, block[2]);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)BoardRevision::REV_G, block[SettingsStore::SETTINGS_BOARD]);
  TEST_ASSERT_EQUAL_UINT8(48, block[SettingsStore::SETTINGS_DRAM]);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)TestMod::YES, block[SettingsStore::SETTINGS_TEST_MOD]);
  TEST_ASSERT_EQUAL_HEX8(0xFF, block[SettingsStore::SETTINGS_LOWER_CASE]);
  TEST_ASSERT_EQUAL_HEX8(SettingsStore::crc8(block, SettingsStore::SETTINGS_SIZE - 1),
                         block[SettingsStore::SETTINGS_SIZE - 1]);
  TEST_ASSERT_EQUAL_UINT8(8, SettingsStore::SETTINGS_SIZE);
}

// A size taken from detection that the DRAM menu does not step through is
// not kept: detection finds it again. A standard one, or none, is.
void test_a_size_that_is_not_standard_is_kept_as_none() {
  SettingsBlock block;
  SettingsStore::encode(settingsOf(BoardRevision::REV_G, 20, TestMod::NO), block);
  Settings back = settingsOf(BoardRevision::UNKNOWN, 7, TestMod::UNKNOWN);
  TEST_ASSERT_EQUAL_INT((int)Status::VALID, (int)SettingsStore::decode(block, back));
  TEST_ASSERT_EQUAL_UINT8(0, back.dramKB);
  TEST_ASSERT_TRUE(SettingsStore::keepsDramKB(0));
  TEST_ASSERT_TRUE(SettingsStore::keepsDramKB(16));
  TEST_ASSERT_FALSE(SettingsStore::keepsDramKB(12));
}

// An EEPROM that was never written reads FF everywhere: nothing is stored,
// which is not a fault - the harness starts as it always has.
void test_a_blank_eeprom_is_absent_not_invalid() {
  FakeEeprom eeprom;
  SettingsBlock block;
  SettingsStore::load(eeprom, SettingsStore::SETTINGS_AT, block, sizeof(block));
  TEST_ASSERT_EQUAL_INT((int)Status::ABSENT, statusOf(block));
  uint8_t results[RESULTS_SIZE];
  SettingsStore::load(eeprom, SettingsStore::RESULTS_AT, results, sizeof(results));
  TEST_ASSERT_EQUAL_INT((int)Status::ABSENT, resultsStatusOf(results));
}

// A block whose first byte was set to FF is erased, whatever follows: the one
// byte that forgets it.
void test_a_block_erased_by_its_first_byte_is_absent() {
  SettingsBlock block;
  SettingsStore::encode(settingsOf(BoardRevision::REV_A, 16, TestMod::YES), block);
  block[0] = SettingsStore::BLANK;
  TEST_ASSERT_EQUAL_INT((int)Status::ABSENT, statusOf(block));
  uint8_t results[RESULTS_SIZE];
  resultsBlock(results);
  results[0] = SettingsStore::BLANK;
  TEST_ASSERT_EQUAL_INT((int)Status::ABSENT, resultsStatusOf(results));
}

// Not this harness's block, or not the block it was looked for as: the magic.
void test_another_magic_is_invalid() {
  SettingsBlock block;
  SettingsStore::encode(settingsOf(BoardRevision::REV_G, 16, TestMod::NO), block);
  resealedWith(block, 0, 'X');
  TEST_ASSERT_EQUAL_INT((int)Status::MAGIC, statusOf(block));
  resealedWith(block, 0, 0x00);
  TEST_ASSERT_EQUAL_INT((int)Status::MAGIC, statusOf(block));
  // The results' block where the settings are looked for, and the other way.
  SettingsStore::encode(settingsOf(BoardRevision::REV_G, 16, TestMod::NO), block);
  resealedWith(block, 1, SettingsStore::RESULTS_KIND);
  TEST_ASSERT_EQUAL_INT((int)Status::MAGIC, statusOf(block));
  uint8_t results[RESULTS_SIZE];
  resultsBlock(results);
  results[1] = SettingsStore::SETTINGS_KIND;
  results[RESULTS_SIZE - 1] = SettingsStore::crc8(results, RESULTS_SIZE - 1);
  TEST_ASSERT_EQUAL_INT((int)Status::MAGIC, resultsStatusOf(results));
}

// A block of a firmware with another layout: its version.
void test_another_version_is_invalid() {
  SettingsBlock block;
  SettingsStore::encode(settingsOf(BoardRevision::REV_G, 16, TestMod::NO), block);
  resealedWith(block, 2, SettingsStore::SETTINGS_VERSION + 1);
  TEST_ASSERT_EQUAL_INT((int)Status::VERSION, statusOf(block));
  uint8_t results[RESULTS_SIZE];
  resultsBlock(results);
  TEST_ASSERT_EQUAL_INT(
      (int)Status::VERSION,
      (int)SettingsStore::checkResults(results, RESULTS_VERSION + 1, HASH, RESULTS_SIZE));
}

// One bit of any byte that is not what was written - the crc8's own
// included - makes the block invalid by its crc.
void test_any_bit_that_changed_is_found_by_the_crc() {
  SettingsBlock good;
  SettingsStore::encode(settingsOf(BoardRevision::REV_G, 32, TestMod::YES), good);
  for (uint8_t at = 3; at < SettingsStore::SETTINGS_SIZE; at++) {
    for (uint8_t bit = 0; bit < 8; bit++) {
      SettingsBlock block;
      memcpy(block, good, sizeof(block));
      block[at] = (uint8_t)(block[at] ^ (1 << bit));
      TEST_ASSERT_EQUAL_INT_MESSAGE((int)Status::CRC, statusOf(block), "a settings byte");
    }
  }
  uint8_t results[RESULTS_SIZE];
  for (uint8_t at = 3; at < RESULTS_SIZE; at++) {
    resultsBlock(results);
    results[at] = (uint8_t)(results[at] ^ 0x10);
    TEST_ASSERT_EQUAL_INT_MESSAGE((int)Status::CRC, resultsStatusOf(results), "a results byte");
  }
}

// A value this firmware does not know, in a block that is otherwise right:
// a board revision past the list, a DRAM size the menu does not step
// through, a TESTMod answer past Yes. Nothing of it is used.
void test_a_value_the_firmware_does_not_know_is_invalid() {
  SettingsBlock block;
  const uint8_t wrong[][2] = {{SettingsStore::SETTINGS_BOARD, BOARD_REVISION_COUNT},
                              {SettingsStore::SETTINGS_BOARD, 0xFE},
                              {SettingsStore::SETTINGS_DRAM, 12},
                              {SettingsStore::SETTINGS_DRAM, 20},
                              {SettingsStore::SETTINGS_DRAM, 64},
                              {SettingsStore::SETTINGS_DRAM, 0xFF},
                              {SettingsStore::SETTINGS_TEST_MOD, TEST_MOD_COUNT},
                              {SettingsStore::SETTINGS_TEST_MOD, 0xFF}};
  for (uint8_t i = 0; i < sizeof(wrong) / sizeof(wrong[0]); i++) {
    SettingsStore::encode(settingsOf(BoardRevision::REV_G, 16, TestMod::NO), block);
    resealedWith(block, wrong[i][0], wrong[i][1]);
    Settings settings = settingsOf(BoardRevision::REV_D, 8, TestMod::YES);
    TEST_ASSERT_EQUAL_INT_MESSAGE((int)Status::FIELD, (int)SettingsStore::decode(block, settings),
                                  "a value out of range");
    // And what the caller had stays.
    TEST_ASSERT_TRUE(settings.board == BoardRevision::REV_D && settings.dramKB == 8 &&
                     settings.testMod == TestMod::YES);
  }
  // The lower-case flag's byte is kept, not read: whatever it holds.
  SettingsStore::encode(settingsOf(BoardRevision::REV_G, 16, TestMod::NO), block);
  resealedWith(block, SettingsStore::SETTINGS_LOWER_CASE, 0x01);
  TEST_ASSERT_EQUAL_INT((int)Status::VALID, statusOf(block));
}

// What the tests found comes back as it was stored, for the tables it was
// found with; with other tables it is invalid by their hash, though every
// byte is as written.
void test_results_come_back_only_for_the_tables_they_were_found_with() {
  uint8_t results[RESULTS_SIZE];
  resultsBlock(results);
  TEST_ASSERT_EQUAL_INT((int)Status::VALID, resultsStatusOf(results));
  TEST_ASSERT_EQUAL_UINT8('M', results[0]);
  TEST_ASSERT_EQUAL_UINT8('E', results[1]);
  for (uint8_t i = SettingsStore::RESULTS_HEADER; i < RESULTS_SIZE - 1; i++) {
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(i * 7), results[i]);
  }
  // Each byte of the hash on its own.
  for (uint8_t i = 0; i < 4; i++) {
    resultsBlock(results, HASH ^ (0xFFUL << (8 * i)));
    TEST_ASSERT_EQUAL_INT_MESSAGE((int)Status::LAYOUT, resultsStatusOf(results), "another hash");
  }
}

// Stored into a blank EEPROM every byte is written; stored again unchanged,
// none; a setting changed, only the bytes that changed - its own and the
// crc8. What store() says is what the EEPROM was given.
void test_only_the_bytes_that_differ_are_written() {
  FakeEeprom eeprom;
  SettingsBlock block;
  SettingsStore::encode(settingsOf(BoardRevision::REV_G, 16, TestMod::UNKNOWN), block);
  // The lower-case flag's byte is FF, as a blank cell: not written. Seven
  // writes, and store() counts what it wrote.
  TEST_ASSERT_EQUAL_UINT8(
      SettingsStore::SETTINGS_SIZE - 1,
      SettingsStore::store(eeprom, SettingsStore::SETTINGS_AT, block, sizeof(block)));
  TEST_ASSERT_EQUAL_UINT(SettingsStore::SETTINGS_SIZE - 1, eeprom.writes);

  eeprom.writes = 0;
  TEST_ASSERT_EQUAL_UINT8(
      0, SettingsStore::store(eeprom, SettingsStore::SETTINGS_AT, block, sizeof(block)));
  TEST_ASSERT_EQUAL_UINT(0, eeprom.writes);

  SettingsBlock changed;
  SettingsStore::encode(settingsOf(BoardRevision::REV_G, 16, TestMod::YES), changed);
  uint8_t differ = 0;
  for (uint8_t i = 0; i < sizeof(block); i++) {
    differ = (uint8_t)(differ + (block[i] != changed[i] ? 1 : 0));
  }
  TEST_ASSERT_TRUE(differ >= 1 && differ <= 2);
  eeprom.writes = 0;
  TEST_ASSERT_EQUAL_UINT8(
      differ, SettingsStore::store(eeprom, SettingsStore::SETTINGS_AT, changed, sizeof(changed)));
  TEST_ASSERT_EQUAL_UINT(differ, eeprom.writes);
  SettingsBlock back;
  SettingsStore::load(eeprom, SettingsStore::SETTINGS_AT, back, sizeof(back));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(changed, back, sizeof(back));
  // Nothing outside the block.
  for (uint16_t at = SettingsStore::SETTINGS_SIZE; at < SettingsStore::EEPROM_SIZE; at++) {
    TEST_ASSERT_EQUAL_HEX8(0xFF, eeprom.cells[at]);
  }
}

// The blocks do not overlap, and all of them are in the 4 KB.
void test_the_blocks_lie_apart_in_the_eeprom() {
  TEST_ASSERT_TRUE(SettingsStore::SETTINGS_AT + SettingsStore::SETTINGS_SIZE <=
                   SettingsStore::RUN_AT);
  TEST_ASSERT_EQUAL_HEX16(0x0040, SettingsStore::RUN_AT);
  TEST_ASSERT_TRUE(SettingsStore::RUN_AT < SettingsStore::RESULTS_AT);
  TEST_ASSERT_TRUE(SettingsStore::RESULTS_AT + 255 <= SettingsStore::EEPROM_SIZE);
}

// The tables' hash is the one every generated table carries: results found
// with them are kept for them, and a regeneration of the tables makes this
// fail until the hash is the new tables'.
void test_the_tables_hash_is_the_generated_tables() {
  const std::string source = __FILE__;
  const size_t at = source.rfind("test/test_settings_store/");
  const std::string root = at == std::string::npos ? "" : source.substr(0, at);
  const char* const tables[] = {"DictionaryRevG.h", "DictionaryRevGEi.h", "DictionaryEi.h",
                                "DictionaryRevDE.h", "DictionaryValues.h"};
  char expected[9];
  snprintf(expected, sizeof(expected), "%08lx", (unsigned long)SettingsStore::TABLES_HASH);
  for (const char* table : tables) {
    std::ifstream file(root + "M1TestHarness/dictionaries/" + table);
    TEST_ASSERT_TRUE_MESSAGE(file.good(), table);
    std::stringstream text;
    text << file.rdbuf();
    const std::string marker = "// Sources: sha256 ";
    const size_t found = text.str().find(marker);
    TEST_ASSERT_TRUE_MESSAGE(found != std::string::npos, table);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(expected, text.str().substr(found + marker.size(), 8).c_str(),
                                     table);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_crc_is_crc8_with_the_polynomial_07);
  RUN_TEST(test_every_setting_comes_back_as_it_was_stored);
  RUN_TEST(test_testmod_steps_forward_round_and_back_as_far_as_unknown);
  RUN_TEST(test_the_settings_block_is_laid_out_as_the_design_says);
  RUN_TEST(test_a_size_that_is_not_standard_is_kept_as_none);
  RUN_TEST(test_a_blank_eeprom_is_absent_not_invalid);
  RUN_TEST(test_a_block_erased_by_its_first_byte_is_absent);
  RUN_TEST(test_another_magic_is_invalid);
  RUN_TEST(test_another_version_is_invalid);
  RUN_TEST(test_any_bit_that_changed_is_found_by_the_crc);
  RUN_TEST(test_a_value_the_firmware_does_not_know_is_invalid);
  RUN_TEST(test_results_come_back_only_for_the_tables_they_were_found_with);
  RUN_TEST(test_only_the_bytes_that_differ_are_written);
  RUN_TEST(test_the_blocks_lie_apart_in_the_eeprom);
  RUN_TEST(test_the_tables_hash_is_the_generated_tables);
  return UNITY_END();
}
