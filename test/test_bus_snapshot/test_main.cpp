// The bus as one line of the log: what the oscilloscope writes when SELECT
// asks for a snapshot.
//
// The word it reads is Model1.getStateData(): from bit 63 down A15-A0, D7-D0,
// seven bus-control lines, a bit that is not used, and five system lines.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "BusSnapshot.h"

void setUp() {}
void tearDown() {}

namespace {

// Every trace HIGH, the unused bit included.
const uint64_t ALL_HIGH = 0xFFFFFFFFF8000000ULL;

// The state with trace `trace` LOW and every other trace HIGH.
uint64_t withLow(uint8_t trace) {
  return ALL_HIGH & ~(1ULL << (63 - trace));
}

// Names for the test: "c24", "c25", ... by trace.
uint8_t traceName(uint8_t trace, char* out) {
  out[0] = 'c';
  out[1] = (char)('0' + trace / 10);
  out[2] = (char)('0' + trace % 10);
  out[3] = '\0';
  return 3;
}

}  // namespace

void test_address_and_data_are_the_top_three_bytes() {
  const uint64_t state = 0x3C0041FFF8000000ULL;
  TEST_ASSERT_EQUAL_HEX16(0x3C00, BusSnapshot::address(state));
  TEST_ASSERT_EQUAL_HEX8(0x41, BusSnapshot::data(state));
  TEST_ASSERT_EQUAL_HEX16(0xFFFF, BusSnapshot::address(ALL_HIGH));
  TEST_ASSERT_EQUAL_HEX16(0x0000, BusSnapshot::address(0x0000FFFFFFFFFFFFULL));
  TEST_ASSERT_EQUAL_HEX8(0x00, BusSnapshot::data(0xFFFF00FFFFFFFFFFULL));
}

void test_a_trace_is_its_bit_counted_from_the_top() {
  TEST_ASSERT_TRUE(BusSnapshot::level(0x8000000000000000ULL, 0));  // A15
  TEST_ASSERT_FALSE(BusSnapshot::level(0x8000000000000000ULL, 1));
  TEST_ASSERT_TRUE(BusSnapshot::level(1ULL << (63 - 36), 36));  // the last one, WAIT*
  for (uint8_t trace = 0; trace < BusSnapshot::TRACE_COUNT; trace++) {
    TEST_ASSERT_FALSE(BusSnapshot::level(withLow(trace), trace));
    TEST_ASSERT_TRUE(BusSnapshot::level(ALL_HIGH, trace));
  }
}

void test_no_control_line_low_is_a_dash() {
  char text[BusSnapshot::LOW_LINES_SIZE];
  BusSnapshot::formatLowLines(ALL_HIGH, traceName, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("-", text);
  // Address and data lines that are LOW are not control lines: bits 39 to
  // 27 are the thirteen traces after the buses.
  BusSnapshot::formatLowLines(0x000000FFF8000000ULL, traceName, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("-", text);
}

void test_the_control_lines_that_read_low_are_named_in_trace_order() {
  char text[BusSnapshot::LOW_LINES_SIZE];
  BusSnapshot::formatLowLines(withLow(24), traceName, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("c24", text);
  BusSnapshot::formatLowLines(withLow(24) & withLow(30) & withLow(36), traceName, text,
                              sizeof(text));
  TEST_ASSERT_EQUAL_STRING("c24,c30,c36", text);
}

void test_the_bit_that_is_no_line_is_never_named() {
  char text[BusSnapshot::LOW_LINES_SIZE];
  BusSnapshot::formatLowLines(withLow(BusSnapshot::UNUSED_TRACE), traceName, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("-", text);
}

void test_all_twelve_lines_low_fit_with_their_longest_names() {
  // The longest names there are: "INT_ACK*" and "SYS_RES*", eight characters.
  struct Long {
    static uint8_t name(uint8_t, char* out) {
      strcpy(out, "INT_ACK*");
      return 8;
    }
  };
  uint64_t state = ALL_HIGH;
  for (uint8_t trace = BusSnapshot::FIRST_CONTROL_TRACE; trace < BusSnapshot::TRACE_COUNT;
       trace++) {
    state &= withLow(trace);
  }
  char text[BusSnapshot::LOW_LINES_SIZE];
  BusSnapshot::formatLowLines(state, Long::name, text, sizeof(text));
  // Twelve names and the eleven commas between them.
  TEST_ASSERT_EQUAL_UINT(12 * 8 + 11, strlen(text));
  TEST_ASSERT_EQUAL_UINT(BusSnapshot::LOW_LINES_SIZE - 1, strlen(text));
}

void test_a_buffer_that_is_too_small_ends_between_names() {
  char text[9];  // room for two names of three characters and their comma
  BusSnapshot::formatLowLines(withLow(24) & withLow(25) & withLow(26), traceName, text,
                              sizeof(text));
  TEST_ASSERT_EQUAL_STRING("c24,c25", text);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_address_and_data_are_the_top_three_bytes);
  RUN_TEST(test_a_trace_is_its_bit_counted_from_the_top);
  RUN_TEST(test_no_control_line_low_is_a_dash);
  RUN_TEST(test_the_control_lines_that_read_low_are_named_in_trace_order);
  RUN_TEST(test_the_bit_that_is_no_line_is_never_named);
  RUN_TEST(test_all_twelve_lines_low_fit_with_their_longest_names);
  RUN_TEST(test_a_buffer_that_is_too_small_ends_between_names);
  return UNITY_END();
}
