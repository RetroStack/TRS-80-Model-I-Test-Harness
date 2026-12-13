// The generated fault dictionaries (dictionaries/, FaultDictionary.h): that
// their tables hang together, and a few things about the Rev G board and
// the Expansion Interface that have to be in them, each known from the
// board models' own tests.
//
// That every fault leads back to its part is the generator's business and
// is checked there, over all of them: scripts/diagnosis/gen_dictionary.py.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "DiagnosisKit.h"
#include "FaultDictionary.h"
#include "boardsim/FaultList.h"

using FaultDictionary::Dictionary;
using FaultDictionary::Member;
using FaultDictionary::Part;

void setUp() {}
void tearDown() {}

namespace {

using DiagnosisKit::EI;
using DiagnosisKit::PAIR;
using DiagnosisKit::partIndex;
using DiagnosisKit::REV_G;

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
uint8_t shareOf(const Dictionary& dictionary, int fault, uint8_t part) {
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
// The tables hang together: each of these for all three
// ---------------------------------------------------------------------------

void every_class_fails_something_and_no_two_fail_the_same(const Dictionary& table) {
  TEST_ASSERT_GREATER_THAN_UINT16(100, table.classCount);  // 237, 135 and 318
  for (uint16_t a = 0; a < table.classCount; a++) {
    Probes::Set first;
    FaultDictionary::probesOf(table, a, first);
    if (first.empty()) {
      // Only the first, and only open inputs of CMOS parts (FaultDictionary.h).
      TEST_ASSERT_EQUAL_UINT16(0, a);
      for (uint16_t m = FaultDictionary::firstMemberOf(table, a);
           m < FaultDictionary::firstMemberOf(table, (uint16_t)(a + 1)); m++) {
        Part part;
        FaultDictionary::partAt(table, FaultDictionary::memberAt(table, m).part, part);
        char value[16];
        FaultDictionary::valueOf(table, part, value, sizeof(value));
        TEST_ASSERT_TRUE_MESSAGE(BoardSim::isCmos(value), part.ref);
      }
    }
    for (uint8_t probe = Probes::COUNT; probe < Probes::Set::BYTES * 8; probe++) {
      TEST_ASSERT_FALSE(first.has(probe));  // no probe that does not exist
    }
    for (uint16_t b = (uint16_t)(a + 1); b < table.classCount; b++) {
      Probes::Set second;
      FaultDictionary::probesOf(table, b, second);
      TEST_ASSERT_TRUE(memcmp(first.bits, second.bits, Probes::Set::BYTES) != 0);
    }
  }
}

void fails_agrees_with_the_set_of_every_class(const Dictionary& table) {
  for (uint16_t c = 0; c < table.classCount; c++) {
    Probes::Set set;
    FaultDictionary::probesOf(table, c, set);
    for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
      TEST_ASSERT_EQUAL(set.has(probe), FaultDictionary::fails(table, c, probe));
    }
  }
}

// Read in any order - backwards, jumping about, the members one class back -
// a class gives what it gives read in turn: the cursors start again where
// they have to.
void every_class_reads_the_same_in_any_order(const Dictionary& table) {
  static Probes::Set inTurn[Diagnosis::MAX_CLASSES];
  static uint16_t firsts[Diagnosis::MAX_CLASSES + 1];
  const uint16_t count = table.classCount;
  for (uint16_t c = 0; c <= count; c++) {
    if (c < count) {
      FaultDictionary::probesOf(table, c, inTurn[c]);
    }
    firsts[c] = FaultDictionary::firstMemberOf(table, c);
  }
  for (uint16_t step = 0; step < 3 * count; step++) {
    const uint16_t c = step < count       ? (uint16_t)(count - 1 - step)
                       : step < 2 * count ? (uint16_t)((step * 37u + 11u) % count)
                                          : (uint16_t)(step - 2 * count);
    Probes::Set set;
    FaultDictionary::probesOf(table, c, set);
    TEST_ASSERT_TRUE(set == inTurn[c]);
    TEST_ASSERT_EQUAL_UINT16(firsts[c + 1],
                             FaultDictionary::firstMemberOf(table, (uint16_t)(c + 1)));
    TEST_ASSERT_EQUAL_UINT16(firsts[c], FaultDictionary::firstMemberOf(table, c));
  }
}

// Each stored record is what the generator writes for the set read back,
// and passing a class over by its header lands where reading it ends.
void every_record_packs_back_to_itself(const Dictionary& table) {
  uint16_t offset = 0;
  for (uint16_t c = 0; c < table.classCount; c++) {
    Probes::Set set;
    FaultDictionary::probesOf(table, c, set);
    TEST_ASSERT_EQUAL_UINT16(offset, table.probeCursor.offset);
    uint8_t record[FaultDictionary::PROBE_HEADER + Probes::Set::BYTES];
    const uint8_t length = FaultDictionary::packProbes(set, record);
    for (uint8_t i = 0; i < length; i++) {
      TEST_ASSERT_EQUAL_HEX8(record[i], pgm_read_byte_far(table.classProbes + offset + i));
    }
    offset = (uint16_t)(offset + length);
  }
}

void every_class_has_members_and_they_are_parts(const Dictionary& table) {
  TEST_ASSERT_EQUAL_UINT16(0, FaultDictionary::firstMemberOf(table, 0));
  for (uint16_t c = 0; c < table.classCount; c++) {
    const uint16_t first = FaultDictionary::firstMemberOf(table, c);
    const uint16_t end = FaultDictionary::firstMemberOf(table, (uint16_t)(c + 1));
    TEST_ASSERT_TRUE(end > first);
    int last = -1;
    for (uint16_t m = first; m < end; m++) {
      const Member member = FaultDictionary::memberAt(table, m);
      TEST_ASSERT_TRUE(member.part < table.partCount);
      TEST_ASSERT_TRUE(member.faults > 0);
      TEST_ASSERT_TRUE((int)member.part > last);  // each part once
      last = member.part;
    }
  }
}

void a_parts_detected_faults_are_the_ones_in_the_classes(const Dictionary& table,
                                                         const uint8_t* faults) {
  uint16_t inClasses[256] = {0};
  const uint16_t members = FaultDictionary::firstMemberOf(table, table.classCount);
  for (uint16_t m = 0; m < members; m++) {
    const Member member = FaultDictionary::memberAt(table, m);
    inClasses[member.part] = (uint16_t)(inClasses[member.part] + member.faults);
  }
  for (uint8_t i = 0; i < table.partCount; i++) {
    Part part;
    FaultDictionary::partAt(table, i, part);
    TEST_ASSERT_TRUE_MESSAGE(part.detected <= faults[i], part.ref);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(part.detected, inClasses[i], part.ref);
    TEST_ASSERT_TRUE(part.board < FaultDictionary::BOARD_COUNT);
    TEST_ASSERT_TRUE(part.ref[0] != '\0' && strlen(part.ref) < FaultDictionary::REF_SIZE);
  }
}

void test_every_class_fails_something_and_no_two_fail_the_same() {
  every_class_fails_something_and_no_two_fail_the_same(REV_G);
  every_class_fails_something_and_no_two_fail_the_same(EI);
  every_class_fails_something_and_no_two_fail_the_same(PAIR);
}

void test_fails_agrees_with_the_set_of_every_class() {
  fails_agrees_with_the_set_of_every_class(REV_G);
  fails_agrees_with_the_set_of_every_class(EI);
  fails_agrees_with_the_set_of_every_class(PAIR);
}

void test_every_class_reads_the_same_in_any_order() {
  every_class_reads_the_same_in_any_order(REV_G);
  every_class_reads_the_same_in_any_order(EI);
  every_class_reads_the_same_in_any_order(PAIR);
}

void test_every_record_packs_back_to_itself() {
  every_record_packs_back_to_itself(REV_G);
  every_record_packs_back_to_itself(EI);
  every_record_packs_back_to_itself(PAIR);
}

void test_every_class_has_members_and_they_are_parts() {
  every_class_has_members_and_they_are_parts(REV_G);
  every_class_has_members_and_they_are_parts(EI);
  every_class_has_members_and_they_are_parts(PAIR);
}

void test_a_parts_detected_faults_are_the_ones_in_the_classes() {
  a_parts_detected_faults_are_the_ones_in_the_classes(REV_G, DictionaryRevG::PART_FAULTS);
  a_parts_detected_faults_are_the_ones_in_the_classes(EI, DictionaryEi::PART_FAULTS);
  a_parts_detected_faults_are_the_ones_in_the_classes(PAIR, DictionaryRevGEi::PART_FAULTS);
}

// ---------------------------------------------------------------------------
// What has to be in them
// ---------------------------------------------------------------------------

void test_a_part_and_its_value_are_found() {
  const uint8_t z19 = partIndex(REV_G, "Z19");
  Part part;
  FaultDictionary::partAt(REV_G, z19, part);
  char value[16];
  FaultDictionary::valueOf(REV_G, part, value, sizeof(value));
  TEST_ASSERT_EQUAL_STRING("4116", value);
  TEST_ASSERT_EQUAL_UINT8(DictionaryRevG::PART_FAULTS[z19], part.detected);  // a DRAM hides nothing

  // The keyboard has a Z3 of its own, a buffer; the main board's is straps.
  const uint8_t keyboardZ3 = partIndex(REV_G, "Z3", FaultDictionary::KEYBOARD);
  TEST_ASSERT_TRUE(keyboardZ3 != partIndex(REV_G, "Z3"));
  FaultDictionary::partAt(REV_G, keyboardZ3, part);
  FaultDictionary::valueOf(REV_G, part, value, sizeof(value));
  TEST_ASSERT_EQUAL_STRING("74LS368", value);
}

void test_one_dram_bit_wrong_and_nothing_else_is_that_bits_chip() {
  // Bit 3 of the first bank is Z19 (test_boardsim_faults). No other DRAM
  // can fail that probe alone.
  const uint8_t probes[] = {Probes::id(Probes::DRAM_BIT, 3), 0xFF};
  const int fault = classFailing(REV_G, probes);
  TEST_ASSERT_TRUE(fault >= 0);
  TEST_ASSERT_TRUE(shareOf(REV_G, fault, partIndex(REV_G, "Z19")) > 0);
  static const char* const others[] = {"Z13", "Z14", "Z15", "Z16", "Z17", "Z18", "Z20"};
  for (uint8_t i = 0; i < 7; i++) {
    TEST_ASSERT_EQUAL_UINT8(0, shareOf(REV_G, fault, partIndex(REV_G, others[i])));
  }
}

void test_every_bit_of_the_dram_wrong_is_what_the_chips_share_and_every_chip_alike() {
  uint8_t probes[9];
  for (uint8_t bit = 0; bit < 8; bit++) {
    probes[bit] = Probes::id(Probes::DRAM_BIT, bit);
  }
  probes[8] = 0xFF;
  const int fault = classFailing(REV_G, probes);
  TEST_ASSERT_TRUE(fault >= 0);
  TEST_ASSERT_TRUE(shareOf(REV_G, fault, partIndex(REV_G, "Z35")) > 0);  // address multiplexer
  TEST_ASSERT_TRUE(shareOf(REV_G, fault, partIndex(REV_G, "Z51")) > 0);
  // And each of the eight chips alike: an address or strobe input of any of
  // them, shorted inside, holds the line all eight share. No probe can say
  // which chip, so no chip is more suspect than another.
  static const char* const chips[] = {"Z13", "Z14", "Z15", "Z16", "Z17", "Z18", "Z19", "Z20"};
  const uint8_t share = shareOf(REV_G, fault, partIndex(REV_G, "Z19"));
  TEST_ASSERT_TRUE(share > 0);
  for (uint8_t i = 0; i < 8; i++) {
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(share, shareOf(REV_G, fault, partIndex(REV_G, chips[i])),
                                    chips[i]);
  }
}

void test_a_key_that_sticks_is_told_from_its_columns_buffer_by_the_keys() {
  // "A" is column bit 1 (KeyboardLayout). At rest a key held down and the
  // column's buffer stuck read alike. With every key pressed they do not:
  // a key held down leaves its column to the others, which register, while
  // the buffer stuck leaves the whole column dead.
  const uint8_t rest[] = {Probes::id(Probes::KEYBOARD_REST, 1), 0xFF};
  const int key = classFailing(REV_G, rest);
  TEST_ASSERT_TRUE(key >= 0);
  TEST_ASSERT_EQUAL_UINT8(1,
                          shareOf(REV_G, key, partIndex(REV_G, "SW10", FaultDictionary::KEYBOARD)));
  TEST_ASSERT_EQUAL_UINT8(0,
                          shareOf(REV_G, key, partIndex(REV_G, "Z4", FaultDictionary::KEYBOARD)));
  const uint8_t column[] = {Probes::id(Probes::KEYBOARD_REST, 1), Probes::id(Probes::KEY_COLUMN, 1),
                            0xFF};
  const int buffer = classFailing(REV_G, column);
  TEST_ASSERT_TRUE(buffer >= 0);
  TEST_ASSERT_TRUE(shareOf(REV_G, buffer, partIndex(REV_G, "Z4", FaultDictionary::KEYBOARD)) > 0);
  TEST_ASSERT_EQUAL_UINT8(
      0, shareOf(REV_G, buffer, partIndex(REV_G, "SW10", FaultDictionary::KEYBOARD)));
}

void test_what_no_probe_reaches_is_listed_with_what_else_can_show_it() {
  Part part;
  const uint8_t z80 = partIndex(REV_G, "Z40");
  FaultDictionary::partAt(REV_G, z80, part);
  TEST_ASSERT_EQUAL_UINT8(0, DictionaryRevG::PART_FAULTS[z80]);
  TEST_ASSERT_EQUAL_UINT8(FaultDictionary::SEEN_WORKING, part.evidence);
  const uint8_t characters = partIndex(REV_G, "Z29");  // character generator
  FaultDictionary::partAt(REV_G, characters, part);
  TEST_ASSERT_EQUAL_UINT8(0, DictionaryRevG::PART_FAULTS[characters]);
  TEST_ASSERT_EQUAL_UINT8(FaultDictionary::BY_EYE, part.evidence);
  // In the model, and still out of reach: the video timing.
  const uint8_t timing = partIndex(REV_G, "Z66");
  FaultDictionary::partAt(REV_G, timing, part);
  TEST_ASSERT_TRUE(DictionaryRevG::PART_FAULTS[timing] > 0);
  TEST_ASSERT_EQUAL_UINT8(0, part.detected);
  TEST_ASSERT_EQUAL_UINT8(FaultDictionary::BY_EYE, part.evidence);
  // A DRAM is reached entirely: nothing else is needed for it.
  FaultDictionary::partAt(REV_G, partIndex(REV_G, "Z19"), part);
  TEST_ASSERT_EQUAL_UINT8(FaultDictionary::NOT_REACHED, part.evidence);
}

// ---------------------------------------------------------------------------
// The Expansion Interface's table
// ---------------------------------------------------------------------------

namespace {

const uint8_t INTERFACE = FaultDictionary::EXPANSION_INTERFACE;

uint8_t eiProbe(Probes::EiProbe probe) {
  return Probes::id(Probes::EI_CHECK, probe);
}

// The parts of a class, as "Z19 Z22 ...".
void membersOf(const Dictionary& dictionary, int fault, char* out, size_t size) {
  out[0] = '\0';
  for (uint16_t m = FaultDictionary::firstMemberOf(dictionary, (uint16_t)fault);
       m < FaultDictionary::firstMemberOf(dictionary, (uint16_t)(fault + 1)); m++) {
    Part part;
    FaultDictionary::partAt(dictionary, FaultDictionary::memberAt(dictionary, m).part, part);
    if (out[0] != '\0') {
      strncat(out, " ", size - strlen(out) - 1);
    }
    strncat(out, part.ref, size - strlen(out) - 1);
  }
}

}  // namespace

void test_every_part_of_the_interface_table_is_on_the_interface() {
  for (uint8_t i = 0; i < EI.partCount; i++) {
    Part part;
    FaultDictionary::partAt(EI, i, part);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(INTERFACE, part.board, part.ref);
    // Nothing of an interface shows in a prompt or in a picture.
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(FaultDictionary::NOT_REACHED, part.evidence, part.ref);
  }
  // Its connector is the one the harness's cable is on.
  TEST_ASSERT_TRUE(BoardSim::dictionaryPart(EI, "J2", INTERFACE) >= 0);
  TEST_ASSERT_EQUAL(-1, BoardSim::dictionaryPart(EI, "J4", FaultDictionary::MAIN_BOARD));
}

// An open input of a CMOS part may read right or wrong, which the model
// cannot say (FaultList.h's apply() leaves it unsimulated): such faults fail
// no probe for sure and make class 0, the one that fails nothing. With an
// interface on the cable they are the open inputs of its three CMOS chips -
// the 4049B of its oscillator, Z19, and the two 4518s, Z23 and Z24
// (parts-coverage.md) - and no others: in its own table and in the table of
// both boards alike.
void class_0_is_the_interfaces_open_cmos_inputs(const Dictionary& table) {
  Probes::Set fails;
  FaultDictionary::probesOf(table, 0, fails);
  TEST_ASSERT_TRUE(fails.empty());
  char members[48] = "";
  for (uint16_t m = FaultDictionary::firstMemberOf(table, 0);
       m < FaultDictionary::firstMemberOf(table, 1); m++) {
    const Member member = FaultDictionary::memberAt(table, m);
    Part part;
    FaultDictionary::partAt(table, member.part, part);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(INTERFACE, part.board, part.ref);
    const size_t used = strlen(members);
    snprintf(members + used, sizeof(members) - used, "%s%s (%u)", used != 0 ? ", " : "", part.ref,
             member.faults);
  }
  TEST_ASSERT_EQUAL_STRING("Z19 (1), Z23 (6), Z24 (6)", members);
}

void test_class_0_is_the_interfaces_open_cmos_inputs() {
  class_0_is_the_interfaces_open_cmos_inputs(EI);
  class_0_is_the_interfaces_open_cmos_inputs(PAIR);
}

void test_a_clock_that_does_not_run_is_the_oscillator_the_dividers_or_the_latch() {
  // The bit never comes, here or at 37F0, INT* never asks, the count is 0.
  // No probe can say where in the chain it stops - nor whether a chip with
  // an input on one of its lines holds that line (Z25, Z34, Z49).
  const uint8_t dead[] = {eiProbe(Probes::EI_TIMER_SETS), eiProbe(Probes::EI_TIMER_MIRROR),
                          eiProbe(Probes::EI_INT_FOLLOWS), eiProbe(Probes::EI_TIMER_RATE), 0xFF};
  const int fault = classFailing(EI, dead);
  TEST_ASSERT_TRUE(fault >= 0);
  char members[64];
  membersOf(EI, fault, members, sizeof(members));
  TEST_ASSERT_EQUAL_STRING("Z19 Z22 Z23 Z24 Z25 Z26 Z34 Z49", members);
}

void test_a_clock_bit_that_never_reads_is_the_status_buffer_alone() {
  // Neither 0 nor 1, while INT* goes on asking 40 times a second.
  const uint8_t deaf[] = {eiProbe(Probes::EI_TIMER_CLEARS), eiProbe(Probes::EI_TIMER_SETS),
                          eiProbe(Probes::EI_TIMER_MIRROR), 0xFF};
  const int fault = classFailing(EI, deaf);
  TEST_ASSERT_TRUE(fault >= 0);
  char members[64];
  membersOf(EI, fault, members, sizeof(members));
  TEST_ASSERT_EQUAL_STRING("Z49", members);
}

void test_one_bit_of_an_interface_bank_wrong_is_that_bits_chip_in_that_bank() {
  // Bit 3: Z13 in the bank at 8000, Z5 in the bank at C000.
  const uint8_t lower[] = {Probes::id(Probes::DRAM_BIT, 8 + 3), 0xFF};
  const uint8_t upper[] = {Probes::id(Probes::DRAM_BIT, 16 + 3), 0xFF};
  const int inLower = classFailing(EI, lower);
  const int inUpper = classFailing(EI, upper);
  TEST_ASSERT_TRUE(inLower >= 0 && inUpper >= 0);
  TEST_ASSERT_TRUE(shareOf(EI, inLower, partIndex(EI, "Z13", INTERFACE)) > 0);
  TEST_ASSERT_EQUAL_UINT8(0, shareOf(EI, inLower, partIndex(EI, "Z5", INTERFACE)));
  TEST_ASSERT_TRUE(shareOf(EI, inUpper, partIndex(EI, "Z5", INTERFACE)) > 0);
  TEST_ASSERT_EQUAL_UINT8(0, shareOf(EI, inUpper, partIndex(EI, "Z13", INTERFACE)));
}

void test_no_fault_of_the_interface_is_known_by_a_main_boards_probe() {
  // Computed alone: the ROM, the video RAM, the keyboard and the first
  // bank of DRAM were never asked. Every probe of those, in every class.
  const Probes::Group groups[] = {Probes::ROM_DRIVEN, Probes::ROM_AREA, Probes::VIDEO_BIT,
                                  Probes::KEYBOARD_REST, Probes::DRAM_BIT};
  for (uint8_t g = 0; g < sizeof(groups) / sizeof(groups[0]); g++) {
    const uint8_t size = groups[g] == Probes::DRAM_BIT
                             ? 8  // the first bank: the main board's
                             : pgm_read_byte(&Probes::GROUP_SIZE[groups[g]]);
    for (uint8_t index = 0; index < size; index++) {
      const uint8_t probe = Probes::id(groups[g], index);
      for (uint16_t c = 0; c < EI.classCount; c++) {
        char message[48];
        snprintf(message, sizeof(message), "class %u, probe %u", (unsigned)c, (unsigned)probe);
        TEST_ASSERT_FALSE_MESSAGE(FaultDictionary::fails(EI, c, probe), message);
      }
    }
  }
}

// ---------------------------------------------------------------------------
// The table of both boards
// ---------------------------------------------------------------------------

void test_the_pairs_table_is_not_the_two_others_put_together() {
  // Fewer classes than the two have between them: a line both boards share
  // is held by parts of either, and those faults look the same.
  TEST_ASSERT_TRUE(PAIR.classCount < REV_G.classCount + EI.classCount);
  TEST_ASSERT_TRUE(PAIR.classCount > REV_G.classCount);
  // Every part of the main board's table and of the interface's is in it,
  // but for two. The interface's connector: with both boards that is the
  // main board's, wire for wire. And R50, INT*'s pull-up on the main board:
  // open, it lets INT* fall LOW, and with an interface INT* LOW is its clock
  // asking for an interrupt, which nothing judges.
  for (uint8_t i = 0; i < REV_G.partCount; i++) {
    Part part;
    FaultDictionary::partAt(REV_G, i, part);
    TEST_ASSERT_EQUAL_MESSAGE(strcmp(part.ref, "R50") != 0,
                              BoardSim::dictionaryPart(PAIR, part.ref, part.board) >= 0, part.ref);
  }
  for (uint8_t i = 0; i < EI.partCount; i++) {
    Part part;
    FaultDictionary::partAt(EI, i, part);
    TEST_ASSERT_EQUAL_MESSAGE(strcmp(part.ref, "J2") != 0,
                              BoardSim::dictionaryPart(PAIR, part.ref, part.board) >= 0, part.ref);
  }
  TEST_ASSERT_EQUAL_UINT8(REV_G.partCount + EI.partCount - 2, PAIR.partCount);
}

void test_a_dram_bit_of_the_main_board_is_still_that_bits_chip_with_an_interface() {
  // Bit 3 of the bank at 4000 is Z19 on the main board; the interface's
  // chips of bit 3 are in classes of their own banks.
  const uint8_t main[] = {Probes::id(Probes::DRAM_BIT, 3), 0xFF};
  const uint8_t lower[] = {Probes::id(Probes::DRAM_BIT, 8 + 3), 0xFF};
  const int ofMain = classFailing(PAIR, main);
  const int ofLower = classFailing(PAIR, lower);
  TEST_ASSERT_TRUE(ofMain >= 0 && ofLower >= 0);
  TEST_ASSERT_TRUE(shareOf(PAIR, ofMain, partIndex(PAIR, "Z19")) > 0);
  TEST_ASSERT_EQUAL_UINT8(0, shareOf(PAIR, ofMain, partIndex(PAIR, "Z13", INTERFACE)));
  TEST_ASSERT_TRUE(shareOf(PAIR, ofLower, partIndex(PAIR, "Z13", INTERFACE)) > 0);
  TEST_ASSERT_EQUAL_UINT8(0, shareOf(PAIR, ofLower, partIndex(PAIR, "Z19")));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_every_class_fails_something_and_no_two_fail_the_same);
  RUN_TEST(test_fails_agrees_with_the_set_of_every_class);
  RUN_TEST(test_every_class_reads_the_same_in_any_order);
  RUN_TEST(test_every_record_packs_back_to_itself);
  RUN_TEST(test_every_class_has_members_and_they_are_parts);
  RUN_TEST(test_a_parts_detected_faults_are_the_ones_in_the_classes);
  RUN_TEST(test_a_part_and_its_value_are_found);
  RUN_TEST(test_one_dram_bit_wrong_and_nothing_else_is_that_bits_chip);
  RUN_TEST(test_every_bit_of_the_dram_wrong_is_what_the_chips_share_and_every_chip_alike);
  RUN_TEST(test_a_key_that_sticks_is_told_from_its_columns_buffer_by_the_keys);
  RUN_TEST(test_what_no_probe_reaches_is_listed_with_what_else_can_show_it);
  RUN_TEST(test_every_part_of_the_interface_table_is_on_the_interface);
  RUN_TEST(test_class_0_is_the_interfaces_open_cmos_inputs);
  RUN_TEST(test_a_clock_that_does_not_run_is_the_oscillator_the_dividers_or_the_latch);
  RUN_TEST(test_a_clock_bit_that_never_reads_is_the_status_buffer_alone);
  RUN_TEST(test_one_bit_of_an_interface_bank_wrong_is_that_bits_chip_in_that_bank);
  RUN_TEST(test_no_fault_of_the_interface_is_known_by_a_main_boards_probe);
  RUN_TEST(test_the_pairs_table_is_not_the_two_others_put_together);
  RUN_TEST(test_a_dram_bit_of_the_main_board_is_still_that_bits_chip_with_an_interface);
  return UNITY_END();
}
