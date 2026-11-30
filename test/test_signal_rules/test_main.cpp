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

using SignalRules::BusPattern;
using SignalRules::LineDrive;
using SignalRules::SignalHazard;

void setUp() {}
void tearDown() {}

namespace {

const LineDrive FLOATING = LineDrive::FLOATING;
const LineDrive LOW_LEVEL = LineDrive::DRIVEN_LOW;
const LineDrive HIGH_LEVEL = LineDrive::DRIVEN_HIGH;

bool inGuardedBlock(uint32_t address) {
  return address >= 0x37E0 && address <= 0x37FF;
}

bool inKeyboardWindow(uint32_t address) {
  return address >= 0x3800 && address <= 0x3BFF;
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

// ---------------------------------------------------------------------------
// The keyboard's window (docs/constraints.md, section 24). The keyboard is
// selected by the address and RAS* alone: with RAS* low and an address in
// 0x3800-0x3BFF its buffers drive D0-D7, whatever RD* and WR* are. If the
// generator drives the data bus at the same time, two drivers meet.
// ---------------------------------------------------------------------------

void test_the_keyboard_fights_only_with_ras_low_and_data_driven() {
  for (uint8_t i = 0; i < SignalRules::BUS_PATTERN_COUNT; i++) {
    const BusPattern data = (BusPattern)i;
    const bool driven = data != BusPattern::FLOATING;
    TEST_ASSERT_EQUAL(driven, SignalRules::keyboardWouldFight(LOW_LEVEL, data));
    // RAS* not asserted: the keyboard is not selected at any address.
    TEST_ASSERT_FALSE(SignalRules::keyboardWouldFight(HIGH_LEVEL, data));
    TEST_ASSERT_FALSE(SignalRules::keyboardWouldFight(FLOATING, data));
  }
}

void test_an_address_in_the_keyboard_window_moves_to_video_ram() {
  for (uint32_t address = 0; address <= 0xFFFF; address++) {
    const uint16_t moved = SignalRules::addressForDrive((uint16_t)address, false, true);
    TEST_ASSERT_EQUAL_HEX16(inKeyboardWindow(address) ? 0x3C00 : (uint16_t)address, moved);
  }
}

void test_without_either_condition_no_address_moves() {
  for (uint32_t address = 0x3700; address <= 0x3C10; address++) {
    TEST_ASSERT_EQUAL_HEX16((uint16_t)address,
                            SignalRules::addressForDrive((uint16_t)address, false, false));
  }
}

void test_both_guards_together_leave_neither_block() {
  // WR* asserted moves an address out of the Expansion Interface's block to
  // 0x3800, which is the keyboard's first address: it has to move on.
  for (uint32_t address = 0x37E0; address <= 0x3BFF; address++) {
    TEST_ASSERT_EQUAL_HEX16(0x3C00, SignalRules::addressForDrive((uint16_t)address, true, true));
  }
  TEST_ASSERT_EQUAL_HEX16(0x37DF, SignalRules::addressForDrive(0x37DF, true, true));
  TEST_ASSERT_EQUAL_HEX16(0x3C00, SignalRules::addressForDrive(0x3C00, true, true));
}

void test_count_steps_over_the_keyboard_window_while_it_would_fight() {
  TEST_ASSERT_EQUAL_HEX16(0x37FF, SignalRules::nextCountAddress(0x37FE, false, true));
  TEST_ASSERT_EQUAL_HEX16(0x3C00, SignalRules::nextCountAddress(0x37FF, false, true));
  TEST_ASSERT_EQUAL_HEX16(0x3C01, SignalRules::nextCountAddress(0x3C00, false, true));
  // With WR* asserted as well, one step leads past both blocks.
  TEST_ASSERT_EQUAL_HEX16(0x3C00, SignalRules::nextCountAddress(0x37DF, true, true));
}

void test_full_sweep_with_both_guards_presents_neither_block() {
  uint16_t address = 0x0000;
  uint32_t steps = 0;
  do {
    TEST_ASSERT_FALSE(inGuardedBlock(address));
    TEST_ASSERT_FALSE(inKeyboardWindow(address));
    address = SignalRules::nextCountAddress(address, true, true);
    steps++;
  } while (address != 0x0000 && steps <= 0x10000UL);
  TEST_ASSERT_EQUAL_UINT32(0x10000UL - 32 - 0x0400, steps);
}

void test_static_patterns_are_outside_the_keyboard_window() {
  for (uint8_t i = 0; i < SignalRules::BUS_PATTERN_COUNT; i++) {
    const BusPattern pattern = (BusPattern)i;
    if (SignalRules::isStaticPattern(pattern)) {
      TEST_ASSERT_FALSE(inKeyboardWindow(SignalRules::staticPatternValue(pattern)));
    }
  }
}

void test_write_strobe_hazard_only_on_the_press_that_asserts_it() {
  // A press moves a line floating -> LOW -> HIGH -> floating. Only the first
  // of those asserts an active-low strobe.
  TEST_ASSERT_TRUE(SignalHazard::WRITE_STROBE == SignalRules::writeStrobePressHazard(FLOATING));
  TEST_ASSERT_TRUE(SignalHazard::NONE == SignalRules::writeStrobePressHazard(LOW_LEVEL));
  TEST_ASSERT_TRUE(SignalHazard::NONE == SignalRules::writeStrobePressHazard(HIGH_LEVEL));
}

void test_read_strobe_hazard_needs_a_driven_data_bus() {
  // Asserting RD* or IN* makes the Model I drive the data bus. That is only
  // a conflict if the harness is driving it too.
  for (uint8_t i = 0; i < SignalRules::BUS_PATTERN_COUNT; i++) {
    const BusPattern dataMode = (BusPattern)i;
    const bool driven = dataMode != BusPattern::FLOATING;
    TEST_ASSERT_TRUE((driven ? SignalHazard::READ_CONTENTION : SignalHazard::NONE) ==
                     SignalRules::readStrobePressHazard(FLOATING, dataMode));
    TEST_ASSERT_TRUE(SignalHazard::NONE == SignalRules::readStrobePressHazard(LOW_LEVEL, dataMode));
    TEST_ASSERT_TRUE(SignalHazard::NONE ==
                     SignalRules::readStrobePressHazard(HIGH_LEVEL, dataMode));
  }
}

void test_data_hazard_only_when_leaving_floating_under_a_read_strobe() {
  // Floating -> driven while RD* or IN* is asserted starts the conflict.
  TEST_ASSERT_TRUE(SignalHazard::READ_CONTENTION ==
                   SignalRules::dataPressHazard(BusPattern::FLOATING, LOW_LEVEL, FLOATING));
  TEST_ASSERT_TRUE(SignalHazard::READ_CONTENTION ==
                   SignalRules::dataPressHazard(BusPattern::FLOATING, HIGH_LEVEL, LOW_LEVEL));
  // No read strobe asserted: nothing answers, nothing to fight.
  TEST_ASSERT_TRUE(SignalHazard::NONE ==
                   SignalRules::dataPressHazard(BusPattern::FLOATING, FLOATING, FLOATING));
  TEST_ASSERT_TRUE(SignalHazard::NONE ==
                   SignalRules::dataPressHazard(BusPattern::FLOATING, HIGH_LEVEL, HIGH_LEVEL));
  // Already driven: the conflict, if any, was confirmed when it began. The
  // last pattern leads back to floating, which ends it.
  for (uint8_t i = 1; i < SignalRules::BUS_PATTERN_COUNT; i++) {
    TEST_ASSERT_TRUE(SignalHazard::NONE ==
                     SignalRules::dataPressHazard((BusPattern)i, LOW_LEVEL, LOW_LEVEL));
  }
}

// ---------------------------------------------------------------------------
// The settings. The numeric values are what the serial log prints
// ("Address mode set to 5"), so they are pinned here.
// ---------------------------------------------------------------------------

void test_a_line_cycles_floating_low_high() {
  TEST_ASSERT_TRUE(LineDrive::DRIVEN_LOW == SignalRules::nextLineDrive(LineDrive::FLOATING));
  TEST_ASSERT_TRUE(LineDrive::DRIVEN_HIGH == SignalRules::nextLineDrive(LineDrive::DRIVEN_LOW));
  TEST_ASSERT_TRUE(LineDrive::FLOATING == SignalRules::nextLineDrive(LineDrive::DRIVEN_HIGH));
  TEST_ASSERT_EQUAL_UINT8(0, (uint8_t)LineDrive::FLOATING);
  TEST_ASSERT_EQUAL_UINT8(1, (uint8_t)LineDrive::DRIVEN_LOW);
  TEST_ASSERT_EQUAL_UINT8(2, (uint8_t)LineDrive::DRIVEN_HIGH);
}

// INT* and WAIT* are shared lines with pull-ups (docs/constraints.md,
// section 22): asserted by driving LOW, never driven HIGH. Their HIGH is the
// pin let go with its pull-up on. Every other line is driven as set.
void test_shared_lines_are_never_driven_high() {
  using SignalRules::PinSetting;
  TEST_ASSERT_TRUE(PinSetting::INPUT_PULLED_UP == SignalRules::pinSettingOf(HIGH_LEVEL, true));
  TEST_ASSERT_TRUE(PinSetting::OUTPUT_LOW == SignalRules::pinSettingOf(LOW_LEVEL, true));
  TEST_ASSERT_TRUE(PinSetting::INPUT_PLAIN == SignalRules::pinSettingOf(FLOATING, true));

  TEST_ASSERT_TRUE(PinSetting::OUTPUT_HIGH == SignalRules::pinSettingOf(HIGH_LEVEL, false));
  TEST_ASSERT_TRUE(PinSetting::OUTPUT_LOW == SignalRules::pinSettingOf(LOW_LEVEL, false));
  TEST_ASSERT_TRUE(PinSetting::INPUT_PLAIN == SignalRules::pinSettingOf(FLOATING, false));
}

void test_a_bus_cycles_through_six_patterns_and_back_to_floating() {
  const BusPattern order[] = {BusPattern::FLOATING, BusPattern::X00, BusPattern::X55,
                              BusPattern::XAA,      BusPattern::XFF, BusPattern::COUNT_UP};
  for (uint8_t i = 0; i < 6; i++) {
    TEST_ASSERT_EQUAL_UINT8(i, (uint8_t)order[i]);
    TEST_ASSERT_TRUE(order[(i + 1) % 6] == SignalRules::nextBusPattern(order[i]));
  }
}

void test_the_four_fixed_patterns() {
  TEST_ASSERT_EQUAL_HEX16(0x0000, SignalRules::staticPatternValue(BusPattern::X00));
  TEST_ASSERT_EQUAL_HEX16(0x5555, SignalRules::staticPatternValue(BusPattern::X55));
  TEST_ASSERT_EQUAL_HEX16(0xAAAA, SignalRules::staticPatternValue(BusPattern::XAA));
  TEST_ASSERT_EQUAL_HEX16(0xFFFF, SignalRules::staticPatternValue(BusPattern::XFF));
  // The data bus takes the low byte.
  TEST_ASSERT_EQUAL_HEX8(0x55, (uint8_t)SignalRules::staticPatternValue(BusPattern::X55));
  TEST_ASSERT_EQUAL_HEX8(0xAA, (uint8_t)SignalRules::staticPatternValue(BusPattern::XAA));
  // A bus that floats or counts has no fixed value.
  TEST_ASSERT_EQUAL_HEX16(0x0000, SignalRules::staticPatternValue(BusPattern::FLOATING));
  TEST_ASSERT_EQUAL_HEX16(0x0000, SignalRules::staticPatternValue(BusPattern::COUNT_UP));
  TEST_ASSERT_EQUAL_HEX16(0x0000, SignalRules::staticPatternValue((BusPattern)200));
  // Only those four are fixed.
  TEST_ASSERT_FALSE(SignalRules::isStaticPattern(BusPattern::FLOATING));
  TEST_ASSERT_TRUE(SignalRules::isStaticPattern(BusPattern::X00));
  TEST_ASSERT_TRUE(SignalRules::isStaticPattern(BusPattern::XFF));
  TEST_ASSERT_FALSE(SignalRules::isStaticPattern(BusPattern::COUNT_UP));
}

void test_count_periods() {
  const uint16_t expected[] = {1000, 5000, 10000, 30000, 60000};
  for (uint8_t i = 0; i < SignalRules::COUNT_PERIOD_COUNT; i++) {
    TEST_ASSERT_EQUAL_UINT16(expected[i], SignalRules::countPeriodMs(i));
    TEST_ASSERT_EQUAL_UINT8((i + 1) % 5, SignalRules::nextCountPeriod(i));
  }
  TEST_ASSERT_EQUAL_UINT16(1000, SignalRules::countPeriodMs(200));  // out of range: 1 s
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_count_is_plain_increment_without_write_strobe);
  RUN_TEST(test_count_skips_guarded_block_while_write_asserted);
  RUN_TEST(test_count_leaves_the_block_from_any_address_inside_it);
  RUN_TEST(test_full_sweep_with_write_asserted_never_presents_the_block);
  RUN_TEST(test_address_for_write_moves_only_guarded_addresses);
  RUN_TEST(test_static_patterns_are_outside_the_block);
  RUN_TEST(test_the_keyboard_fights_only_with_ras_low_and_data_driven);
  RUN_TEST(test_an_address_in_the_keyboard_window_moves_to_video_ram);
  RUN_TEST(test_without_either_condition_no_address_moves);
  RUN_TEST(test_both_guards_together_leave_neither_block);
  RUN_TEST(test_count_steps_over_the_keyboard_window_while_it_would_fight);
  RUN_TEST(test_full_sweep_with_both_guards_presents_neither_block);
  RUN_TEST(test_static_patterns_are_outside_the_keyboard_window);
  RUN_TEST(test_write_strobe_hazard_only_on_the_press_that_asserts_it);
  RUN_TEST(test_read_strobe_hazard_needs_a_driven_data_bus);
  RUN_TEST(test_data_hazard_only_when_leaving_floating_under_a_read_strobe);
  RUN_TEST(test_a_line_cycles_floating_low_high);
  RUN_TEST(test_shared_lines_are_never_driven_high);
  RUN_TEST(test_a_bus_cycles_through_six_patterns_and_back_to_floating);
  RUN_TEST(test_the_four_fixed_patterns);
  RUN_TEST(test_count_periods);
  return UNITY_END();
}
