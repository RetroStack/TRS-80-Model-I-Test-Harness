// Which address ranges a memory test may write.
//
// The RAM test suite writes every byte of the range it is given, many times.
// A wrong range is therefore not a wrong result but damage: a length of 0
// used to make three of the algorithms write all 64 KB, and a range across
// 0x37E0-0x37FF issues floppy controller commands (docs/constraints.md,
// section 14).
#include <stdint.h>
#include <unity.h>

#include "DramSizes.h"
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
  assertCheck(RangeCheck::OK, 0x3C00, 0x0400);  // video RAM
  assertCheck(RangeCheck::OK, 0x4000, 0x1000);  // 4 KB
  assertCheck(RangeCheck::OK, 0x4000, 0x4000);  // 16 KB
  assertCheck(RangeCheck::OK, 0x4000, 0x8000);  // 32 KB
  assertCheck(RangeCheck::OK, 0x4000, 0xC000);  // 48 KB: ends exactly at the top
}

void test_an_empty_range_is_refused() {
  // The algorithms count down from length - 1, which for 0 is 65535.
  assertCheck(RangeCheck::EMPTY, 0x4000, 0);
  assertCheck(RangeCheck::EMPTY, 0x0000, 0);
}

void test_a_range_past_the_top_of_memory_is_refused() {
  // In 16-bit arithmetic 0x4000 + 0xC001 wraps to 0x0001 and looks tiny.
  assertCheck(RangeCheck::PAST_END, 0x4000, 0xC001);
  assertCheck(RangeCheck::PAST_END, 0xFFFF, 2);
  assertCheck(RangeCheck::PAST_END, 0x8000, 0x10000UL);
  assertCheck(RangeCheck::OK, 0xFFFF, 1);
  // 64 KB of DRAM is not a thing, but 1024 * 64 does not fit 16 bits either.
  assertCheck(RangeCheck::PAST_END, 0x4000, 0x10000UL);
}

void test_a_range_touching_the_expansion_io_block_is_refused() {
  assertCheck(RangeCheck::TOUCHES_EI_IO, 0x37E0, 1);          // first byte of the block
  assertCheck(RangeCheck::TOUCHES_EI_IO, 0x37FF, 1);          // last byte of the block
  assertCheck(RangeCheck::TOUCHES_EI_IO, 0x37EC, 1);          // the command register
  assertCheck(RangeCheck::TOUCHES_EI_IO, 0x37DF, 2);          // runs into it
  assertCheck(RangeCheck::TOUCHES_EI_IO, 0x37FF, 2);          // starts on its last byte
  assertCheck(RangeCheck::TOUCHES_EI_IO, 0x3000, 0x1000);     // spans it
  assertCheck(RangeCheck::TOUCHES_EI_IO, 0x0000, 0x10000UL);  // all of memory
}

void test_ranges_next_to_the_block_are_accepted() {
  assertCheck(RangeCheck::OK, 0x37DF, 1);       // the byte before it
  assertCheck(RangeCheck::OK, 0x3000, 0x07E0);  // ends at 0x37DF
}

// docs/constraints.md, section 24: with RAS* low and an address in
// 0x3800-0x3BFF the keyboard drives the data bus, whatever WR* does. A write
// there puts the harness's data against it.
void test_a_range_that_touches_the_keyboard_is_refused() {
  assertCheck(RangeCheck::TOUCHES_KEYBOARD, 0x3800, 1);       // its first address
  assertCheck(RangeCheck::TOUCHES_KEYBOARD, 0x3BFF, 1);       // its last one
  assertCheck(RangeCheck::TOUCHES_KEYBOARD, 0x3801, 1);       // row 0
  assertCheck(RangeCheck::TOUCHES_KEYBOARD, 0x3900, 0x0100);  // one of its repeats
  assertCheck(RangeCheck::TOUCHES_KEYBOARD, 0x3BFF, 2);       // starts on its last byte
  assertCheck(RangeCheck::TOUCHES_KEYBOARD, 0x3800, 0x0800);  // keyboard and video RAM
  // The block of the Expansion Interface comes first in memory and in the answer.
  assertCheck(RangeCheck::TOUCHES_EI_IO, 0x37FF, 2);
}

void test_video_ram_right_after_the_keyboard_is_accepted() {
  assertCheck(RangeCheck::OK, 0x3C00, 1);
  assertCheck(RangeCheck::OK, 0x3C00, 0x0400);
}

void test_every_start_address_for_a_one_byte_range() {
  for (uint32_t start = 0; start <= 0xFFFF; start++) {
    RangeCheck expected = RangeCheck::OK;
    if (start >= 0x37E0 && start <= 0x37FF) {
      expected = RangeCheck::TOUCHES_EI_IO;
    } else if (start >= 0x3800 && start <= 0x3BFF) {
      expected = RangeCheck::TOUCHES_KEYBOARD;
    }
    assertCheck(expected, (uint16_t)start, 1);
  }
}

void test_video_ram_stores_seven_bits_unless_the_lower_case_mod_is_fitted() {
  TEST_ASSERT_EQUAL_HEX8(0xBF, MemoryMap::videoRamStoredBits(false));  // no bit 6
  TEST_ASSERT_EQUAL_HEX8(0xFF, MemoryMap::videoRamStoredBits(true));
}

// ---------------------------------------------------------------------------
// The regions
// ---------------------------------------------------------------------------

void test_regions_meet_where_the_machine_puts_them() {
  TEST_ASSERT_EQUAL_HEX16(0x0000, MemoryMap::ROM_START);
  TEST_ASSERT_EQUAL_HEX16(0x3000, MemoryMap::ROM_ABC_END);  // 12 KB of ROM
  TEST_ASSERT_EQUAL_HEX16(0x3400, MemoryMap::ROM_END);      // and 1 KB for socket D
  TEST_ASSERT_TRUE(MemoryMap::ROM_END <= MemoryMap::EI_IO_FIRST);
  TEST_ASSERT_EQUAL_HEX16(0x3C00, MemoryMap::VIDEO_RAM_START);
  TEST_ASSERT_EQUAL_UINT16(64 * 16, MemoryMap::VIDEO_RAM_BYTES);  // one byte per character
  // An END is one past the last byte of its region.
  TEST_ASSERT_EQUAL_HEX16(MemoryMap::VIDEO_RAM_START + MemoryMap::VIDEO_RAM_BYTES,
                          MemoryMap::VIDEO_RAM_END);
  // DRAM follows video RAM directly.
  TEST_ASSERT_EQUAL_HEX16(MemoryMap::VIDEO_RAM_END, MemoryMap::DRAM_START);
}

void test_dram_extent_for_each_size() {
  TEST_ASSERT_EQUAL_UINT32(0x1000UL, MemoryMap::dramBytes(4));
  TEST_ASSERT_EQUAL_UINT32(0xC000UL, MemoryMap::dramBytes(48));
  TEST_ASSERT_EQUAL_UINT32(0x5000UL, MemoryMap::dramEnd(4));
  TEST_ASSERT_EQUAL_UINT32(0x8000UL, MemoryMap::dramEnd(16));
  TEST_ASSERT_EQUAL_UINT32(0xC000UL, MemoryMap::dramEnd(32));
  // With 48 KB the end is one past 0xFFFF, which is 0 in 16 bits. A guard
  // "address + page <= end" computed in 16 bits is then never true.
  TEST_ASSERT_EQUAL_UINT32(0x10000UL, MemoryMap::dramEnd(48));
  TEST_ASSERT_EQUAL_HEX16(0xFFFF, (uint16_t)(MemoryMap::dramEnd(48) - 1));  // last address
  // Nothing fitted: the range is empty and ends where it starts.
  TEST_ASSERT_EQUAL_UINT32(0, MemoryMap::dramBytes(0));
  TEST_ASSERT_EQUAL_UINT32(MemoryMap::DRAM_START, MemoryMap::dramEnd(0));
  // A size that does not fit the address space is still computed without
  // wrapping; refusing it is checkTestRange's job.
  TEST_ASSERT_EQUAL_UINT32(0x10000UL, MemoryMap::dramBytes(64));
  TEST_ASSERT_TRUE(RangeCheck::PAST_END ==
                   MemoryMap::checkTestRange(MemoryMap::DRAM_START, MemoryMap::dramBytes(64)));
}

void test_every_standard_dram_size_is_a_range_the_tests_accept() {
  for (uint8_t i = 0; i < MemoryMap::STANDARD_DRAM_SIZE_COUNT; i++) {
    const uint16_t sizeKB = MemoryMap::STANDARD_DRAM_SIZES_KB[i];
    const uint32_t length = MemoryMap::dramBytes(sizeKB);
    TEST_ASSERT_TRUE(RangeCheck::OK == MemoryMap::checkTestRange(MemoryMap::DRAM_START, length));
  }
}

void test_position_of_a_size_in_the_standard_list() {
  // The list the DRAM menu steps through, in this order.
  TEST_ASSERT_EQUAL_INT8(0, MemoryMap::standardDramSizeIndex(4));
  TEST_ASSERT_EQUAL_INT8(1, MemoryMap::standardDramSizeIndex(8));
  TEST_ASSERT_EQUAL_INT8(2, MemoryMap::standardDramSizeIndex(16));
  TEST_ASSERT_EQUAL_INT8(3, MemoryMap::standardDramSizeIndex(32));
  TEST_ASSERT_EQUAL_INT8(4, MemoryMap::standardDramSizeIndex(48));
  TEST_ASSERT_EQUAL_UINT8(5, MemoryMap::STANDARD_DRAM_SIZE_COUNT);
  // Detection reports in 4 KB steps, so it can find sizes that are not in the list.
  TEST_ASSERT_EQUAL_INT8(-1, MemoryMap::standardDramSizeIndex(12));
  TEST_ASSERT_EQUAL_INT8(-1, MemoryMap::standardDramSizeIndex(0));
  TEST_ASSERT_EQUAL_INT8(-1, MemoryMap::standardDramSizeIndex(64));
}

void test_the_dram_menu_cycles_through_the_standard_sizes() {
  // Nothing odd detected: 4 -> 8 -> 16 -> 32 -> 48 -> 4, whatever was detected.
  const uint16_t detected[] = {0, 4, 16, 48};
  for (uint8_t d = 0; d < 4; d++) {
    TEST_ASSERT_EQUAL_UINT16(8, MemoryMap::nextDramSizeKB(4, detected[d]));
    TEST_ASSERT_EQUAL_UINT16(16, MemoryMap::nextDramSizeKB(8, detected[d]));
    TEST_ASSERT_EQUAL_UINT16(32, MemoryMap::nextDramSizeKB(16, detected[d]));
    TEST_ASSERT_EQUAL_UINT16(48, MemoryMap::nextDramSizeKB(32, detected[d]));
    TEST_ASSERT_EQUAL_UINT16(4, MemoryMap::nextDramSizeKB(48, detected[d]));
  }
  // Not set yet: the first press gives the smallest size.
  TEST_ASSERT_EQUAL_UINT16(4, MemoryMap::nextDramSizeKB(0, 0));
}

// LEFT goes the cycle of RIGHT the other way: each step back undoes a step
// forward, and the other way round, with an odd size detected or none.
void test_left_steps_back_through_the_same_sizes() {
  const uint16_t detected[] = {0, 16, 12};
  for (uint8_t d = 0; d < 3; d++) {
    const uint16_t sizes[] = {4, 8, 16, 32, 48, 12};
    const uint8_t count = detected[d] == 12 ? 6 : 5;
    for (uint8_t i = 0; i < count; i++) {
      const uint16_t size = sizes[i];
      TEST_ASSERT_EQUAL_UINT16(
          size,
          MemoryMap::previousDramSizeKB(MemoryMap::nextDramSizeKB(size, detected[d]), detected[d]));
      TEST_ASSERT_EQUAL_UINT16(
          size,
          MemoryMap::nextDramSizeKB(MemoryMap::previousDramSizeKB(size, detected[d]), detected[d]));
    }
  }
  // From 16 KB one press of LEFT gives 8 KB, where RIGHT took four.
  TEST_ASSERT_EQUAL_UINT16(8, MemoryMap::previousDramSizeKB(16, 0));
  // Not set yet: LEFT gives the largest size, RIGHT the smallest.
  TEST_ASSERT_EQUAL_UINT16(48, MemoryMap::previousDramSizeKB(0, 0));
}

void test_a_detected_odd_size_has_its_place_in_the_cycle() {
  // 12 KB detected: ... -> 48 -> 12 -> 4 -> ...
  TEST_ASSERT_EQUAL_UINT16(12, MemoryMap::nextDramSizeKB(48, 12));
  TEST_ASSERT_EQUAL_UINT16(4, MemoryMap::nextDramSizeKB(12, 12));
  TEST_ASSERT_EQUAL_UINT16(8, MemoryMap::nextDramSizeKB(4, 12));
  // Every size is reached again: seven presses from 4 KB end at 8 KB.
  uint16_t size = 4;
  for (uint8_t i = 0; i < 7; i++) {
    size = MemoryMap::nextDramSizeKB(size, 12);
  }
  TEST_ASSERT_EQUAL_UINT16(8, size);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_ranges_the_suites_use_are_accepted);
  RUN_TEST(test_an_empty_range_is_refused);
  RUN_TEST(test_a_range_past_the_top_of_memory_is_refused);
  RUN_TEST(test_a_range_touching_the_expansion_io_block_is_refused);
  RUN_TEST(test_ranges_next_to_the_block_are_accepted);
  RUN_TEST(test_a_range_that_touches_the_keyboard_is_refused);
  RUN_TEST(test_video_ram_right_after_the_keyboard_is_accepted);
  RUN_TEST(test_every_start_address_for_a_one_byte_range);
  RUN_TEST(test_video_ram_stores_seven_bits_unless_the_lower_case_mod_is_fitted);
  RUN_TEST(test_regions_meet_where_the_machine_puts_them);
  RUN_TEST(test_dram_extent_for_each_size);
  RUN_TEST(test_every_standard_dram_size_is_a_range_the_tests_accept);
  RUN_TEST(test_position_of_a_size_in_the_standard_list);
  RUN_TEST(test_the_dram_menu_cycles_through_the_standard_sizes);
  RUN_TEST(test_a_detected_odd_size_has_its_place_in_the_cycle);
  RUN_TEST(test_left_steps_back_through_the_same_sizes);
  return UNITY_END();
}
