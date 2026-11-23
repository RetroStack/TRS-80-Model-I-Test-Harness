// The generated fault dictionary (dictionaries/, FaultDictionary.h): that
// its tables hang together, and a few things about the Rev G board that
// have to be in them, each known from the board model's own tests.
//
// That every fault leads back to its part is the generator's business and
// is checked there, over all of them: scripts/diagnosis/gen_dictionary.py.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "FaultDictionary.h"
#include "dictionaries/DictionaryRevG.h"

using FaultDictionary::Dictionary;
using FaultDictionary::Member;
using FaultDictionary::Part;

void setUp() {}
void tearDown() {}

namespace {

const Dictionary REV_G = DictionaryRevG::dictionary();

int partNamed(const Dictionary& dictionary, const char* ref, uint8_t board) {
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    Part part;
    FaultDictionary::partAt(dictionary, i, part);
    if (part.board == board && strcmp(part.ref, ref) == 0) {
      return i;
    }
  }
  return -1;
}

// The class that fails exactly these probes (ended by 0xFF), or -1.
int classFailing(const Dictionary& dictionary, const uint8_t* probes) {
  Probes::Set wanted;
  wanted.clear();
  for (; *probes != 0xFF; probes++) {
    wanted.add(*probes);
  }
  for (uint16_t c = 0; c < dictionary.classCount; c++) {
    Probes::Set fails;
    FaultDictionary::probesOf(dictionary, c, fails);
    if (memcmp(fails.bits, wanted.bits, Probes::Set::BYTES) == 0) {
      return c;
    }
  }
  return -1;
}

// How many faults of a part are in a class.
uint8_t shareOf(const Dictionary& dictionary, int fault, int part) {
  for (uint16_t m = FaultDictionary::firstMemberOf(dictionary, (uint16_t)fault);
       m < FaultDictionary::firstMemberOf(dictionary, (uint16_t)(fault + 1)); m++) {
    const Member member = FaultDictionary::memberAt(dictionary, m);
    if (member.part == part) {
      return member.faults;
    }
  }
  return 0;
}

}  // namespace

// ---------------------------------------------------------------------------
// The tables hang together
// ---------------------------------------------------------------------------

void test_every_class_fails_something_and_no_two_fail_the_same() {
  TEST_ASSERT_GREATER_THAN_UINT16(100, REV_G.classCount);
  for (uint16_t a = 0; a < REV_G.classCount; a++) {
    Probes::Set first;
    FaultDictionary::probesOf(REV_G, a, first);
    TEST_ASSERT_FALSE(first.empty());
    for (uint8_t probe = Probes::COUNT; probe < Probes::Set::BYTES * 8; probe++) {
      TEST_ASSERT_FALSE(first.has(probe));  // no probe that does not exist
    }
    for (uint16_t b = (uint16_t)(a + 1); b < REV_G.classCount; b++) {
      Probes::Set second;
      FaultDictionary::probesOf(REV_G, b, second);
      TEST_ASSERT_TRUE(memcmp(first.bits, second.bits, Probes::Set::BYTES) != 0);
    }
  }
}

void test_fails_agrees_with_the_set_of_a_class() {
  for (uint16_t c = 0; c < REV_G.classCount; c += 7) {
    Probes::Set set;
    FaultDictionary::probesOf(REV_G, c, set);
    for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
      TEST_ASSERT_EQUAL(set.has(probe), FaultDictionary::fails(REV_G, c, probe));
    }
  }
}

void test_every_class_has_members_and_they_are_parts() {
  TEST_ASSERT_EQUAL_UINT16(0, FaultDictionary::firstMemberOf(REV_G, 0));
  for (uint16_t c = 0; c < REV_G.classCount; c++) {
    const uint16_t first = FaultDictionary::firstMemberOf(REV_G, c);
    const uint16_t end = FaultDictionary::firstMemberOf(REV_G, (uint16_t)(c + 1));
    TEST_ASSERT_TRUE(end > first);
    int last = -1;
    for (uint16_t m = first; m < end; m++) {
      const Member member = FaultDictionary::memberAt(REV_G, m);
      TEST_ASSERT_TRUE(member.part < REV_G.partCount);
      TEST_ASSERT_TRUE(member.faults > 0);
      TEST_ASSERT_TRUE((int)member.part > last);  // each part once
      last = member.part;
    }
  }
}

void test_a_parts_detected_faults_are_the_ones_in_the_classes() {
  uint16_t inClasses[256] = {0};
  const uint16_t members = FaultDictionary::firstMemberOf(REV_G, REV_G.classCount);
  for (uint16_t m = 0; m < members; m++) {
    const Member member = FaultDictionary::memberAt(REV_G, m);
    inClasses[member.part] = (uint16_t)(inClasses[member.part] + member.faults);
  }
  for (uint8_t i = 0; i < REV_G.partCount; i++) {
    Part part;
    FaultDictionary::partAt(REV_G, i, part);
    TEST_ASSERT_TRUE_MESSAGE(part.detected <= part.faults, part.ref);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(part.detected, inClasses[i], part.ref);
    TEST_ASSERT_TRUE(part.board < FaultDictionary::BOARD_COUNT);
    TEST_ASSERT_TRUE(part.ref[0] != '\0' && strlen(part.ref) < FaultDictionary::REF_SIZE);
  }
}

// ---------------------------------------------------------------------------
// What has to be in them
// ---------------------------------------------------------------------------

void test_a_part_and_its_value_are_found() {
  const int z19 = partNamed(REV_G, "Z19", FaultDictionary::MAIN_BOARD);
  TEST_ASSERT_TRUE(z19 >= 0);
  Part part;
  FaultDictionary::partAt(REV_G, (uint8_t)z19, part);
  char value[16];
  FaultDictionary::valueOf(REV_G, part, value, sizeof(value));
  TEST_ASSERT_EQUAL_STRING("4116", value);
  TEST_ASSERT_EQUAL_UINT8(part.faults, part.detected);  // a DRAM hides nothing

  // The keyboard has a Z3 of its own, a buffer; the main board's is straps.
  const int keyboardZ3 = partNamed(REV_G, "Z3", FaultDictionary::KEYBOARD);
  TEST_ASSERT_TRUE(keyboardZ3 >= 0 && keyboardZ3 != partNamed(REV_G, "Z3", 0));
  FaultDictionary::partAt(REV_G, (uint8_t)keyboardZ3, part);
  FaultDictionary::valueOf(REV_G, part, value, sizeof(value));
  TEST_ASSERT_EQUAL_STRING("74LS368", value);
}

void test_one_dram_bit_wrong_and_nothing_else_is_that_bits_chip() {
  // Bit 3 of the first bank is Z19 (test_boardsim_faults). No other DRAM
  // can fail that probe alone.
  const uint8_t probes[] = {Probes::id(Probes::DRAM_BIT, 3), 0xFF};
  const int fault = classFailing(REV_G, probes);
  TEST_ASSERT_TRUE(fault >= 0);
  TEST_ASSERT_TRUE(shareOf(REV_G, fault, partNamed(REV_G, "Z19", 0)) > 0);
  static const char* const others[] = {"Z13", "Z14", "Z15", "Z16", "Z17", "Z18", "Z20"};
  for (uint8_t i = 0; i < 7; i++) {
    TEST_ASSERT_EQUAL_UINT8(0, shareOf(REV_G, fault, partNamed(REV_G, others[i], 0)));
  }
}

void test_every_bit_of_the_dram_wrong_is_what_the_chips_share_not_a_chip() {
  uint8_t probes[9];
  for (uint8_t bit = 0; bit < 8; bit++) {
    probes[bit] = Probes::id(Probes::DRAM_BIT, bit);
  }
  probes[8] = 0xFF;
  const int fault = classFailing(REV_G, probes);
  TEST_ASSERT_TRUE(fault >= 0);
  TEST_ASSERT_TRUE(shareOf(REV_G, fault, partNamed(REV_G, "Z35", 0)) > 0);  // address multiplexer
  TEST_ASSERT_TRUE(shareOf(REV_G, fault, partNamed(REV_G, "Z51", 0)) > 0);
  TEST_ASSERT_EQUAL_UINT8(0, shareOf(REV_G, fault, partNamed(REV_G, "Z19", 0)));
}

void test_a_key_that_sticks_is_in_its_columns_class_with_the_buffer() {
  // "A" is column bit 1 (KeyboardLayout); the column's buffer cannot be
  // told from a key held down by the keyboard at rest alone.
  const uint8_t probes[] = {Probes::id(Probes::KEYBOARD_REST, 1), 0xFF};
  const int fault = classFailing(REV_G, probes);
  TEST_ASSERT_TRUE(fault >= 0);
  TEST_ASSERT_EQUAL_UINT8(1, shareOf(REV_G, fault, partNamed(REV_G, "SW10", 1)));
  TEST_ASSERT_TRUE(shareOf(REV_G, fault, partNamed(REV_G, "Z4", FaultDictionary::KEYBOARD)) > 0);
}

void test_what_no_probe_reaches_is_listed_with_what_else_can_show_it() {
  Part part;
  FaultDictionary::partAt(REV_G, (uint8_t)partNamed(REV_G, "Z40", 0), part);  // the Z80
  TEST_ASSERT_EQUAL_UINT8(0, part.faults);
  TEST_ASSERT_EQUAL_UINT8(FaultDictionary::SEEN_WORKING, part.evidence);
  FaultDictionary::partAt(REV_G, (uint8_t)partNamed(REV_G, "Z29", 0), part);  // character generator
  TEST_ASSERT_EQUAL_UINT8(0, part.faults);
  TEST_ASSERT_EQUAL_UINT8(FaultDictionary::BY_EYE, part.evidence);
  // In the model, and still out of reach: the video timing.
  FaultDictionary::partAt(REV_G, (uint8_t)partNamed(REV_G, "Z66", 0), part);
  TEST_ASSERT_TRUE(part.faults > 0);
  TEST_ASSERT_EQUAL_UINT8(0, part.detected);
  TEST_ASSERT_EQUAL_UINT8(FaultDictionary::BY_EYE, part.evidence);
  // A DRAM is reached entirely: nothing else is needed for it.
  FaultDictionary::partAt(REV_G, (uint8_t)partNamed(REV_G, "Z19", 0), part);
  TEST_ASSERT_EQUAL_UINT8(FaultDictionary::NOT_REACHED, part.evidence);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_every_class_fails_something_and_no_two_fail_the_same);
  RUN_TEST(test_fails_agrees_with_the_set_of_a_class);
  RUN_TEST(test_every_class_has_members_and_they_are_parts);
  RUN_TEST(test_a_parts_detected_faults_are_the_ones_in_the_classes);
  RUN_TEST(test_a_part_and_its_value_are_found);
  RUN_TEST(test_one_dram_bit_wrong_and_nothing_else_is_that_bits_chip);
  RUN_TEST(test_every_bit_of_the_dram_wrong_is_what_the_chips_share_not_a_chip);
  RUN_TEST(test_a_key_that_sticks_is_in_its_columns_class_with_the_buffer);
  RUN_TEST(test_what_no_probe_reaches_is_listed_with_what_else_can_show_it);
  return UNITY_END();
}
