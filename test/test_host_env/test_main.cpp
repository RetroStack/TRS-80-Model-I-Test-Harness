// Assumptions every other host test rests on.
//
// The firmware runs on an AVR, where int is 16 bits. These tests run on the
// development machine, where it is not. The fixed-width types behave the same
// on both, which is why code under test uses them; the last test documents
// the one difference that host tests cannot detect.

#include <stdint.h>
#include <unity.h>

void setUp() {}
void tearDown() {}

static void test_fixed_width_types_match_the_target() {
  TEST_ASSERT_EQUAL_UINT(1, sizeof(uint8_t));
  TEST_ASSERT_EQUAL_UINT(2, sizeof(uint16_t));
  TEST_ASSERT_EQUAL_UINT(4, sizeof(uint32_t));
}

static void test_uint16_wraps_at_the_top_of_the_address_space() {
  // An address counter that steps past 0xFFFF lands on 0x0000 on the target
  // and here alike. Loops over the whole address space depend on this.
  uint16_t address = 0xFFFF;
  address = static_cast<uint16_t>(address + 1);
  TEST_ASSERT_EQUAL_HEX16(0x0000, address);
}

static void test_range_end_needs_32_bits() {
  // start + length of a full 48 KB DRAM range does not fit in 16 bits. Code
  // that computes a range end must widen first; this is the pattern to use.
  const uint16_t start = 0x4000;
  const uint16_t length = 0xC000;
  const uint32_t end = static_cast<uint32_t>(start) + length;
  TEST_ASSERT_EQUAL_HEX32(0x10000UL, end);
  TEST_ASSERT_EQUAL_HEX16(0x0000, static_cast<uint16_t>(start + length));
}

static void test_host_int_is_wider_than_the_targets() {
  // On the AVR this would be 2. Arithmetic done in plain int can overflow on
  // the target and still pass here, so plain int must not carry values above
  // 32767 in code under test.
  TEST_ASSERT_GREATER_THAN_UINT(2, sizeof(int));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_fixed_width_types_match_the_target);
  RUN_TEST(test_uint16_wraps_at_the_top_of_the_address_space);
  RUN_TEST(test_range_end_needs_32_bits);
  RUN_TEST(test_host_int_is_wider_than_the_targets);
  return UNITY_END();
}
