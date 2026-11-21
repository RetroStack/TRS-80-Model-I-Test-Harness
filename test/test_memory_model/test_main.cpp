// The host model of the Model I's memory (test/support/Model1Memory.h).
//
// The tests of the RAM algorithms and of the detection probes are only as
// good as this model, so its rules are pinned down here, each with the
// numbers the hardware reference gives. scripts/emu_facts.py asserts the same
// Model I rules against the emulator.
#include <stdint.h>
#include <unity.h>

#include "Model1Memory.h"

void setUp() {}
void tearDown() {}

void test_rom_ignores_writes() {
  Model1Memory memory;
  const uint8_t before = memory.readMemory(0x0000);
  memory.writeMemory(0x0000, (uint8_t)~before);
  TEST_ASSERT_EQUAL_HEX8(before, memory.readMemory(0x0000));
  TEST_ASSERT_EQUAL_HEX8(Model1Memory::romByte(0x2FFF), memory.readMemory(0x2FFF));
}

void test_stock_video_ram_regenerates_bit_6() {
  // The values the hardware reference and the emulator give.
  Model1Memory memory(16, false);
  const uint8_t written[] = {0x00, 0xFF, 0x61, 0x20, 0x41, 0x80, 0xC0};
  const uint8_t readBack[] = {0x40, 0xBF, 0x21, 0x20, 0x41, 0x80, 0x80};
  for (uint8_t i = 0; i < sizeof(written); i++) {
    memory.writeMemory(0x3C00, written[i]);
    TEST_ASSERT_EQUAL_HEX8(readBack[i], memory.readMemory(0x3C00));
  }
}

void test_stock_video_ram_bit_6_is_nor_of_bits_5_and_7_for_every_value() {
  Model1Memory memory(16, false);
  for (uint16_t value = 0; value <= 0xFF; value++) {
    memory.writeMemory(0x3FFF, (uint8_t)value);
    const bool bit5 = (value & 0x20) != 0;
    const bool bit7 = (value & 0x80) != 0;
    const uint8_t expected = (uint8_t)((value & 0xBF) | ((!bit5 && !bit7) ? 0x40 : 0x00));
    TEST_ASSERT_EQUAL_HEX8(expected, memory.readMemory(0x3FFF));
  }
}

void test_lower_case_mod_stores_all_eight_video_bits() {
  Model1Memory memory(16, true);
  for (uint16_t value = 0; value <= 0xFF; value++) {
    memory.writeMemory(0x3C00, (uint8_t)value);
    TEST_ASSERT_EQUAL_HEX8((uint8_t)value, memory.readMemory(0x3C00));
  }
}

void test_keyboard_reads_zero_with_no_key_down() {
  Model1Memory memory;
  TEST_ASSERT_EQUAL_HEX8(0x00, memory.readMemory(0x3801));
  TEST_ASSERT_EQUAL_HEX8(0x00, memory.readMemory(0x3880));
  TEST_ASSERT_EQUAL_HEX8(0x00, memory.readMemory(0x38FF));
}

void test_dram_stores_eight_bits_up_to_its_size() {
  const uint16_t sizes[] = {4, 16, 32, 48};
  for (uint8_t i = 0; i < 4; i++) {
    Model1Memory memory(sizes[i]);
    const uint16_t last = (uint16_t)(0x4000UL + (uint32_t)sizes[i] * 1024 - 1);
    memory.writeMemory(0x4000, 0xA5);
    memory.writeMemory(last, 0x5A);
    TEST_ASSERT_EQUAL_HEX8(0xA5, memory.readMemory(0x4000));
    TEST_ASSERT_EQUAL_HEX8(0x5A, memory.readMemory(last));
  }
}

void test_nothing_is_stored_past_the_end_of_dram() {
  Model1Memory memory(16);
  memory.writeMemory(0x8000, 0x5A);  // first address after 16 KB
  memory.writeMemory(0x4000, 0x00);  // any later write
  TEST_ASSERT_NOT_EQUAL(0x5A, memory.readMemory(0x8000));
}

void test_an_unanswered_read_echoes_the_last_byte_written() {
  // Why "write a value, read the same address back" must never be used as a
  // presence test: an empty socket passes it.
  Model1Memory memory(16);
  memory.writeMemory(0x8000, 0xAA);
  TEST_ASSERT_EQUAL_HEX8(0xAA, memory.readMemory(0x8000));
  // A write elsewhere in between exposes it.
  memory.writeMemory(0x8001, 0x55);
  TEST_ASSERT_EQUAL_HEX8(0x55, memory.readMemory(0x8000));
  // The gap between ROM and keyboard is not decoded on a bare machine either.
  TEST_ASSERT_EQUAL_HEX8(0x55, memory.readMemory(0x3000));
}

void test_a_stuck_bit_ignores_what_was_written() {
  Model1Memory memory(16);
  memory.stickBit(0x4000, 0x7FFF, 3, false);
  memory.writeMemory(0x4100, 0xFF);
  TEST_ASSERT_EQUAL_HEX8(0xF7, memory.readMemory(0x4100));
  memory.stickBit(0x4000, 0x7FFF, 0, true);
  memory.writeMemory(0x4100, 0x00);
  TEST_ASSERT_EQUAL_HEX8(0x01, memory.readMemory(0x4100));
  // Outside the range the memory is healthy.
  Model1Memory wider(32);
  wider.stickBit(0x4000, 0x7FFF, 3, false);
  wider.writeMemory(0x8000, 0xFF);
  TEST_ASSERT_EQUAL_HEX8(0xFF, wider.readMemory(0x8000));
}

void test_repeating_dram_aliases_addresses() {
  // 16 KB of address space answered by 4 KB of memory.
  Model1Memory memory(16);
  memory.repeatDramEvery(0x1000);
  memory.writeMemory(0x4000, 0x11);
  memory.writeMemory(0x5000, 0x22);  // the same cell
  TEST_ASSERT_EQUAL_HEX8(0x22, memory.readMemory(0x4000));
  TEST_ASSERT_EQUAL_HEX8(0x22, memory.readMemory(0x7000));
}

void test_coupling_sets_the_victim_when_the_aggressor_bit_rises() {
  Model1Memory memory(16);
  memory.couple(0x4200, 0x4100, 2);
  memory.writeMemory(0x4100, 0x00);
  memory.writeMemory(0x4200, 0x00);
  memory.writeMemory(0x4200, 0x04);  // bit 2 rises
  TEST_ASSERT_EQUAL_HEX8(0x04, memory.readMemory(0x4100));
  // A falling bit, and a bit that is already set, do nothing.
  memory.writeMemory(0x4100, 0x00);
  memory.writeMemory(0x4200, 0x04);
  memory.writeMemory(0x4200, 0x00);
  TEST_ASSERT_EQUAL_HEX8(0x00, memory.readMemory(0x4100));
}

void test_read_disturb_flips_a_bit_on_the_nth_read_until_rewritten() {
  Model1Memory memory(16);
  memory.disturbOnRead(0x4300, 7, 3);
  memory.writeMemory(0x4300, 0x00);
  TEST_ASSERT_EQUAL_HEX8(0x00, memory.readMemory(0x4300));
  TEST_ASSERT_EQUAL_HEX8(0x00, memory.readMemory(0x4300));
  TEST_ASSERT_EQUAL_HEX8(0x80, memory.readMemory(0x4300));  // third read
  TEST_ASSERT_EQUAL_HEX8(0x80, memory.readMemory(0x4300));  // stays damaged
  memory.writeMemory(0x4300, 0x00);                         // a write restores it
  TEST_ASSERT_EQUAL_HEX8(0x00, memory.readMemory(0x4300));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_rom_ignores_writes);
  RUN_TEST(test_stock_video_ram_regenerates_bit_6);
  RUN_TEST(test_stock_video_ram_bit_6_is_nor_of_bits_5_and_7_for_every_value);
  RUN_TEST(test_lower_case_mod_stores_all_eight_video_bits);
  RUN_TEST(test_keyboard_reads_zero_with_no_key_down);
  RUN_TEST(test_dram_stores_eight_bits_up_to_its_size);
  RUN_TEST(test_nothing_is_stored_past_the_end_of_dram);
  RUN_TEST(test_an_unanswered_read_echoes_the_last_byte_written);
  RUN_TEST(test_a_stuck_bit_ignores_what_was_written);
  RUN_TEST(test_repeating_dram_aliases_addresses);
  RUN_TEST(test_coupling_sets_the_victim_when_the_aggressor_bit_rises);
  RUN_TEST(test_read_disturb_flips_a_bit_on_the_nth_read_until_rewritten);
  return UNITY_END();
}
