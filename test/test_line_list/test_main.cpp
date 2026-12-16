// The names of the bus lines, and the text of a list of stuck ones
// (M1TestHarness/LineList.h).
//
// The bus diagnostic used to print the prefix once and then bare numbers:
// address lines 1 and 2 stuck read "A1 2", the same as line 12. Each line now
// carries its name, and a long list is cut between names so that the
// console's own wrapping never splits one.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "LineList.h"

void setUp() {}
void tearDown() {}

namespace {

// The whole list in one piece.
const char* whole(LineList::Namer namer, uint16_t mask, uint8_t width) {
  static char text[128];
  const uint8_t next = LineList::format(namer, mask, width, 0, 120, text);
  TEST_ASSERT_EQUAL_UINT8(width, next);
  return text;
}

uint8_t controlName(uint8_t index, char* out) {
  static const char* const NAMES[] = {"RAS*", "MUX",      "CAS*",     "RD*",  "WR*",   "IN*",
                                      "OUT*", "SYS_RES*", "INT_ACK*", "INT*", "TEST*", "WAIT*"};
  strcpy(out, NAMES[index]);
  return (uint8_t)strlen(out);
}

}  // namespace

void test_lines_1_and_2_do_not_read_like_line_12() {
  TEST_ASSERT_EQUAL_STRING("A1, A2", whole(LineList::addressLineName, 0x0006, 16));
  TEST_ASSERT_EQUAL_STRING("A12", whole(LineList::addressLineName, 0x1000, 16));
}

void test_data_lines() {
  TEST_ASSERT_EQUAL_STRING("D0, D3, D5", whole(LineList::dataLineName, 0x29, 8));
  TEST_ASSERT_EQUAL_STRING("D7", whole(LineList::dataLineName, 0x80, 8));
  TEST_ASSERT_EQUAL_STRING("D0, D1, D2, D3, D4, D5, D6, D7",
                           whole(LineList::dataLineName, 0xFF, 8));
}

void test_an_empty_mask_is_an_empty_list() {
  TEST_ASSERT_EQUAL_STRING("", whole(LineList::dataLineName, 0x00, 8));
}

void test_bits_above_the_width_are_ignored() {
  TEST_ASSERT_EQUAL_STRING("D7", whole(LineList::dataLineName, 0xFF80, 8));
}

void test_named_lines() {
  TEST_ASSERT_EQUAL_STRING("RAS*, CAS*, WAIT*", whole(controlName, 0x0805, 12));
  TEST_ASSERT_EQUAL_STRING("INT_ACK*", whole(controlName, 0x0100, 12));
  TEST_ASSERT_TRUE(strlen("INT_ACK*") <= LineList::MAX_NAME_LENGTH);
}

void test_a_long_list_is_cut_between_names() {
  // All sixteen address lines on a 34-character piece, then 49-character ones.
  char text[64];
  uint8_t next = LineList::format(LineList::addressLineName, 0xFFFF, 16, 0, 34, text);
  // "A8," would make 35 characters, so the piece ends after A7.
  TEST_ASSERT_EQUAL_STRING("A0, A1, A2, A3, A4, A5, A6, A7,", text);
  TEST_ASSERT_EQUAL_UINT8(8, next);
  next = LineList::format(LineList::addressLineName, 0xFFFF, 16, next, 49, text);
  TEST_ASSERT_EQUAL_STRING("A8, A9, A10, A11, A12, A13, A14, A15", text);
  TEST_ASSERT_EQUAL_UINT8(16, next);
}

void test_every_piece_fits_and_no_name_is_split_for_any_mask_and_width() {
  // A sample of the 65,536 address masks, cut at three piece widths.
  const uint8_t widths[] = {17, 26, 49};
  for (uint8_t w = 0; w < 3; w++) {
    for (uint32_t mask = 0; mask <= 0xFFFF; mask += 37) {
      char text[64];
      char joined[160] = "";
      uint8_t from = 0;
      uint8_t pieces = 0;
      char message[32];
      snprintf(message, sizeof(message), "width %u mask %04X", widths[w], (unsigned)mask);
      while (from < 16) {
        from =
            LineList::format(LineList::addressLineName, (uint16_t)mask, 16, from, widths[w], text);
        TEST_ASSERT_TRUE_MESSAGE(strlen(text) <= widths[w], message);
        if (strlen(text) > 0) {
          // A piece starts with a name and ends with a digit or a comma.
          TEST_ASSERT_EQUAL_CHAR_MESSAGE('A', text[0], message);
          if (pieces > 0) {
            strcat(joined, " ");
          }
          strcat(joined, text);
          pieces++;
        }
      }
      // Joined with spaces, the pieces are exactly the uncut list.
      TEST_ASSERT_EQUAL_STRING_MESSAGE(whole(LineList::addressLineName, (uint16_t)mask, 16), joined,
                                       message);
    }
  }
}

// Each control line by the name the firmware gives it everywhere, in
// ControlLine's order, from the one list in flash.
void test_every_control_line_has_its_name() {
  const struct {
    ControlLine line;
    const char* name;
  } LINES[] = {
      {ControlLine::RAS, "RAS*"},         {ControlLine::MUX, "MUX"},
      {ControlLine::CAS, "CAS*"},         {ControlLine::RD, "RD*"},
      {ControlLine::WR, "WR*"},           {ControlLine::IN, "IN*"},
      {ControlLine::OUT, "OUT*"},         {ControlLine::SYS_RES, "SYS_RES*"},
      {ControlLine::INT_ACK, "INT_ACK*"}, {ControlLine::INT, "INT*"},
      {ControlLine::TEST, "TEST*"},       {ControlLine::WAIT, "WAIT*"},
  };
  TEST_ASSERT_EQUAL_UINT8(ControlLines::COUNT, sizeof(LINES) / sizeof(LINES[0]));
  for (const auto& expected : LINES) {
    char out[LineList::MAX_NAME_LENGTH + 1];
    memset(out, 'x', sizeof(out));
    const uint8_t length = LineList::controlLineName((uint8_t)expected.line, out);
    TEST_ASSERT_EQUAL_STRING(expected.name, out);
    TEST_ASSERT_EQUAL_UINT8(strlen(expected.name), length);
    TEST_ASSERT_EQUAL_STRING(expected.name,
                             FlashList::nth(LineList::controlLineNames(), (uint8_t)expected.line));
  }
}

void test_a_name_longer_than_the_piece_is_still_written() {
  char text[16];
  const uint8_t next = LineList::format(controlName, 0x0180, 12, 0, 4, text);
  TEST_ASSERT_EQUAL_STRING("SYS_RES*,", text);  // does not fit 4, but progress is made
  TEST_ASSERT_EQUAL_UINT8(8, next);
}

// Bus Check's verdict names the one line that is stuck, at its level ("D3 is
// stuck LOW"): the lowest line stuck HIGH of a bus, or else its lowest stuck
// LOW, by the name every other text gives it.
void test_the_finding_of_one_stuck_line_names_it_and_its_level() {
  char name[LineList::MAX_NAME_LENGTH + 1];
  TEST_ASSERT_FALSE(LineList::nameFirstStuck(LineList::dataLineName, 0x00, 0x08, name));
  TEST_ASSERT_EQUAL_STRING("D3", name);
  TEST_ASSERT_TRUE(LineList::nameFirstStuck(LineList::addressLineName, 0x1000, 0x0000, name));
  TEST_ASSERT_EQUAL_STRING("A12", name);
  TEST_ASSERT_TRUE(LineList::nameFirstStuck(LineList::addressLineName, 0x8000, 0x0000, name));
  TEST_ASSERT_EQUAL_STRING("A15", name);
  TEST_ASSERT_FALSE(LineList::nameFirstStuck(LineList::controlLineName, 0,
                                             (uint16_t)(1U << (uint8_t)ControlLine::WR), name));
  TEST_ASSERT_EQUAL_STRING("WR*", name);
  TEST_ASSERT_TRUE(LineList::nameFirstStuck(
      LineList::controlLineName, (uint16_t)(1U << (uint8_t)ControlLine::INT_ACK), 0, name));
  TEST_ASSERT_EQUAL_STRING("INT_ACK*", name);
  // Several, which the verdict does not name one by one: HIGH comes first.
  TEST_ASSERT_TRUE(LineList::nameFirstStuck(LineList::dataLineName, 0x40, 0x01, name));
  TEST_ASSERT_EQUAL_STRING("D6", name);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_finding_of_one_stuck_line_names_it_and_its_level);
  RUN_TEST(test_lines_1_and_2_do_not_read_like_line_12);
  RUN_TEST(test_data_lines);
  RUN_TEST(test_an_empty_mask_is_an_empty_list);
  RUN_TEST(test_bits_above_the_width_are_ignored);
  RUN_TEST(test_named_lines);
  RUN_TEST(test_a_long_list_is_cut_between_names);
  RUN_TEST(test_every_piece_fits_and_no_name_is_split_for_any_mask_and_width);
  RUN_TEST(test_a_name_longer_than_the_piece_is_still_written);
  RUN_TEST(test_every_control_line_has_its_name);
  return UNITY_END();
}
