// The model's floppy controller and motor one-shot (boardsim/FloppyChips.h),
// as EI Writes needs them: READY on status bit 7, BUSY until Force
// Interrupt, Force Interrupt with no condition raising no interrupt, no edge
// in a first look, and a retriggerable one-shot with the periods the
// generated Expansion Interface gives it.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "boardsim/FloppyChips.h"
#include "boardsim/boards/BoardEi.h"

using BoardSim::FloppyController;
using BoardSim::Monostable123;

void setUp() {}
void tearDown() {}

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

// Whatever the pins are when the power comes on is no edge: the first step
// with the write strobe high, as after a write, writes nothing.
void test_the_controller_finds_no_edge_in_its_first_look() {
  FloppyController fdc;
  fdc.powerUp();
  bool driving = false;
  fdc.step(true, 1, 1, 1, 0x5A, false, false, driving);
  TEST_ASSERT_EQUAL_HEX8(0xFF, fdc.track);
}

// The period of each half of Z33 as gen_board.py wrote it into the
// Expansion Interface's board (param * 10^flags ns), from the netlist's
// resistor and capacitor: 0.45 R C. Half A, 20 kOhm and 200 pF: 1800 ns.
// Half B, the motor timer, 200 kOhm and 33 uF: 2.97 s, which the byte of
// the element's param holds as 30 * 10^8 ns, 3.00 s.
void test_the_periods_are_the_ones_the_board_was_generated_with() {
  int z33 = -1;
  for (size_t i = 0; i < BoardEi::DEF.partCount; i++) {
    z33 = strcmp(BoardEi::PARTS[i].ref, "Z33") == 0 ? (int)i : z33;
  }
  TEST_ASSERT_TRUE_MESSAGE(z33 >= 0, "Z33");
  uint64_t halfA = 0;
  uint64_t halfB = 0;
  for (size_t i = 0; i < BoardEi::DEF.elementCount; i++) {
    const BoardSim::ElementDef& element = BoardEi::ELEMENTS[i];
    if (element.kind != BoardSim::Kind::MONOSTABLE || element.part != z33) {
      continue;
    }
    uint64_t period = element.param;
    for (uint8_t f = 0; f < element.flags; f++) {
      period *= 10;
    }
    // Which half: its A input, pin 1 or pin 9.
    const uint8_t pinA = BoardEi::PINS[element.firstPin].number;
    TEST_ASSERT_TRUE_MESSAGE(pinA == 1 || pinA == 9, "a half of Z33 by its A input");
    if (pinA == 1) {
      halfA = period;
    } else {
      halfB = period;
    }
  }
  TEST_ASSERT_EQUAL_UINT64(1800, halfA);
  TEST_ASSERT_TRUE_MESSAGE(halfB >= 2940000000ULL && halfB <= 3000000000ULL, "the motor timer");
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

// Whatever A, B and CLR are when the power comes on is no edge: with A low
// and B and CLR high, as after a fall of A or a rise of B or CLR, the first
// step starts no pulse.
void test_the_one_shot_finds_no_edge_in_its_first_look() {
  Monostable123 shot;
  shot.powerUp(1000);
  TEST_ASSERT_FALSE(shot.step(0, 1, 1, 0));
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

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_status_shows_ready_and_busy_until_force_interrupt);
  RUN_TEST(test_force_interrupt_raises_no_request_and_other_commands_do);
  RUN_TEST(test_the_registers_keep_their_values_apart);
  RUN_TEST(test_a_write_takes_what_the_bus_held_while_write_enable_was_low);
  RUN_TEST(test_unselected_it_drives_nothing_and_takes_nothing);
  RUN_TEST(test_the_controller_finds_no_edge_in_its_first_look);
  RUN_TEST(test_the_periods_are_the_ones_the_board_was_generated_with);
  RUN_TEST(test_a_falling_a_starts_the_pulse_and_it_ends_on_time);
  RUN_TEST(test_a_new_trigger_starts_the_period_again);
  RUN_TEST(test_the_one_shot_finds_no_edge_in_its_first_look);
  RUN_TEST(test_b_rising_triggers_and_clear_holds_it_low);
  return UNITY_END();
}
