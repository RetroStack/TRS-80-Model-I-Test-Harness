// The lines the last Bus Check found following each other, as the parts
// ledger keeps them (BridgedLines.h): the count, the first two pairs by their
// lines, and the text Diagnosis's log and the report write.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include <string>

#include "BridgedLines.h"

using namespace BridgedLines;

void setUp() {}
void tearDown() {}

namespace {

// A check's result as Crosstalk::run() leaves it, each pair added as it is
// found: lower line first, a pair found again from its other side once.
Crosstalk::Result found() {
  Crosstalk::Result result;
  result.count = 0;
  result.more = false;
  result.leftOut = 0;
  result.idleLow.data = 0;
  result.idleLow.address = 0;
  result.idleLow.control = 0;
  return result;
}

std::string textOf(const Record& record) {
  char out[TEXT_SIZE];
  TextBuilder text(out, sizeof(out));
  describe(record, text);
  return std::string(out);
}

}  // namespace

// A line by its number in Crosstalk.h, as Bus Check, the log and the screen
// name it.
void test_every_line_is_named_as_bus_check_names_it() {
  char name[LineList::MAX_NAME_LENGTH + 1];
  TEST_ASSERT_EQUAL_UINT8(2, Crosstalk::lineName(Crosstalk::DATA_FIRST + 3, name));
  TEST_ASSERT_EQUAL_STRING("D3", name);
  Crosstalk::lineName(Crosstalk::ADDRESS_FIRST, name);
  TEST_ASSERT_EQUAL_STRING("A0", name);
  Crosstalk::lineName(Crosstalk::ADDRESS_FIRST + 15, name);
  TEST_ASSERT_EQUAL_STRING("A15", name);
  Crosstalk::lineName(Crosstalk::WR, name);
  TEST_ASSERT_EQUAL_STRING("WR*", name);
  TEST_ASSERT_EQUAL_UINT8(8, Crosstalk::lineName(Crosstalk::INT_ACK, name));
  TEST_ASSERT_EQUAL_STRING("INT_ACK*", name);
  Crosstalk::lineName(Crosstalk::WAIT, name);
  TEST_ASSERT_EQUAL_STRING("WAIT*", name);
}

// Before any crosstalk check, and after one that could not run: nothing to
// say, and the report says which. A check that found nothing says none.
void test_no_check_is_not_run_and_a_check_that_found_nothing_is_none() {
  const Record none = notRun();
  TEST_ASSERT_EQUAL_UINT8(NOT_RUN, none.count);
  TEST_ASSERT_EQUAL_UINT8(0, pairs(none));
  TEST_ASSERT_EQUAL_STRING("not run", textOf(none).c_str());

  const Record clean = of(found());
  TEST_ASSERT_EQUAL_UINT8(0, clean.count);
  TEST_ASSERT_EQUAL_UINT8(0, pairs(clean));
  TEST_ASSERT_FALSE(clean.more);
  TEST_ASSERT_EQUAL_STRING("none", textOf(clean).c_str());
}

// One bridge is one pair, by its two lines: the evidence line's bridges=1 and
// "Ledger: bridged D3 D4".
void test_one_bridge_is_named_by_its_two_lines() {
  Crosstalk::Result result = found();
  Crosstalk::addPair(result, Crosstalk::DATA_FIRST + 4, Crosstalk::DATA_FIRST + 3);
  Crosstalk::addPair(result, Crosstalk::DATA_FIRST + 3, Crosstalk::DATA_FIRST + 4);
  const Record record = of(result);
  TEST_ASSERT_EQUAL_UINT8(1, pairs(record));
  TEST_ASSERT_EQUAL_UINT8(Crosstalk::DATA_FIRST + 3, record.first[0].a);
  TEST_ASSERT_EQUAL_UINT8(Crosstalk::DATA_FIRST + 4, record.first[0].b);
  TEST_ASSERT_EQUAL_STRING("D3 D4", textOf(record).c_str());
}

// The first two pairs the check found are kept by their lines, in its order;
// the others are counted, not named: six bytes of RAM, not eighteen.
void test_the_first_two_pairs_are_kept_and_the_others_counted() {
  Crosstalk::Result result = found();
  Crosstalk::addPair(result, Crosstalk::DATA_FIRST + 3, Crosstalk::DATA_FIRST + 4);
  Crosstalk::addPair(result, Crosstalk::ADDRESS_FIRST + 5, Crosstalk::WR);
  Crosstalk::addPair(result, Crosstalk::ADDRESS_FIRST, Crosstalk::ADDRESS_FIRST + 1);
  const Record record = of(result);
  TEST_ASSERT_EQUAL_UINT8(3, pairs(record));
  TEST_ASSERT_EQUAL_UINT8(Crosstalk::ADDRESS_FIRST + 5, record.first[1].a);
  TEST_ASSERT_EQUAL_UINT8(Crosstalk::WR, record.first[1].b);
  TEST_ASSERT_EQUAL_STRING("D3 D4, A5 WR* +1", textOf(record).c_str());
  TEST_ASSERT_EQUAL_UINT8(6, sizeof(Record));

  Crosstalk::Result two = found();
  Crosstalk::addPair(two, Crosstalk::DATA_FIRST, Crosstalk::DATA_FIRST + 1);
  Crosstalk::addPair(two, Crosstalk::RD, Crosstalk::IN);
  TEST_ASSERT_EQUAL_STRING("D0 D1, RD* IN*", textOf(of(two)).c_str());
}

// A check that found more pairs than it lists says so: the count is of the
// pairs it lists, and "or more" stands for the rest.
void test_more_pairs_than_the_check_lists_are_said_to_be_more() {
  Crosstalk::Result result = found();
  for (uint8_t line = 0; line <= Crosstalk::MAX_PAIRS; line++) {
    Crosstalk::addPair(result, Crosstalk::ADDRESS_FIRST,
                       (uint8_t)(Crosstalk::ADDRESS_FIRST + 1 + line));
  }
  TEST_ASSERT_TRUE(result.more);
  const Record record = of(result);
  TEST_ASSERT_EQUAL_UINT8(Crosstalk::MAX_PAIRS, pairs(record));
  TEST_ASSERT_TRUE(record.more);
  TEST_ASSERT_EQUAL_STRING("A0 A1, A0 A2 +6 or more", textOf(record).c_str());
}

// The longest text - two pairs of the longest names, and more than the check
// lists - fits TEXT_SIZE whole, its end included: nothing is cut.
void test_the_longest_text_fits_whole() {
  Crosstalk::Result result = found();
  Crosstalk::addPair(result, Crosstalk::SYS_RES, Crosstalk::INT_ACK);
  Crosstalk::addPair(result, Crosstalk::SYS_RES, Crosstalk::INT_ACK);  // once
  Crosstalk::addPair(result, Crosstalk::INT_ACK, Crosstalk::WAIT);
  for (uint8_t line = 0; result.count < Crosstalk::MAX_PAIRS; line++) {
    Crosstalk::addPair(result, Crosstalk::DATA_FIRST, (uint8_t)(Crosstalk::DATA_FIRST + 1 + line));
  }
  Crosstalk::addPair(result, Crosstalk::ADDRESS_FIRST, Crosstalk::ADDRESS_FIRST + 1);
  const std::string text = textOf(of(result));
  TEST_ASSERT_EQUAL_STRING("SYS_RES* INT_ACK*, INT_ACK* WAIT* +6 or more", text.c_str());
  // The bound holds two pairs of eight-character names, which no check can
  // find: 2 x 17, ", ", " +6 or more" and the end.
  TEST_ASSERT_EQUAL_UINT8(2 * 17 + 2 + 11 + 1, TEXT_SIZE);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_every_line_is_named_as_bus_check_names_it);
  RUN_TEST(test_no_check_is_not_run_and_a_check_that_found_nothing_is_none);
  RUN_TEST(test_one_bridge_is_named_by_its_two_lines);
  RUN_TEST(test_the_first_two_pairs_are_kept_and_the_others_counted);
  RUN_TEST(test_more_pairs_than_the_check_lists_are_said_to_be_more);
  RUN_TEST(test_the_longest_text_fits_whole);
  return UNITY_END();
}
