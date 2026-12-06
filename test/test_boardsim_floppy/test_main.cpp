// The model's floppy controller and motor one-shot (boardsim/FloppyChips.h),
// as EI Writes needs them: READY on status bit 7, BUSY until Force
// Interrupt, Force Interrupt with no condition raising no interrupt, and a
// retriggerable one-shot with the Expansion Interface's 2.97 s.
#include <boardsim/FloppyChips.h>
#include <stdint.h>
#include <unity.h>

void setUp() {}
void tearDown() {}

using BoardSim::FloppyController;
using BoardSim::Monostable123;

namespace {

// A write cycle: write enable low, then high, at a register.
void writeRegister(FloppyController& fdc, uint8_t address, uint8_t value, bool ready = false) {
  bool driving = false;
  fdc.step(true, 1, 0, address, value, false, ready, driving);
  fdc.step(true, 1, 1, address, value, false, ready, driving);
  fdc.step(false, 1, 1, address, value, false, ready, driving);
}

uint8_t readRegister(FloppyController& fdc, uint8_t address, bool ready = false) {
  bool driving = false;
  const uint8_t value = fdc.step(true, 0, 1, address, 0, false, ready, driving);
  TEST_ASSERT_TRUE(driving);
  fdc.step(false, 1, 1, address, 0, false, ready, driving);
  return value;
}

}  // namespace

// NOT READY follows the READY pin; BUSY is set until Force Interrupt.
void test_status_shows_ready_and_busy_until_force_interrupt() {
  FloppyController fdc;
  fdc.powerUp();
  TEST_ASSERT_EQUAL_HEX8(0x81, readRegister(fdc, 0, false));
  TEST_ASSERT_EQUAL_HEX8(0x01, readRegister(fdc, 0, true));
  writeRegister(fdc, 0, 0xD0);
  TEST_ASSERT_EQUAL_HEX8(0x80, readRegister(fdc, 0, false));
  TEST_ASSERT_EQUAL_HEX8(0x00, readRegister(fdc, 0, true));
}

// Force Interrupt with no condition takes a standing request away and
// raises none; another command leaves one standing.
void test_force_interrupt_raises_no_request_and_other_commands_do() {
  FloppyController fdc;
  fdc.powerUp();
  TEST_ASSERT_TRUE(fdc.interruptRequest);  // as after the restore it starts itself
  writeRegister(fdc, 0, 0xD0);
  TEST_ASSERT_FALSE(fdc.interruptRequest);
  writeRegister(fdc, 0, 0x00);  // Restore: "done" at once
  TEST_ASSERT_TRUE(fdc.interruptRequest);
  readRegister(fdc, 0);
  TEST_ASSERT_FALSE(fdc.interruptRequest);
}

// The three registers keep what is written, apart; master reset clears them.
void test_the_registers_keep_their_values_apart() {
  FloppyController fdc;
  fdc.powerUp();
  writeRegister(fdc, 1, 0x5A);
  writeRegister(fdc, 2, 0x15);
  writeRegister(fdc, 3, 0xA5);
  TEST_ASSERT_EQUAL_HEX8(0x5A, readRegister(fdc, 1));
  TEST_ASSERT_EQUAL_HEX8(0x15, readRegister(fdc, 2));
  TEST_ASSERT_EQUAL_HEX8(0xA5, readRegister(fdc, 3));
  bool driving = true;
  fdc.step(false, 1, 1, 0, 0, true, false, driving);
  TEST_ASSERT_FALSE(driving);
  TEST_ASSERT_EQUAL_HEX8(0x00, readRegister(fdc, 1));
}

// The value written is what the bus held while write enable was low: the
// buffers that bring it let go as write enable rises.
void test_a_write_takes_what_the_bus_held_while_write_enable_was_low() {
  FloppyController fdc;
  fdc.powerUp();
  bool driving = false;
  fdc.step(true, 1, 0, 1, 0x5A, false, false, driving);
  fdc.step(true, 1, 1, 1, 0x00, false, false, driving);  // the data gone as it rises
  TEST_ASSERT_EQUAL_HEX8(0x5A, readRegister(fdc, 1));
}

// Not selected, nothing is driven and nothing written.
void test_unselected_it_drives_nothing_and_takes_nothing() {
  FloppyController fdc;
  fdc.powerUp();
  bool driving = true;
  fdc.step(false, 0, 0, 1, 0x33, false, false, driving);
  TEST_ASSERT_FALSE(driving);
  fdc.step(false, 0, 1, 1, 0x33, false, false, driving);
  TEST_ASSERT_EQUAL_HEX8(0xFF, readRegister(fdc, 1));
}

// The Expansion Interface's motor timer: 200 kOhm and 33 uF, 2.97 s.
void test_the_period_comes_from_r_and_c() {
  const uint64_t period = BoardSim::monostablePeriodNs(200e3, 33e-6);
  TEST_ASSERT_TRUE(period > 2969000000ULL && period < 2971000000ULL);
  TEST_ASSERT_EQUAL_UINT32(1800, (uint32_t)BoardSim::monostablePeriodNs(20e3, 200e-12));
}

// A falls with B high: Q for the period; low before it comes and after.
void test_a_falling_a_starts_the_pulse_and_it_ends_on_time() {
  Monostable123 shot;
  shot.powerUp(1000);
  TEST_ASSERT_FALSE(shot.step(1, 1, 1, 0));
  TEST_ASSERT_TRUE(shot.step(0, 1, 1, 10));
  TEST_ASSERT_TRUE(shot.step(1, 1, 1, 500));
  TEST_ASSERT_TRUE(shot.q(1009));
  TEST_ASSERT_FALSE(shot.q(1010));
  TEST_ASSERT_FALSE(shot.step(1, 1, 1, 1200));
  TEST_ASSERT_EQUAL_UINT64(0, shot.until);
}

// Each trigger starts the period again: the motor runs on while the drive
// select is written.
void test_a_new_trigger_starts_the_period_again() {
  Monostable123 shot;
  shot.powerUp(1000);
  shot.step(1, 1, 1, 0);
  shot.step(0, 1, 1, 100);
  shot.step(1, 1, 1, 200);
  shot.step(0, 1, 1, 900);  // again, before it ended
  TEST_ASSERT_TRUE(shot.q(1500));
  TEST_ASSERT_FALSE(shot.q(1900));
}

// B rising with A low triggers too; CLR low holds Q low and ends a pulse.
void test_b_rising_triggers_and_clear_holds_it_low() {
  Monostable123 shot;
  shot.powerUp(1000);
  shot.step(0, 0, 1, 0);
  TEST_ASSERT_TRUE(shot.step(0, 1, 1, 10));
  TEST_ASSERT_FALSE(shot.step(0, 1, 0, 20));
  TEST_ASSERT_FALSE(shot.step(1, 1, 0, 30));
  TEST_ASSERT_FALSE(shot.step(0, 1, 0, 40));  // A falls, but CLR is low
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_status_shows_ready_and_busy_until_force_interrupt);
  RUN_TEST(test_force_interrupt_raises_no_request_and_other_commands_do);
  RUN_TEST(test_the_registers_keep_their_values_apart);
  RUN_TEST(test_a_write_takes_what_the_bus_held_while_write_enable_was_low);
  RUN_TEST(test_unselected_it_drives_nothing_and_takes_nothing);
  RUN_TEST(test_the_period_comes_from_r_and_c);
  RUN_TEST(test_a_falling_a_starts_the_pulse_and_it_ends_on_time);
  RUN_TEST(test_a_new_trigger_starts_the_period_again);
  RUN_TEST(test_b_rising_triggers_and_clear_holds_it_low);
  return UNITY_END();
}
