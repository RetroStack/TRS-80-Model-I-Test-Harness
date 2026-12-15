// A part's reference, "Z19", read as its letters and its number by the four
// that read one: the board map's link (MapLink.h), the board map
// (BoardMap.h), the ledger's runs of parts (LedgerText.h) and the swap's
// nearest partner (SwapCheck.h). Over every part of the three fault tables,
// each reads the letters and the number the table stores for it
// (FaultDictionary.h, PackedPart). Then PartRef.h, which the four share, on
// references no table holds.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "BoardMap.h"
#include "FaultDictionary.h"
#include "LedgerText.h"
#include "MapLink.h"
#include "PartRef.h"
#include "SwapCheck.h"
#include "dictionaries/DictionaryEi.h"
#include "dictionaries/DictionaryRevG.h"
#include "dictionaries/DictionaryRevGEi.h"

void setUp() {}
void tearDown() {}

namespace {

static_assert(FaultDictionary::PREFIX_J == 0 && FaultDictionary::PREFIX_Q == 1 &&
                  FaultDictionary::PREFIX_R == 2 && FaultDictionary::PREFIX_SW == 3 &&
                  FaultDictionary::PREFIX_Y == 4 && FaultDictionary::PREFIX_Z == 5,
              "LETTERS below is in the order of the prefixes");
const char* const LETTERS[] = {"J", "Q", "R", "SW", "Y", "Z"};

// What a table stores for a part: its letters and its number, apart.
struct Stored {
  const char* letters;
  uint16_t number;
};

Stored storedAt(const FaultDictionary::Dictionary& dictionary, uint8_t index) {
  uint8_t packed[sizeof(FaultDictionary::PackedPart)];
  memcpy_PF(packed, dictionary.parts + (uint32_t)index * sizeof(packed), sizeof(packed));
  const Stored stored = {LETTERS[packed[0] & 7], packed[1]};
  return stored;
}

// PartRef::split's answer for `ref`, with letters "?" and number 999 where it
// is false: what it leaves of them then is not part of its answer.
struct Split {
  bool read;
  char letters[PartRef::LETTERS_SIZE];
  uint16_t number;
};

Split splitOf(const char* ref) {
  Split split = {false, {0}, 999};
  split.read = PartRef::split(ref, split.letters, split.number);
  if (!split.read) {
    strcpy(split.letters, "?");
  }
  return split;
}

void assertRead(const char* ref, const char* letters, uint16_t number) {
  const Split split = splitOf(ref);
  TEST_ASSERT_TRUE_MESSAGE(split.read, ref);
  TEST_ASSERT_EQUAL_STRING_MESSAGE(letters, split.letters, ref);
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(number, split.number, ref);
}

void assertNotRead(const char* ref) {
  const Split split = splitOf(ref);
  TEST_ASSERT_FALSE_MESSAGE(split.read, ref);
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(999, split.number, ref);  // left as it was
}

// The link names a run of parts by the letters and numbers it reads: the
// reference and the one after it are one run, "Z19-20", only where both are
// read as stored.
void assertLinkReads(const char* ref, const Stored& stored, const char* where) {
  char next[8];
  snprintf(next, sizeof(next), "%s%u", stored.letters, (unsigned)(stored.number + 1));
  char link[80];
  MapLink::Builder builder(link, sizeof(link));
  builder.begin(MapLink::MAIN_BOARD);
  builder.part(ref);
  builder.part(next);
  builder.states();
  TEST_ASSERT_TRUE_MESSAGE(builder.end(), where);
  char run[24];
  snprintf(run, sizeof(run), "&p=%s%u-%u&s=", stored.letters, (unsigned)stored.number,
           (unsigned)(stored.number + 1));
  TEST_ASSERT_NOT_NULL_MESSAGE(strstr(link, run), where);
}

// The board map's place for the reference, read back through the runs of
// its board: the letters of the run it is in, and the run's first number
// and the place in the run.
void assertMapReads(uint8_t board, const char* ref, const Stored& stored, const char* where) {
  const BoardMap::Layout layout = BoardMap::layoutOf(BoardMap::boardOf(board));
  const int16_t index = BoardMap::find(layout, ref);
  TEST_ASSERT_TRUE_MESSAGE(index >= 0, where);
  uint16_t first = 0;
  for (uint8_t r = 0; r < layout.runCount; r++) {
    BoardMaps::Run run;
    memcpy_P(&run, &layout.runs[r], sizeof(run));
    if (index < first + run.count) {
      TEST_ASSERT_EQUAL_STRING_MESSAGE(stored.letters, run.prefix, where);
      TEST_ASSERT_EQUAL_UINT16_MESSAGE(stored.number, run.first + (index - first), where);
      return;
    }
    first = (uint16_t)(first + run.count);
  }
  TEST_FAIL_MESSAGE(where);
}

void assertRunsRead(const char* ref, const Stored& stored, const char* where) {
  char letters[FaultDictionary::REF_SIZE];
  uint16_t number = 0;
  TEST_ASSERT_TRUE_MESSAGE(LedgerText::Runs::split(ref, letters, number), where);
  TEST_ASSERT_EQUAL_STRING_MESSAGE(stored.letters, letters, where);
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(stored.number, number, where);
}

void assertEveryPartRead(const FaultDictionary::Dictionary& dictionary, const char* name) {
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    FaultDictionary::Part part;
    FaultDictionary::partAt(dictionary, i, part);
    const Stored stored = storedAt(dictionary, i);
    char where[48];
    snprintf(where, sizeof(where), "%s: %s", name, part.ref);
    assertLinkReads(part.ref, stored, where);
    assertMapReads(part.board, part.ref, stored, where);
    assertRunsRead(part.ref, stored, where);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(stored.number, SwapCheck::numberOf(part.ref), where);
  }
}

}  // namespace

void test_the_four_read_every_part_of_rev_g_as_stored() {
  assertEveryPartRead(DictionaryRevG::dictionary(), "Rev G");
}

void test_the_four_read_every_part_of_rev_g_with_the_interface_as_stored() {
  assertEveryPartRead(DictionaryRevGEi::dictionary(), "Rev G + EI");
}

void test_the_four_read_every_part_of_the_interface_alone_as_stored() {
  assertEveryPartRead(DictionaryEi::dictionary(), "EI alone");
}

void test_a_reference_is_capitals_then_a_number() {
  assertRead("Z19", "Z", 19);
  assertRead("SW65", "SW", 65);
  assertRead("ABC1", "ABC", 1);  // as many capitals as MapLink's format takes
  assertRead("Z0", "Z", 0);
  assertRead("Z65535", "Z", 65535);
}

void test_anything_else_is_not_read() {
  assertNotRead("");
  assertNotRead("Z");        // no number
  assertNotRead("19");       // no letters
  assertNotRead("ABCD1");    // more than three capitals
  assertNotRead("Z01");      // a leading zero
  assertNotRead("Z1A");      // something after the number
  assertNotRead("Z1-2");     // a run is not a reference
  assertNotRead("z1");       // not a capital
  assertNotRead("Z65536");   // more than 16 bits
  assertNotRead("Z65540");   // the last digit past it
  assertNotRead("Z123456");  // and far more
}

// The ledger's runs keep a reference without a number whole, as one word of
// its own (LedgerText.h).
void test_a_reference_without_a_number_is_a_word_of_its_own() {
  FaultDictionary::Part parts[3] = {{"Z1", 0, FaultDictionary::MAIN_BOARD, 0, 1},
                                    {"KB", 0, FaultDictionary::MAIN_BOARD, 0, 1},
                                    {"Z2", 0, FaultDictionary::MAIN_BOARD, 0, 1}};
  LedgerText::Runs runs;
  char word[LedgerText::WORD_SIZE];
  TEST_ASSERT_FALSE(runs.add(parts[0], word, sizeof(word)));
  TEST_ASSERT_TRUE(runs.add(parts[1], word, sizeof(word)));
  TEST_ASSERT_EQUAL_STRING("Z1", word);
  TEST_ASSERT_TRUE(runs.add(parts[2], word, sizeof(word)));
  TEST_ASSERT_EQUAL_STRING("KB", word);
  TEST_ASSERT_TRUE(runs.end(word, sizeof(word)));
  TEST_ASSERT_EQUAL_STRING("Z2", word);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_four_read_every_part_of_rev_g_as_stored);
  RUN_TEST(test_the_four_read_every_part_of_rev_g_with_the_interface_as_stored);
  RUN_TEST(test_the_four_read_every_part_of_the_interface_alone_as_stored);
  RUN_TEST(test_a_reference_is_capitals_then_a_number);
  RUN_TEST(test_anything_else_is_not_read);
  RUN_TEST(test_a_reference_without_a_number_is_a_word_of_its_own);
  return UNITY_END();
}
