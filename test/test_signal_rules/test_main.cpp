// Rules the Signal Generator applies before it drives the bus.
//
// The binding rule under test (docs/constraints.md, section 14): the block
// 0x37E0-0x37FF must never be on the address bus while WR* is asserted. It
// holds the floppy controller's command register (0x37EC, mirrored at
// 0x37FC), the printer latch and the drive select, and the write strobe there
// is pure address decode - the address alone issues the command.
#include <stdint.h>
#include <stdio.h>
#include <unity.h>

#include "SignalRules.h"

using SignalRules::BusPattern;
using SignalRules::GeneratorLine;
using SignalRules::GeneratorSetting;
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

// A press on a row steps to the next value; these are the choices it makes.
// Only the press that takes WR* or OUT* from floating to LOW asserts it.
SignalHazard writeStrobePressHazard(LineDrive strobe) {
  return SignalRules::writeStrobeChoiceHazard(strobe, SignalRules::nextLineDrive(strobe));
}

SignalHazard readStrobePressHazard(LineDrive strobe, BusPattern data) {
  return SignalRules::readStrobeChoiceHazard(strobe, SignalRules::nextLineDrive(strobe), data);
}

SignalHazard dataPressHazard(BusPattern data, LineDrive read, LineDrive in) {
  return SignalRules::dataChoiceHazard(data, SignalRules::nextBusPattern(data), read, in);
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

void test_only_an_address_the_generator_drives_is_guarded() {
  // Set to Float, the address bus keeps its last value for the screen, and
  // nothing puts it on the bus: WR* or RAS* asserted moves nothing, and no
  // line says an address moved.
  TEST_ASSERT_FALSE(SignalRules::guardsAddress(BusPattern::FLOATING));
  for (uint8_t i = 0; i < SignalRules::BUS_PATTERN_COUNT; i++) {
    const BusPattern pattern = (BusPattern)i;
    char message[32];
    snprintf(message, sizeof(message), "pattern %u", (unsigned)i);
    TEST_ASSERT_EQUAL_MESSAGE(pattern != BusPattern::FLOATING, SignalRules::guardsAddress(pattern),
                              message);
  }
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
  TEST_ASSERT_TRUE(SignalHazard::WRITE_STROBE == writeStrobePressHazard(FLOATING));
  TEST_ASSERT_TRUE(SignalHazard::NONE == writeStrobePressHazard(LOW_LEVEL));
  TEST_ASSERT_TRUE(SignalHazard::NONE == writeStrobePressHazard(HIGH_LEVEL));
}

void test_read_strobe_hazard_needs_a_driven_data_bus() {
  // Asserting RD* or IN* makes the Model I drive the data bus. That is only
  // a conflict if the harness is driving it too.
  for (uint8_t i = 0; i < SignalRules::BUS_PATTERN_COUNT; i++) {
    const BusPattern dataMode = (BusPattern)i;
    const bool driven = dataMode != BusPattern::FLOATING;
    TEST_ASSERT_TRUE((driven ? SignalHazard::READ_CONTENTION : SignalHazard::NONE) ==
                     readStrobePressHazard(FLOATING, dataMode));
    TEST_ASSERT_TRUE(SignalHazard::NONE == readStrobePressHazard(LOW_LEVEL, dataMode));
    TEST_ASSERT_TRUE(SignalHazard::NONE == readStrobePressHazard(HIGH_LEVEL, dataMode));
  }
}

void test_data_hazard_only_when_leaving_floating_under_a_read_strobe() {
  // Floating -> driven while RD* or IN* is asserted starts the conflict.
  TEST_ASSERT_TRUE(SignalHazard::READ_CONTENTION ==
                   dataPressHazard(BusPattern::FLOATING, LOW_LEVEL, FLOATING));
  TEST_ASSERT_TRUE(SignalHazard::READ_CONTENTION ==
                   dataPressHazard(BusPattern::FLOATING, HIGH_LEVEL, LOW_LEVEL));
  // No read strobe asserted: nothing answers, nothing to fight.
  TEST_ASSERT_TRUE(SignalHazard::NONE == dataPressHazard(BusPattern::FLOATING, FLOATING, FLOATING));
  TEST_ASSERT_TRUE(SignalHazard::NONE ==
                   dataPressHazard(BusPattern::FLOATING, HIGH_LEVEL, HIGH_LEVEL));
  // Already driven: the conflict, if any, was confirmed when it began. The
  // last pattern leads back to floating, which ends it.
  for (uint8_t i = 1; i < SignalRules::BUS_PATTERN_COUNT; i++) {
    TEST_ASSERT_TRUE(SignalHazard::NONE == dataPressHazard((BusPattern)i, LOW_LEVEL, LOW_LEVEL));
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

void test_a_bus_cycles_through_its_patterns_and_back_to_floating() {
  const BusPattern order[] = {
      BusPattern::FLOATING,  BusPattern::X00,       BusPattern::X55,        BusPattern::XAA,
      BusPattern::XFF,       BusPattern::COUNT_UP,  BusPattern::WALK_ONE,   BusPattern::SWEEP_ONE,
      BusPattern::MULTI_ONE, BusPattern::WALK_ZERO, BusPattern::SWEEP_ZERO, BusPattern::MULTI_ZERO};
  TEST_ASSERT_EQUAL_UINT8(12, SignalRules::BUS_PATTERN_COUNT);
  for (uint8_t i = 0; i < 12; i++) {
    TEST_ASSERT_EQUAL_UINT8(i, (uint8_t)order[i]);
    TEST_ASSERT_TRUE(order[(i + 1) % 12] == SignalRules::nextBusPattern(order[i]));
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

// The steps a moving bus can take: three short ones for the oscilloscope,
// then the seconds there were before. A setting starts at 1 s, and an index
// out of the list means 1 s too.
void test_count_periods() {
  const uint16_t expected[] = {100, 250, 500, 1000, 5000, 10000, 30000, 60000};
  TEST_ASSERT_EQUAL_UINT8(8, SignalRules::COUNT_PERIOD_COUNT);
  for (uint8_t i = 0; i < SignalRules::COUNT_PERIOD_COUNT; i++) {
    TEST_ASSERT_EQUAL_UINT16(expected[i], SignalRules::countPeriodMs(i));
    TEST_ASSERT_EQUAL_UINT8(
        (i + 1) % 8, SignalRules::nextOption(SignalRules::GeneratorSetting::ADDRESS_STEP, i));
  }
  TEST_ASSERT_EQUAL_UINT16(1000, SignalRules::countPeriodMs(SignalRules::DEFAULT_COUNT_PERIOD));
  TEST_ASSERT_EQUAL_UINT16(1000, SignalRules::countPeriodMs(200));  // out of range: 1 s
}

// ---------------------------------------------------------------------------
// The settings as a list, and the hazard of choosing any option of one: a
// pop-up can go straight to a level a press reaches only through others.
// ---------------------------------------------------------------------------

namespace {

const GeneratorSetting ALL_SETTINGS[] = {
    GeneratorSetting::TEST,         GeneratorSetting::WALK_ALL, GeneratorSetting::ADDRESS,
    GeneratorSetting::ADDRESS_STEP, GeneratorSetting::DATA,     GeneratorSetting::DATA_STEP,
    GeneratorSetting::RAS,          GeneratorSetting::CAS,      GeneratorSetting::MUX,
    GeneratorSetting::RD,           GeneratorSetting::WR,       GeneratorSetting::IN,
    GeneratorSetting::OUT,          GeneratorSetting::WAIT,     GeneratorSetting::INT};

const LineDrive ALL_DRIVES[] = {FLOATING, LOW_LEVEL, HIGH_LEVEL};

bool isLineSetting(GeneratorSetting setting) {
  return (uint8_t)setting >= (uint8_t)GeneratorSetting::RAS;
}

GeneratorSetting settingOf(GeneratorLine line) {
  return (GeneratorSetting)((uint8_t)line + (uint8_t)GeneratorSetting::RAS);
}

}  // namespace

void test_the_settings_are_listed_in_menu_order() {
  TEST_ASSERT_EQUAL_UINT8(15, SignalRules::GENERATOR_SETTING_COUNT);
  for (uint8_t i = 0; i < SignalRules::GENERATOR_SETTING_COUNT; i++) {
    TEST_ASSERT_EQUAL_UINT8(i, (uint8_t)ALL_SETTINGS[i]);
  }
  // The lines come last, in GeneratorLine order, and map both ways.
  for (uint8_t i = 0; i < SignalRules::GENERATOR_LINE_COUNT; i++) {
    const GeneratorSetting setting = settingOf((GeneratorLine)i);
    TEST_ASSERT_TRUE(isLineSetting(setting));
    TEST_ASSERT_EQUAL_UINT8(i, (uint8_t)SignalRules::lineOf(setting));
  }
  TEST_ASSERT_EQUAL_UINT8(SignalRules::GENERATOR_SETTING_COUNT,
                          (uint8_t)GeneratorSetting::RAS + SignalRules::GENERATOR_LINE_COUNT);
  TEST_ASSERT_FALSE(isLineSetting(GeneratorSetting::DATA_STEP));
  TEST_ASSERT_TRUE(GeneratorSetting::INT == settingOf(GeneratorLine::INT));
}

void test_a_press_steps_through_each_settings_options() {
  TEST_ASSERT_EQUAL_UINT8(2, SignalRules::optionCount(GeneratorSetting::TEST));
  TEST_ASSERT_EQUAL_UINT8(2, SignalRules::optionCount(GeneratorSetting::WALK_ALL));
  TEST_ASSERT_EQUAL_UINT8(
      SignalRules::WALK_ALL_ON,
      SignalRules::nextOption(GeneratorSetting::WALK_ALL, SignalRules::WALK_ALL_OFF));
  TEST_ASSERT_EQUAL_UINT8(SignalRules::BUS_PATTERN_COUNT,
                          SignalRules::optionCount(GeneratorSetting::ADDRESS));
  TEST_ASSERT_EQUAL_UINT8(SignalRules::BUS_PATTERN_COUNT,
                          SignalRules::optionCount(GeneratorSetting::DATA));
  TEST_ASSERT_EQUAL_UINT8(SignalRules::COUNT_PERIOD_COUNT,
                          SignalRules::optionCount(GeneratorSetting::DATA_STEP));
  TEST_ASSERT_EQUAL_UINT8(SignalRules::LINE_DRIVE_COUNT,
                          SignalRules::optionCount(GeneratorSetting::WAIT));
  // The next option is what the rows stepped to before there was a list.
  for (uint8_t o = 0; o < SignalRules::BUS_PATTERN_COUNT; o++) {
    TEST_ASSERT_EQUAL_UINT8((uint8_t)SignalRules::nextBusPattern((BusPattern)o),
                            SignalRules::nextOption(GeneratorSetting::DATA, o));
  }
  for (uint8_t o = 0; o < SignalRules::LINE_DRIVE_COUNT; o++) {
    TEST_ASSERT_EQUAL_UINT8((uint8_t)SignalRules::nextLineDrive((LineDrive)o),
                            SignalRules::nextOption(GeneratorSetting::RAS, o));
  }
  TEST_ASSERT_EQUAL_UINT8(
      SignalRules::TEST_ASSERTED,
      SignalRules::nextOption(GeneratorSetting::TEST, SignalRules::TEST_RELEASED));
  TEST_ASSERT_EQUAL_UINT8(
      SignalRules::TEST_RELEASED,
      SignalRules::nextOption(GeneratorSetting::TEST, SignalRules::TEST_ASSERTED));
}

// LEFT takes the option before: one step back, and from the first to the
// last, never through the others - each of them a press would drive. A step
// back and the press after it come to where the setting was.
void test_left_steps_back_one_option() {
  for (uint8_t i = 0; i < SignalRules::GENERATOR_SETTING_COUNT; i++) {
    const GeneratorSetting s = ALL_SETTINGS[i];
    const uint8_t count = SignalRules::optionCount(s);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(count - 1), SignalRules::previousOption(s, 0));
    for (uint8_t o = 0; o < count; o++) {
      TEST_ASSERT_EQUAL_UINT8(o, SignalRules::nextOption(s, SignalRules::previousOption(s, o)));
      TEST_ASSERT_LESS_THAN_UINT8(count, SignalRules::previousOption(s, o));
    }
  }
  // Addr from Float to the last pattern, Multi0; a step from 1 s to 500 ms.
  TEST_ASSERT_EQUAL_UINT8(
      (uint8_t)BusPattern::MULTI_ZERO,
      SignalRules::previousOption(GeneratorSetting::ADDRESS, (uint8_t)BusPattern::FLOATING));
  TEST_ASSERT_EQUAL_UINT8(2, SignalRules::previousOption(GeneratorSetting::ADDRESS_STEP,
                                                         SignalRules::DEFAULT_COUNT_PERIOD));
}

// A step back asks as a step forward does: the data bus from Float to Multi0
// while RD* is LOW drives against the Model I's read.
void test_a_step_back_asks_as_a_step_forward() {
  const uint8_t from = (uint8_t)BusPattern::FLOATING;
  const uint8_t to = SignalRules::previousOption(GeneratorSetting::DATA, from);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)BusPattern::MULTI_ZERO, to);
  TEST_ASSERT_TRUE(SignalHazard::READ_CONTENTION ==
                   SignalRules::choiceHazard(GeneratorSetting::DATA, from, to, BusPattern::FLOATING,
                                             LOW_LEVEL, FLOATING, false));
  TEST_ASSERT_TRUE(SignalHazard::NONE == SignalRules::choiceHazard(GeneratorSetting::DATA, from, to,
                                                                   BusPattern::FLOATING, FLOATING,
                                                                   FLOATING, false));
  // WR* from Float back to HIGH asks nothing, from HIGH back to LOW asserts it.
  const uint8_t high = SignalRules::previousOption(GeneratorSetting::WR, (uint8_t)FLOATING);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)HIGH_LEVEL, high);
  TEST_ASSERT_TRUE(SignalHazard::NONE ==
                   SignalRules::choiceHazard(GeneratorSetting::WR, (uint8_t)FLOATING, high,
                                             BusPattern::FLOATING, FLOATING, FLOATING, false));
  const uint8_t low = SignalRules::previousOption(GeneratorSetting::WR, high);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)LOW_LEVEL, low);
  TEST_ASSERT_TRUE(SignalHazard::NONE != SignalRules::choiceHazard(GeneratorSetting::WR, high, low,
                                                                   BusPattern::FLOATING, FLOATING,
                                                                   FLOATING, false));
}

void test_what_can_be_set_with_and_without_the_bus() {
  for (uint8_t i = 0; i < SignalRules::GENERATOR_SETTING_COUNT; i++) {
    const GeneratorSetting s = ALL_SETTINGS[i];
    const bool always =
        s == GeneratorSetting::TEST || s == GeneratorSetting::WAIT || s == GeneratorSetting::INT;
    // Without the bus only TEST* and the two requests to the Z80; with it
    // everything, the steps too, before their bus moves.
    TEST_ASSERT_EQUAL(always, SignalRules::settingAvailable(s, false, false));
    TEST_ASSERT_TRUE(SignalRules::settingAvailable(s, true, false));
    // While Walk all runs it sets everything: only TEST*, Walk all itself
    // and its rate, the address step, can be changed.
    const bool duringWalk = s == GeneratorSetting::TEST || s == GeneratorSetting::WALK_ALL ||
                            s == GeneratorSetting::ADDRESS_STEP;
    TEST_ASSERT_EQUAL(duringWalk, SignalRules::settingAvailable(s, true, true));
  }
}

// The press hazards are the choice hazards of the next option: a menu row
// asks exactly when it asked before there was a pop-up. A Rev A changes
// nothing about the strobes and the data bus.
void test_a_press_asks_exactly_what_its_choice_asks() {
  for (uint8_t a = 0; a < 2; a++) {
    const bool revA = a == 1;
    for (uint8_t d = 0; d < SignalRules::BUS_PATTERN_COUNT; d++) {
      const BusPattern data = (BusPattern)d;
      for (uint8_t r = 0; r < 3; r++) {
        for (uint8_t n = 0; n < 3; n++) {
          const LineDrive rd = ALL_DRIVES[r];
          const LineDrive in = ALL_DRIVES[n];
          TEST_ASSERT_TRUE(
              dataPressHazard(data, rd, in) ==
              SignalRules::choiceHazard(GeneratorSetting::DATA, d,
                                        SignalRules::nextOption(GeneratorSetting::DATA, d), data,
                                        rd, in, revA));
          for (uint8_t f = 0; f < 3; f++) {
            const uint8_t from = (uint8_t)ALL_DRIVES[f];
            const uint8_t to = SignalRules::nextOption(GeneratorSetting::WR, from);
            TEST_ASSERT_TRUE(
                writeStrobePressHazard(ALL_DRIVES[f]) ==
                SignalRules::choiceHazard(GeneratorSetting::WR, from, to, data, rd, in, revA));
            TEST_ASSERT_TRUE(
                writeStrobePressHazard(ALL_DRIVES[f]) ==
                SignalRules::choiceHazard(GeneratorSetting::OUT, from, to, data, rd, in, revA));
            TEST_ASSERT_TRUE(
                readStrobePressHazard(ALL_DRIVES[f], data) ==
                SignalRules::choiceHazard(GeneratorSetting::RD, from, to, data, rd, in, revA));
            TEST_ASSERT_TRUE(
                readStrobePressHazard(ALL_DRIVES[f], data) ==
                SignalRules::choiceHazard(GeneratorSetting::IN, from, to, data, rd, in, revA));
          }
        }
      }
    }
  }
}

// A pop-up goes from HIGH to LOW in one choice. That asserts the strobe as
// much as floating to LOW does.
void test_a_write_strobe_asks_whenever_it_becomes_low() {
  TEST_ASSERT_TRUE(SignalHazard::WRITE_STROBE ==
                   SignalRules::writeStrobeChoiceHazard(HIGH_LEVEL, LOW_LEVEL));
  TEST_ASSERT_TRUE(SignalHazard::WRITE_STROBE ==
                   SignalRules::writeStrobeChoiceHazard(FLOATING, LOW_LEVEL));
  TEST_ASSERT_TRUE(SignalHazard::NONE ==
                   SignalRules::writeStrobeChoiceHazard(LOW_LEVEL, LOW_LEVEL));
  for (uint8_t f = 0; f < 3; f++) {
    TEST_ASSERT_TRUE(SignalHazard::NONE ==
                     SignalRules::writeStrobeChoiceHazard(ALL_DRIVES[f], HIGH_LEVEL));
    TEST_ASSERT_TRUE(SignalHazard::NONE ==
                     SignalRules::writeStrobeChoiceHazard(ALL_DRIVES[f], FLOATING));
  }
}

void test_a_read_strobe_asks_whenever_it_becomes_low_on_a_driven_bus() {
  TEST_ASSERT_TRUE(SignalHazard::READ_CONTENTION ==
                   SignalRules::readStrobeChoiceHazard(HIGH_LEVEL, LOW_LEVEL, BusPattern::XAA));
  TEST_ASSERT_TRUE(SignalHazard::NONE == SignalRules::readStrobeChoiceHazard(HIGH_LEVEL, LOW_LEVEL,
                                                                             BusPattern::FLOATING));
  TEST_ASSERT_TRUE(SignalHazard::NONE ==
                   SignalRules::readStrobeChoiceHazard(LOW_LEVEL, LOW_LEVEL, BusPattern::XAA));
  TEST_ASSERT_TRUE(SignalHazard::NONE ==
                   SignalRules::readStrobeChoiceHazard(LOW_LEVEL, HIGH_LEVEL, BusPattern::XAA));
}

// The data bus leaving floating for any pattern, under an asserted read
// strobe; never between two driven patterns, nor back to floating.
void test_the_data_bus_asks_when_it_leaves_floating_for_any_pattern() {
  for (uint8_t t = 1; t < SignalRules::BUS_PATTERN_COUNT; t++) {
    const BusPattern to = (BusPattern)t;
    TEST_ASSERT_TRUE(
        SignalHazard::READ_CONTENTION ==
        SignalRules::dataChoiceHazard(BusPattern::FLOATING, to, LOW_LEVEL, HIGH_LEVEL));
    TEST_ASSERT_TRUE(SignalHazard::READ_CONTENTION ==
                     SignalRules::dataChoiceHazard(BusPattern::FLOATING, to, FLOATING, LOW_LEVEL));
    TEST_ASSERT_TRUE(SignalHazard::NONE ==
                     SignalRules::dataChoiceHazard(BusPattern::FLOATING, to, HIGH_LEVEL, FLOATING));
    TEST_ASSERT_TRUE(SignalHazard::NONE ==
                     SignalRules::dataChoiceHazard(BusPattern::X00, to, LOW_LEVEL, LOW_LEVEL));
    TEST_ASSERT_TRUE(SignalHazard::NONE ==
                     SignalRules::dataChoiceHazard(to, BusPattern::FLOATING, LOW_LEVEL, LOW_LEVEL));
  }
}

// RAS*, CAS* and MUX never ask but on a Rev A (below).
void test_settings_that_cannot_start_a_conflict_never_ask() {
  const GeneratorSetting quiet[] = {GeneratorSetting::TEST,      GeneratorSetting::WALK_ALL,
                                    GeneratorSetting::ADDRESS,   GeneratorSetting::ADDRESS_STEP,
                                    GeneratorSetting::DATA_STEP, GeneratorSetting::RAS,
                                    GeneratorSetting::CAS,       GeneratorSetting::MUX,
                                    GeneratorSetting::WAIT,      GeneratorSetting::INT};
  for (uint8_t i = 0; i < sizeof(quiet) / sizeof(quiet[0]); i++) {
    for (uint8_t from = 0; from < SignalRules::optionCount(quiet[i]); from++) {
      for (uint8_t to = 0; to < SignalRules::optionCount(quiet[i]); to++) {
        TEST_ASSERT_TRUE(SignalHazard::NONE == SignalRules::choiceHazard(quiet[i], from, to,
                                                                         BusPattern::XFF, LOW_LEVEL,
                                                                         LOW_LEVEL, false));
      }
    }
  }
}

// A Rev A keeps driving RAS* and CAS* HIGH and MUX LOW while TEST* is held
// (docs/constraints.md, section 19). The other level, chosen from any other,
// asks: the harness and the board's buffer would drive the line against each
// other. The board's own level is two drivers that agree, Float leaves the
// line to the board, and a level already driven was asked about when it was
// chosen. Not a Rev A, nothing asks.
void test_a_rev_a_asks_before_its_own_lines_are_driven_against_it() {
  const SignalHazard ASKS = SignalHazard::BOARD_DRIVES;
  const SignalHazard NO = SignalHazard::NONE;
  // [from][to], FLOATING, LOW, HIGH.
  const SignalHazard strobe[3][3] = {{NO, ASKS, NO}, {NO, NO, NO}, {NO, ASKS, NO}};
  const SignalHazard mux[3][3] = {{NO, NO, ASKS}, {NO, NO, ASKS}, {NO, NO, NO}};
  const GeneratorSetting lines[] = {GeneratorSetting::RAS, GeneratorSetting::CAS,
                                    GeneratorSetting::MUX};
  for (uint8_t i = 0; i < 3; i++) {
    for (uint8_t f = 0; f < 3; f++) {
      for (uint8_t t = 0; t < 3; t++) {
        const uint8_t from = (uint8_t)ALL_DRIVES[f];
        const uint8_t to = (uint8_t)ALL_DRIVES[t];
        const SignalHazard expected = lines[i] == GeneratorSetting::MUX ? mux[f][t] : strobe[f][t];
        char what[48];
        snprintf(what, sizeof(what), "line %u from %u to %u", (unsigned)i, (unsigned)from,
                 (unsigned)to);
        TEST_ASSERT_TRUE_MESSAGE(
            expected == SignalRules::choiceHazard(lines[i], from, to, BusPattern::FLOATING,
                                                  FLOATING, FLOATING, true),
            what);
        TEST_ASSERT_TRUE_MESSAGE(
            NO == SignalRules::choiceHazard(lines[i], from, to, BusPattern::FLOATING, FLOATING,
                                            FLOATING, false),
            what);
      }
    }
  }
}

// On the menu a press steps Float, LOW, HIGH: on a Rev A the press that
// takes RAS* or CAS* from Float to LOW asks, and the one that takes MUX from
// LOW to HIGH.
void test_a_rev_a_asks_at_the_press_that_drives_against_it() {
  const GeneratorSetting strobes[] = {GeneratorSetting::RAS, GeneratorSetting::CAS};
  for (uint8_t i = 0; i < 2; i++) {
    const uint8_t low = SignalRules::nextOption(strobes[i], (uint8_t)FLOATING);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)LOW_LEVEL, low);
    TEST_ASSERT_TRUE(SignalHazard::BOARD_DRIVES ==
                     SignalRules::choiceHazard(strobes[i], (uint8_t)FLOATING, low,
                                               BusPattern::FLOATING, FLOATING, FLOATING, true));
    const uint8_t high = SignalRules::nextOption(strobes[i], low);
    TEST_ASSERT_TRUE(SignalHazard::NONE == SignalRules::choiceHazard(strobes[i], low, high,
                                                                     BusPattern::FLOATING, FLOATING,
                                                                     FLOATING, true));
  }
  const uint8_t low = SignalRules::nextOption(GeneratorSetting::MUX, (uint8_t)FLOATING);
  TEST_ASSERT_TRUE(SignalHazard::NONE ==
                   SignalRules::choiceHazard(GeneratorSetting::MUX, (uint8_t)FLOATING, low,
                                             BusPattern::FLOATING, FLOATING, FLOATING, true));
  const uint8_t high = SignalRules::nextOption(GeneratorSetting::MUX, low);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)HIGH_LEVEL, high);
  TEST_ASSERT_TRUE(SignalHazard::BOARD_DRIVES ==
                   SignalRules::choiceHazard(GeneratorSetting::MUX, low, high, BusPattern::FLOATING,
                                             FLOATING, FLOATING, true));
}

// The settings a Rev A does not drive ask on it as on any board.
void test_a_rev_a_changes_nothing_on_the_other_settings() {
  for (uint8_t s = 0; s < SignalRules::GENERATOR_SETTING_COUNT; s++) {
    const GeneratorSetting setting = (GeneratorSetting)s;
    if (setting == GeneratorSetting::RAS || setting == GeneratorSetting::CAS ||
        setting == GeneratorSetting::MUX) {
      continue;
    }
    for (uint8_t from = 0; from < SignalRules::optionCount(setting); from++) {
      for (uint8_t to = 0; to < SignalRules::optionCount(setting); to++) {
        for (uint8_t r = 0; r < 3; r++) {
          TEST_ASSERT_TRUE(SignalRules::choiceHazard(setting, from, to, BusPattern::XAA,
                                                     ALL_DRIVES[r], FLOATING, false) ==
                           SignalRules::choiceHazard(setting, from, to, BusPattern::XAA,
                                                     ALL_DRIVES[r], FLOATING, true));
          TEST_ASSERT_TRUE(SignalRules::choiceHazard(setting, from, to, BusPattern::FLOATING,
                                                     ALL_DRIVES[r], LOW_LEVEL, false) ==
                           SignalRules::choiceHazard(setting, from, to, BusPattern::FLOATING,
                                                     ALL_DRIVES[r], LOW_LEVEL, true));
        }
      }
    }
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
  RUN_TEST(test_the_keyboard_fights_only_with_ras_low_and_data_driven);
  RUN_TEST(test_an_address_in_the_keyboard_window_moves_to_video_ram);
  RUN_TEST(test_without_either_condition_no_address_moves);
  RUN_TEST(test_both_guards_together_leave_neither_block);
  RUN_TEST(test_only_an_address_the_generator_drives_is_guarded);
  RUN_TEST(test_count_steps_over_the_keyboard_window_while_it_would_fight);
  RUN_TEST(test_full_sweep_with_both_guards_presents_neither_block);
  RUN_TEST(test_static_patterns_are_outside_the_keyboard_window);
  RUN_TEST(test_write_strobe_hazard_only_on_the_press_that_asserts_it);
  RUN_TEST(test_read_strobe_hazard_needs_a_driven_data_bus);
  RUN_TEST(test_data_hazard_only_when_leaving_floating_under_a_read_strobe);
  RUN_TEST(test_a_line_cycles_floating_low_high);
  RUN_TEST(test_shared_lines_are_never_driven_high);
  RUN_TEST(test_a_bus_cycles_through_its_patterns_and_back_to_floating);
  RUN_TEST(test_the_four_fixed_patterns);
  RUN_TEST(test_count_periods);
  RUN_TEST(test_the_settings_are_listed_in_menu_order);
  RUN_TEST(test_a_press_steps_through_each_settings_options);
  RUN_TEST(test_left_steps_back_one_option);
  RUN_TEST(test_a_step_back_asks_as_a_step_forward);
  RUN_TEST(test_what_can_be_set_with_and_without_the_bus);
  RUN_TEST(test_a_press_asks_exactly_what_its_choice_asks);
  RUN_TEST(test_a_write_strobe_asks_whenever_it_becomes_low);
  RUN_TEST(test_a_read_strobe_asks_whenever_it_becomes_low_on_a_driven_bus);
  RUN_TEST(test_the_data_bus_asks_when_it_leaves_floating_for_any_pattern);
  RUN_TEST(test_settings_that_cannot_start_a_conflict_never_ask);
  RUN_TEST(test_a_rev_a_asks_before_its_own_lines_are_driven_against_it);
  RUN_TEST(test_a_rev_a_asks_at_the_press_that_drives_against_it);
  RUN_TEST(test_a_rev_a_changes_nothing_on_the_other_settings);
  return UNITY_END();
}
