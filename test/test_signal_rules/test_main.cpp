// Rules the Signal Generator applies before it drives the bus.
//
// The binding rule under test (docs/constraints.md, section 14): the block
// 0x37E0-0x37FF must never be on the address bus while WR* is asserted. It
// holds the floppy controller's command register (0x37EC, mirrored at
// 0x37FC), the printer latch and the drive select, and the write strobe there
// is pure address decode - the address alone issues the command.
#include <stdint.h>
#include <unity.h>

#include "SignalRules.h"

using SignalRules::SignalHazard;

void setUp() {}
void tearDown() {}

namespace {

const uint8_t FLOATING = 0;
const uint8_t LOW_LEVEL = 1;
const uint8_t HIGH_LEVEL = 2;

bool inGuardedBlock(uint32_t address) {
  return address >= 0x37E0 && address <= 0x37FF;
}

}  // namespace

void test_count_is_plain_increment_without_write_strobe() {
  TEST_ASSERT_EQUAL_HEX16(0x0001, SignalRules::nextCountAddress(0x0000, false));
  TEST_ASSERT_EQUAL_HEX16(0x37E0, SignalRules::nextCountAddress(0x37DF, false));
  TEST_ASSERT_EQUAL_HEX16(0x37EC, SignalRules::nextCountAddress(0x37EB, false));
  TEST_ASSERT_EQUAL_HEX16(0x3800, SignalRules::nextCountAddress(0x37FF, false));
  TEST_ASSERT_EQUAL_HEX16(0x0000, SignalRules::nextCountAddress(0xFFFF, false));
}

void test_count_skips_guarded_block_while_write_asserted() {
  TEST_ASSERT_EQUAL_HEX16(0x37DF, SignalRules::nextCountAddress(0x37DE, true));
  TEST_ASSERT_EQUAL_HEX16(0x3800, SignalRules::nextCountAddress(0x37DF, true));
  TEST_ASSERT_EQUAL_HEX16(0x3801, SignalRules::nextCountAddress(0x3800, true));
  TEST_ASSERT_EQUAL_HEX16(0x0000, SignalRules::nextCountAddress(0xFFFF, true));
}

void test_count_leaves_the_block_from_any_address_inside_it() {
  // The counter can already sit in the block when WR* becomes asserted.
  for (uint32_t address = 0x37DF; address <= 0x37FF; address++) {
    TEST_ASSERT_EQUAL_HEX16(0x3800, SignalRules::nextCountAddress((uint16_t)address, true));
  }
}

void test_full_sweep_with_write_asserted_never_presents_the_block() {
  // One whole lap from 0: every address outside the block exactly once, none
  // inside it, and the lap ends where it began.
  uint16_t address = 0x0000;
  uint32_t steps = 0;
  do {
    TEST_ASSERT_FALSE(inGuardedBlock(address));
    address = SignalRules::nextCountAddress(address, true);
    steps++;
  } while (address != 0x0000 && steps <= 0x10000UL);
  TEST_ASSERT_EQUAL_UINT32(0x10000UL - 32, steps);
}

void test_address_for_write_moves_only_guarded_addresses() {
  for (uint32_t address = 0; address <= 0xFFFF; address++) {
    const uint16_t moved = SignalRules::addressForWrite((uint16_t)address);
    if (inGuardedBlock(address)) {
      TEST_ASSERT_EQUAL_HEX16(0x3800, moved);
    } else {
      TEST_ASSERT_EQUAL_HEX16((uint16_t)address, moved);
    }
  }
}

void test_static_patterns_are_outside_the_block() {
  // The four fixed address patterns need no guard.
  TEST_ASSERT_EQUAL_HEX16(0x0000, SignalRules::addressForWrite(0x0000));
  TEST_ASSERT_EQUAL_HEX16(0x5555, SignalRules::addressForWrite(0x5555));
  TEST_ASSERT_EQUAL_HEX16(0xAAAA, SignalRules::addressForWrite(0xAAAA));
  TEST_ASSERT_EQUAL_HEX16(0xFFFF, SignalRules::addressForWrite(0xFFFF));
}

void test_write_strobe_hazard_only_on_the_press_that_asserts_it() {
  // A press moves a line floating -> LOW -> HIGH -> floating. Only the first
  // of those asserts an active-low strobe.
  TEST_ASSERT_TRUE(SignalHazard::WriteStrobe == SignalRules::writeStrobePressHazard(FLOATING));
  TEST_ASSERT_TRUE(SignalHazard::None == SignalRules::writeStrobePressHazard(LOW_LEVEL));
  TEST_ASSERT_TRUE(SignalHazard::None == SignalRules::writeStrobePressHazard(HIGH_LEVEL));
}

void test_read_strobe_hazard_needs_a_driven_data_bus() {
  // Asserting RD* or IN* makes the Model I drive the data bus. That is only
  // a conflict if the harness is driving it too.
  for (uint8_t dataMode = 0; dataMode <= 5; dataMode++) {
    const bool driven = dataMode != 0;
    TEST_ASSERT_TRUE((driven ? SignalHazard::ReadContention : SignalHazard::None) ==
                     SignalRules::readStrobePressHazard(FLOATING, dataMode));
    TEST_ASSERT_TRUE(SignalHazard::None ==
                     SignalRules::readStrobePressHazard(LOW_LEVEL, dataMode));
    TEST_ASSERT_TRUE(SignalHazard::None ==
                     SignalRules::readStrobePressHazard(HIGH_LEVEL, dataMode));
  }
}

void test_data_hazard_only_when_leaving_floating_under_a_read_strobe() {
  // Floating -> driven while RD* or IN* is asserted starts the conflict.
  TEST_ASSERT_TRUE(SignalHazard::ReadContention ==
                   SignalRules::dataPressHazard(0, LOW_LEVEL, FLOATING));
  TEST_ASSERT_TRUE(SignalHazard::ReadContention ==
                   SignalRules::dataPressHazard(0, HIGH_LEVEL, LOW_LEVEL));
  // No read strobe asserted: nothing answers, nothing to fight.
  TEST_ASSERT_TRUE(SignalHazard::None == SignalRules::dataPressHazard(0, FLOATING, FLOATING));
  TEST_ASSERT_TRUE(SignalHazard::None == SignalRules::dataPressHazard(0, HIGH_LEVEL, HIGH_LEVEL));
  // Already driven: the conflict, if any, was confirmed when it began. The
  // last pattern leads back to floating, which ends it.
  for (uint8_t dataMode = 1; dataMode <= 5; dataMode++) {
    TEST_ASSERT_TRUE(SignalHazard::None ==
                     SignalRules::dataPressHazard(dataMode, LOW_LEVEL, LOW_LEVEL));
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_count_is_plain_increment_without_write_strobe);
  RUN_TEST(test_count_skips_guarded_block_while_write_asserted);
  RUN_TEST(test_count_leaves_the_block_from_any_address_inside_it);
  RUN_TEST(test_full_sweep_with_write_asserted_never_presents_the_block);
  RUN_TEST(test_address_for_write_moves_only_guarded_addresses);
  RUN_TEST(test_static_patterns_are_outside_the_block);
  RUN_TEST(test_write_strobe_hazard_only_on_the_press_that_asserts_it);
  RUN_TEST(test_read_strobe_hazard_needs_a_driven_data_bus);
  RUN_TEST(test_data_hazard_only_when_leaving_floating_under_a_read_strobe);
  return UNITY_END();
}
