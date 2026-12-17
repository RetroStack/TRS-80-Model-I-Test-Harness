// The writes Model1Io::write() lets through (WriteGuard.h): nothing in the
// keyboard's window, in the Expansion Interface's block only what EI Writes
// may write there, and everywhere else anything (docs/constraints.md,
// sections 14 and 24). And those Model1Io::writeWrFirst() does: the
// interface's RAM alone.
#include <stdint.h>
#include <stdio.h>
#include <unity.h>

#include "EiWriteList.h"
#include "WriteGuard.h"
#include "memory_map.h"

void setUp() {}
void tearDown() {}

// The cases the plan names: Force Interrupt is the one command that may
// reach the floppy controller, any other value at 37EC is a command too.
void test_the_named_cases() {
  TEST_ASSERT_TRUE(WriteGuard::allows(0x37EC, 0xD0));
  TEST_ASSERT_FALSE(WriteGuard::allows(0x37EC, 0xF0));  // Write Track: formats a track
  TEST_ASSERT_FALSE(WriteGuard::allows(0x37EC, 0x00));  // Restore: moves the head
  TEST_ASSERT_FALSE(WriteGuard::allows(0x3800, 0x00));
  TEST_ASSERT_FALSE(WriteGuard::allows(0x3BFF, 0xFF));
  TEST_ASSERT_TRUE(WriteGuard::allows(0x3C00, 0x41));
  TEST_ASSERT_TRUE(WriteGuard::allows(0x4000, 0x55));
}

// Not one value at any address of the keyboard's window, and the block's
// neighbours on both sides take every value.
void test_nothing_is_written_to_the_keyboard() {
  for (uint32_t address = MemoryMap::KEYBOARD_FIRST; address <= MemoryMap::KEYBOARD_LAST;
       address++) {
    for (uint16_t value = 0; value <= 0xFF; value++) {
      TEST_ASSERT_FALSE(WriteGuard::allows((uint16_t)address, (uint8_t)value));
    }
  }
  for (uint16_t value = 0; value <= 0xFF; value++) {
    TEST_ASSERT_TRUE(WriteGuard::allows(0x3C00, (uint8_t)value));  // video RAM
  }
}

// In the interface's block exactly the list: the mirrors (37E1-37E3, 37F0
// and up) never, 37E0 only no drive or one, the sector register only 00 to
// 1F.
void test_the_interface_block_takes_exactly_the_list() {
  uint16_t allowed = 0;
  for (uint32_t address = MemoryMap::EI_IO_FIRST; address <= MemoryMap::EI_IO_LAST; address++) {
    for (uint16_t value = 0; value <= 0xFF; value++) {
      const bool listed = EiWriteList::allowed((uint16_t)address, (uint8_t)value);
      TEST_ASSERT_EQUAL(listed, WriteGuard::allows((uint16_t)address, (uint8_t)value));
      allowed = (uint16_t)(allowed + (listed ? 1 : 0));
    }
  }
  // 37E0 five, 37E4 one, 37E8 six, 37EC one, 37ED and 37EF 256 each, 37EE 32.
  TEST_ASSERT_EQUAL_UINT16(5 + 1 + 6 + 1 + 256 + 256 + 32, allowed);
  TEST_ASSERT_FALSE(WriteGuard::allows(0x37E1, 0x00));
  TEST_ASSERT_FALSE(WriteGuard::allows(0x37FC, 0xD0));  // 37EC's mirror
  TEST_ASSERT_FALSE(WriteGuard::allows(0x37E0, 0x03));  // two drives at once
  TEST_ASSERT_FALSE(WriteGuard::allows(0x37EE, 0x20));  // a doubler's density bit
}

// Below the interface's block and above the keyboard's window, every
// address takes every value: ROM, video RAM and every RAM the suites test.
void test_everything_else_is_allowed() {
  for (uint32_t address = 0; address < MemoryMap::ADDRESS_SPACE; address++) {
    if (address >= MemoryMap::EI_IO_FIRST && address <= MemoryMap::KEYBOARD_LAST) {
      continue;
    }
    TEST_ASSERT_TRUE(WriteGuard::allows((uint16_t)address, 0x00));
    TEST_ASSERT_TRUE(WriteGuard::allows((uint16_t)address, 0xA5));
    TEST_ASSERT_TRUE(WriteGuard::allows((uint16_t)address, 0xFF));
  }
}

// The RAM suites write without the guard, for their timing: whatever range
// checkTestRange() lets them run on, the guard would let through whole.
void test_every_range_the_suites_may_test_is_allowed() {
  const uint16_t starts[] = {0x0000, 0x2000, 0x37C0, 0x37DF, 0x37E0, 0x37FF, 0x3800,
                             0x3BFF, 0x3C00, 0x3FFF, 0x4000, 0x8000, 0xFFF0, 0xFFFF};
  const uint32_t lengths[] = {1, 2, 0x20, 0x21, 0x40, 0x400, 0x401, 0x4000, 0x8000, 0xC000};
  uint8_t ok = 0;
  for (uint8_t s = 0; s < sizeof(starts) / sizeof(starts[0]); s++) {
    for (uint8_t l = 0; l < sizeof(lengths) / sizeof(lengths[0]); l++) {
      if (MemoryMap::checkTestRange(starts[s], lengths[l]) != MemoryMap::RangeCheck::OK) {
        continue;
      }
      ok++;
      for (uint32_t i = 0; i < lengths[l]; i++) {
        const uint16_t address = (uint16_t)(starts[s] + i);
        char what[40];
        snprintf(what, sizeof(what), "range %04X+%lX at %04X", starts[s], (unsigned long)lengths[l],
                 address);
        TEST_ASSERT_TRUE_MESSAGE(WriteGuard::allows(address, 0x55), what);
        TEST_ASSERT_TRUE_MESSAGE(WriteGuard::allows(address, 0xAA), what);
      }
    }
  }
  TEST_ASSERT_TRUE(ok > 20);  // the loop judged ranges on both sides of the blocks
}

// The write with WR* low before RAS* (Model1Io::writeWrFirst()) only in the
// interface's RAM: every address from 8000 up, and none below - neither the
// two blocks nor the Model I's own memory.
void test_wr_first_only_in_the_interface_ram() {
  for (uint32_t address = 0; address < MemoryMap::ADDRESS_SPACE; address++) {
    TEST_ASSERT_EQUAL(address >= 0x8000, WriteGuard::allowsWrFirst((uint16_t)address));
  }
  TEST_ASSERT_FALSE(WriteGuard::allowsWrFirst(MemoryMap::EI_IO_FIRST));
  TEST_ASSERT_FALSE(WriteGuard::allowsWrFirst(MemoryMap::KEYBOARD_FIRST));
  TEST_ASSERT_FALSE(WriteGuard::allowsWrFirst(MemoryMap::DRAM_START));
  TEST_ASSERT_TRUE(WriteGuard::allowsWrFirst(EiChecks::bankStart(0)));
  TEST_ASSERT_TRUE(WriteGuard::allowsWrFirst(EiChecks::bankStart(1)));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_wr_first_only_in_the_interface_ram);
  RUN_TEST(test_the_named_cases);
  RUN_TEST(test_nothing_is_written_to_the_keyboard);
  RUN_TEST(test_the_interface_block_takes_exactly_the_list);
  RUN_TEST(test_everything_else_is_allowed);
  RUN_TEST(test_every_range_the_suites_may_test_is_allowed);
  return UNITY_END();
}
