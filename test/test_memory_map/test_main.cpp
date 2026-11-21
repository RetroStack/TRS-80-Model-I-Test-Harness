// Which address ranges a memory test may write.
//
// The RAM test suite writes every byte of the range it is given, many times.
// A wrong range is therefore not a wrong result but damage: a length of 0
// used to make three of the algorithms write all 64 KB, and a range across
// 0x37E0-0x37FF issues floppy controller commands (docs/constraints.md,
// section 14).
#include <stdint.h>
#include <unity.h>

#include "memory_map.h"

using MemoryMap::RangeCheck;

void setUp() {}
void tearDown() {}

namespace {

void assertCheck(RangeCheck expected, uint16_t start, uint32_t length) {
  TEST_ASSERT_TRUE(expected == MemoryMap::checkTestRange(start, length));
}

}  // namespace

void test_the_ranges_the_suites_use_are_accepted() {
  assertCheck(RangeCheck::Ok, 0x3C00, 0x0400);  // video RAM
  assertCheck(RangeCheck::Ok, 0x4000, 0x1000);  // 4 KB
  assertCheck(RangeCheck::Ok, 0x4000, 0x4000);  // 16 KB
  assertCheck(RangeCheck::Ok, 0x4000, 0x8000);  // 32 KB
  assertCheck(RangeCheck::Ok, 0x4000, 0xC000);  // 48 KB: ends exactly at the top
}

void test_an_empty_range_is_refused() {
  // The algorithms count down from length - 1, which for 0 is 65535.
  assertCheck(RangeCheck::Empty, 0x4000, 0);
  assertCheck(RangeCheck::Empty, 0x0000, 0);
}

void test_a_range_past_the_top_of_memory_is_refused() {
  // In 16-bit arithmetic 0x4000 + 0xC001 wraps to 0x0001 and looks tiny.
  assertCheck(RangeCheck::PastEnd, 0x4000, 0xC001);
  assertCheck(RangeCheck::PastEnd, 0xFFFF, 2);
  assertCheck(RangeCheck::PastEnd, 0x8000, 0x10000UL);
  assertCheck(RangeCheck::Ok, 0xFFFF, 1);
  // 64 KB of DRAM is not a thing, but 1024 * 64 does not fit 16 bits either.
  assertCheck(RangeCheck::PastEnd, 0x4000, 0x10000UL);
}

void test_a_range_touching_the_expansion_io_block_is_refused() {
  assertCheck(RangeCheck::TouchesEiIo, 0x37E0, 1);       // first byte of the block
  assertCheck(RangeCheck::TouchesEiIo, 0x37FF, 1);       // last byte of the block
  assertCheck(RangeCheck::TouchesEiIo, 0x37EC, 1);       // the command register
  assertCheck(RangeCheck::TouchesEiIo, 0x37DF, 2);       // runs into it
  assertCheck(RangeCheck::TouchesEiIo, 0x37FF, 2);       // starts on its last byte
  assertCheck(RangeCheck::TouchesEiIo, 0x3000, 0x1000);  // spans it
  assertCheck(RangeCheck::TouchesEiIo, 0x0000, 0x10000UL);  // all of memory
}

void test_ranges_next_to_the_block_are_accepted() {
  assertCheck(RangeCheck::Ok, 0x37DF, 1);  // the byte before it
  assertCheck(RangeCheck::Ok, 0x3800, 1);  // the byte after it
  assertCheck(RangeCheck::Ok, 0x3000, 0x07E0);  // ends at 0x37DF
}

void test_every_start_address_for_a_one_byte_range() {
  for (uint32_t start = 0; start <= 0xFFFF; start++) {
    const bool inBlock = start >= 0x37E0 && start <= 0x37FF;
    assertCheck(inBlock ? RangeCheck::TouchesEiIo : RangeCheck::Ok, (uint16_t)start, 1);
  }
}

void test_video_ram_stores_seven_bits_unless_the_lower_case_mod_is_fitted() {
  TEST_ASSERT_EQUAL_HEX8(0xBF, MemoryMap::videoRamStoredBits(false));  // no bit 6
  TEST_ASSERT_EQUAL_HEX8(0xFF, MemoryMap::videoRamStoredBits(true));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_ranges_the_suites_use_are_accepted);
  RUN_TEST(test_an_empty_range_is_refused);
  RUN_TEST(test_a_range_past_the_top_of_memory_is_refused);
  RUN_TEST(test_a_range_touching_the_expansion_io_block_is_refused);
  RUN_TEST(test_ranges_next_to_the_block_are_accepted);
  RUN_TEST(test_every_start_address_for_a_one_byte_range);
  RUN_TEST(test_video_ram_stores_seven_bits_unless_the_lower_case_mod_is_fitted);
  return UNITY_END();
}
