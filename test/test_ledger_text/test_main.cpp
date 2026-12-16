// LedgerText.h: the names of failures and the lists of parts.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include <string>

#include "LedgerText.h"
#include "PinMap.h"

using FaultDictionary::Part;

void setUp() {}
void tearDown() {}

namespace {

std::string failureOf(uint8_t probe) {
  char text[LedgerText::FAILURE_SIZE];
  LedgerText::failure(probe, text, sizeof(text));
  return text;
}

Part part(const char* ref, uint8_t board = FaultDictionary::MAIN_BOARD) {
  Part made = {{0}, 0, board, 0, 1};
  strcpy(made.ref, ref);
  return made;
}

// The words a list of parts comes out as, with spaces between them.
std::string wordsOf(const Part* parts, uint8_t count) {
  std::string all;
  char word[LedgerText::WORD_SIZE];
  LedgerText::Runs runs;
  for (uint8_t i = 0; i < count; i++) {
    if (runs.add(parts[i], word, sizeof(word))) {
      all += std::string(word) + " ";
    }
  }
  if (runs.end(word, sizeof(word))) {
    all += word;
  }
  return all;
}

}  // namespace

void test_every_probe_has_a_name_that_fits() {
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    char text[64];
    LedgerText::failure(probe, text, sizeof(text));
    TEST_ASSERT_TRUE_MESSAGE(strlen(text) > 0, "a probe without a name");
    TEST_ASSERT_TRUE_MESSAGE(strlen(text) < LedgerText::FAILURE_SIZE, text);
    // And no two the same.
    for (uint8_t other = 0; other < probe; other++) {
      TEST_ASSERT_TRUE_MESSAGE(failureOf(other) != text, text);
    }
  }
}

void test_the_expansion_interface_probes_say_what_the_clock_did() {
  TEST_ASSERT_EQUAL_STRING(
      "EI clock bit stays 1",
      failureOf(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_CLEARS)).c_str());
  TEST_ASSERT_EQUAL_STRING("EI clock bit stays 0",
                           failureOf(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_SETS)).c_str());
  TEST_ASSERT_EQUAL_STRING(
      "EI clock not at 37F0",
      failureOf(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_MIRROR)).c_str());
  TEST_ASSERT_EQUAL_STRING("EI clock bit not kept",
                           failureOf(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_KEPT)).c_str());
  TEST_ASSERT_EQUAL_STRING(
      "EI decode incomplete",
      failureOf(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_DECODED)).c_str());
  TEST_ASSERT_EQUAL_STRING("INT* not pulled LOW",
                           failureOf(Probes::id(Probes::EI_CHECK, Probes::EI_INT_FOLLOWS)).c_str());
  TEST_ASSERT_EQUAL_STRING(
      "INT* not let go", failureOf(Probes::id(Probes::EI_CHECK, Probes::EI_INT_RELEASED)).c_str());
  TEST_ASSERT_EQUAL_STRING("EI clock not 40 Hz",
                           failureOf(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_RATE)).c_str());
  TEST_ASSERT_EQUAL_STRING(
      "EI A11 A14 A15 decode",
      failureOf(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_HIGH_LINES)).c_str());
  // The groups around it keep their own.
  TEST_ASSERT_EQUAL_STRING("3000-37DF answers", failureOf(Probes::id(Probes::GAP_3000)).c_str());
  TEST_ASSERT_EQUAL_STRING("3400-37DF answers", failureOf(Probes::id(Probes::GAP_3400)).c_str());
}

void test_failures_are_said_as_what_is_wrong() {
  TEST_ASSERT_EQUAL_STRING("D3 held LOW", failureOf(Probes::id(Probes::DATA_NOT_LOW, 3)).c_str());
  TEST_ASSERT_EQUAL_STRING("D7 held HIGH", failureOf(Probes::id(Probes::DATA_NOT_HIGH, 7)).c_str());
  TEST_ASSERT_EQUAL_STRING("A15 held LOW",
                           failureOf(Probes::id(Probes::ADDRESS_NOT_LOW, 15)).c_str());
  TEST_ASSERT_EQUAL_STRING("RAS* held HIGH",
                           failureOf(Probes::id(Probes::CONTROL_NOT_HIGH, 0)).c_str());
  TEST_ASSERT_EQUAL_STRING("OUT* held LOW",
                           failureOf(Probes::id(Probes::CONTROL_NOT_LOW, 6)).c_str());
  TEST_ASSERT_EQUAL_STRING("TEST* LOW at rest",
                           failureOf(Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_LOW)).c_str());
  // The longest of them fills its 21 characters.
  TEST_ASSERT_EQUAL_STRING(
      "TEST* does not go LOW",
      failureOf(Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_HIGH)).c_str());
  TEST_ASSERT_EQUAL_STRING("WAIT* held LOW",
                           failureOf(Probes::id(Probes::OTHER_LINE, Probes::WAIT_NOT_LOW)).c_str());
  TEST_ASSERT_EQUAL_STRING("INT* held LOW",
                           failureOf(Probes::id(Probes::OTHER_LINE, Probes::INT_NOT_LOW)).c_str());
  TEST_ASSERT_EQUAL_STRING(
      "SYS_RES* held LOW",
      failureOf(Probes::id(Probes::OTHER_LINE, Probes::SYS_RES_NOT_LOW)).c_str());
  TEST_ASSERT_EQUAL_STRING(
      "INT_ACK* held LOW",
      failureOf(Probes::id(Probes::OTHER_LINE, Probes::INT_ACK_NOT_LOW)).c_str());
  TEST_ASSERT_EQUAL_STRING("ROM B wrong", failureOf(Probes::id(Probes::ROM_AREA, 1)).c_str());
  TEST_ASSERT_EQUAL_STRING("VRAM bit 6", failureOf(Probes::id(Probes::VIDEO_BIT, 6)).c_str());
  TEST_ASSERT_EQUAL_STRING("DRAM 4000 bit 3", failureOf(Probes::id(Probes::DRAM_BIT, 3)).c_str());
  TEST_ASSERT_EQUAL_STRING("DRAM C000 bit 7", failureOf(Probes::id(Probes::DRAM_BIT, 23)).c_str());
  TEST_ASSERT_EQUAL_STRING("key down, bit 1",
                           failureOf(Probes::id(Probes::KEYBOARD_REST, 1)).c_str());
  TEST_ASSERT_EQUAL_STRING("3000-37DF answers", failureOf(Probes::id(Probes::GAP_3000)).c_str());
}

// EI Writes' probes: the controller's by what failed, the drives and the
// printer's loopback bits by number.
void test_the_write_checks_say_what_did_not_answer() {
  const char* const expected[Probes::EI_FLOPPY_COUNT] = {
      "FDC status wrong",      "FDC bits 0-3 lost",    "FDC bits 4-7 lost",  "FDC registers mixed",
      "drive 0 no READY",      "drive 1 no READY",     "drive 2 no READY",   "drive 3 no READY",
      "motor timer too short", "motor timer stays on", "write reaches 37E0", "printer D0 not back",
      "printer D1 not back",   "printer D2 not back",  "printer D3 not back"};
  for (uint8_t probe = 0; probe < Probes::EI_FLOPPY_COUNT; probe++) {
    TEST_ASSERT_EQUAL_STRING(expected[probe],
                             failureOf(Probes::id(Probes::EI_FLOPPY, probe)).c_str());
  }
}

void test_a_dead_keyboard_line_is_named_by_its_number() {
  TEST_ASSERT_EQUAL_STRING("key row 0 dead", failureOf(Probes::id(Probes::KEY_ROW, 0)).c_str());
  TEST_ASSERT_EQUAL_STRING("key column 7 dead",
                           failureOf(Probes::id(Probes::KEY_COLUMN, 7)).c_str());
}

// The ledger names a line as the bus check and the simulated bench do
// (sim/PinMap.h, which test_sim_rules holds to the board models): the first
// word of each control line's text is a line the bench knows.
void test_lines_are_named_as_everywhere_else() {
  for (uint8_t line = 0; line < 7; line++) {
    const std::string text = failureOf(Probes::id(Probes::CONTROL_NOT_HIGH, line));
    const std::string name = text.substr(0, text.find(' '));
    TEST_ASSERT_NOT_NULL_MESSAGE(SimBench::busLine(name.c_str()), name.c_str());
  }
  for (uint8_t line = 0; line < Probes::OTHER_LINE_COUNT; line++) {
    const std::string text = failureOf(Probes::id(Probes::OTHER_LINE, line));
    const std::string name = text.substr(0, text.find(' '));
    TEST_ASSERT_NOT_NULL_MESSAGE(SimBench::busLine(name.c_str()), name.c_str());
  }
}

void test_a_name_is_cut_to_its_buffer_and_ended() {
  char text[8];
  memset(text, 'x', sizeof(text));
  LedgerText::failure(Probes::id(Probes::DRAM_BIT, 3), text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("DRAM 40", text);
}

void test_several_failures_are_the_first_and_a_count() {
  Probes::Set set;
  set.clear();
  char text[32];
  LedgerText::failures(set, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("", text);
  set.add(Probes::id(Probes::DRAM_BIT, 3));
  LedgerText::failures(set, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("DRAM 4000 bit 3", text);
  set.add(Probes::id(Probes::DATA_NOT_LOW, 3));
  set.add(Probes::id(Probes::VIDEO_BIT, 3));
  LedgerText::failures(set, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("D3 held LOW +2", text);
}

void test_parts_in_a_row_are_one_word() {
  const Part parts[] = {part("Z13"), part("Z14"), part("Z15"),
                        part("Z17"), part("Z19"), part("Z20")};
  TEST_ASSERT_EQUAL_STRING("Z13-15 Z17 Z19-20", wordsOf(parts, 6).c_str());
}

void test_a_run_does_not_cross_letters_or_boards() {
  const Part parts[] = {part("J4"),
                        part("Q1"),
                        part("Q2"),
                        part("Z3"),
                        part("SW1", FaultDictionary::KEYBOARD),
                        part("SW2", FaultDictionary::KEYBOARD),
                        part("Z3", FaultDictionary::KEYBOARD),
                        part("Z4", FaultDictionary::KEYBOARD),
                        part("Z5", FaultDictionary::EXPANSION_INTERFACE)};
  TEST_ASSERT_EQUAL_STRING("J4 Q1-2 Z3 kb.SW1-2 kb.Z3-4 ei.Z5", wordsOf(parts, 9).c_str());
}

void test_one_part_and_no_part() {
  const Part one[] = {part("Z40")};
  TEST_ASSERT_EQUAL_STRING("Z40", wordsOf(one, 1).c_str());
  TEST_ASSERT_EQUAL_STRING("", wordsOf(one, 0).c_str());
}

void test_the_longest_word_fits() {
  const Part parts[] = {part("SW100", FaultDictionary::KEYBOARD),
                        part("SW101", FaultDictionary::KEYBOARD)};
  TEST_ASSERT_EQUAL_STRING("kb.SW100-101", wordsOf(parts, 2).c_str());
}

void test_a_part_is_named_with_its_board() {
  char name[12];
  LedgerText::partName(part("Z19"), name, sizeof(name));
  TEST_ASSERT_EQUAL_STRING("Z19", name);
  LedgerText::partName(part("Z4", FaultDictionary::KEYBOARD), name, sizeof(name));
  TEST_ASSERT_EQUAL_STRING("kb.Z4", name);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_every_probe_has_a_name_that_fits);
  RUN_TEST(test_the_expansion_interface_probes_say_what_the_clock_did);
  RUN_TEST(test_failures_are_said_as_what_is_wrong);
  RUN_TEST(test_the_write_checks_say_what_did_not_answer);
  RUN_TEST(test_a_dead_keyboard_line_is_named_by_its_number);
  RUN_TEST(test_lines_are_named_as_everywhere_else);
  RUN_TEST(test_a_name_is_cut_to_its_buffer_and_ended);
  RUN_TEST(test_several_failures_are_the_first_and_a_count);
  RUN_TEST(test_parts_in_a_row_are_one_word);
  RUN_TEST(test_a_run_does_not_cross_letters_or_boards);
  RUN_TEST(test_one_part_and_no_part);
  RUN_TEST(test_the_longest_word_fits);
  RUN_TEST(test_a_part_is_named_with_its_board);
  return UNITY_END();
}
