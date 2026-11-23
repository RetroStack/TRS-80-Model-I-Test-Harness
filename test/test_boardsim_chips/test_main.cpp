// The chips of the board simulator that have a behaviour of their own, from
// their pins: a 2102 (video RAM), a 4116 (main memory), the two counters of
// the Expansion Interface's timer and its floppy controller. What is checked
// here is what the data sheets say the chips do with what they are given.
#include <stdint.h>
#include <unity.h>

#include "boardsim/CounterChips.h"
#include "boardsim/MemoryChips.h"

using BoardSim::Counter4518;
using BoardSim::Divider7490;
using BoardSim::DynamicRam4116;
using BoardSim::Fd1771;
using BoardSim::L0;
using BoardSim::L1;
using BoardSim::Level;
using BoardSim::LZ;
using BoardSim::StaticRam2102;

void setUp() {}
void tearDown() {}

namespace {

// A bit that depends on every address line, so that a cell read at a wrong
// address shows.
uint8_t patternBit(uint16_t cell) {
  uint8_t parity = 0;
  for (uint8_t i = 0; i < 14; i++) {
    parity = (uint8_t)(parity ^ ((cell >> i) & 1));
  }
  return (uint8_t)(parity ^ ((cell % 3) == 0 ? 1 : 0));
}

// A 4116 with its pins: every change of a pin is a step, as in the simulator.
struct Dram {
  Dram() : address(0), write(1), ras(1), cas(1), dataIn(0), out(LZ) {
    chip.powerUp(1);
  }
  void step() {
    out = chip.step(address, write, ras, cas, dataIn);
  }
  void setRas(uint8_t level) {
    ras = level;
    step();
  }
  void setCas(uint8_t level) {
    cas = level;
    step();
  }
  void setWrite(uint8_t level) {
    write = level;
    step();
  }
  void setAddress(uint8_t value) {
    address = value;
    step();
  }
  // Write line low before CAS* (as the Model I and the harness do), or after.
  void writeCell(uint8_t row, uint8_t column, uint8_t bit, bool late = false) {
    dataIn = bit;
    setAddress(row);
    setRas(0);
    setAddress(column);
    if (!late) {
      setWrite(0);
    }
    setCas(0);
    if (late) {
      setWrite(0);
    }
    setWrite(1);
    setCas(1);
    setRas(1);
  }
  Level readCell(uint8_t row, uint8_t column) {
    setAddress(row);
    setRas(0);
    setAddress(column);
    setCas(0);
    const Level value = out;
    setCas(1);
    setRas(1);
    return value;
  }

  DynamicRam4116 chip;
  uint8_t address;
  uint8_t write;
  uint8_t ras;
  uint8_t cas;
  uint8_t dataIn;
  Level out;
};

}  // namespace

// ---------------------------------------------------------------------------
// 2102
// ---------------------------------------------------------------------------

void test_a_2102_keeps_every_cell_apart() {
  StaticRam2102 chip;
  chip.powerUp(1);
  for (uint16_t cell = 0; cell < 1024; cell++) {
    chip.step(cell, true, true, patternBit(cell));
  }
  for (uint16_t cell = 0; cell < 1024; cell++) {
    TEST_ASSERT_EQUAL(patternBit(cell) ? L1 : L0, chip.step(cell, true, false, 0));
  }
}

void test_a_2102_drives_only_while_enabled() {
  StaticRam2102 chip;
  chip.powerUp(1);
  chip.step(5, true, true, 1);
  TEST_ASSERT_EQUAL(LZ, chip.step(5, false, false, 0));
  TEST_ASSERT_EQUAL(L1, chip.step(5, true, false, 0));
}

void test_a_2102_writes_only_while_enabled() {
  StaticRam2102 chip;
  chip.powerUp(1);
  chip.step(5, true, true, 1);
  chip.step(5, false, true, 0);  // the write line alone
  TEST_ASSERT_EQUAL(L1, chip.step(5, true, false, 0));
}

void test_a_2102_does_not_come_up_all_zero_or_all_one() {
  StaticRam2102 chip;
  chip.powerUp(7);
  uint16_t ones = 0;
  for (uint16_t cell = 0; cell < 1024; cell++) {
    ones = (uint16_t)(ones + (chip.step(cell, true, false, 0) == L1 ? 1 : 0));
  }
  TEST_ASSERT_TRUE(ones > 256 && ones < 768);
}

// ---------------------------------------------------------------------------
// 4116
// ---------------------------------------------------------------------------

void test_a_4116_keeps_every_cell_apart() {
  Dram dram;
  for (uint16_t cell = 0; cell < 16384; cell++) {
    dram.writeCell((uint8_t)(cell >> 7), (uint8_t)(cell & 0x7F), patternBit(cell));
  }
  for (uint16_t cell = 0; cell < 16384; cell++) {
    TEST_ASSERT_EQUAL(patternBit(cell) ? L1 : L0,
                      dram.readCell((uint8_t)(cell >> 7), (uint8_t)(cell & 0x7F)));
  }
}

void test_a_4116_puts_data_out_only_between_the_cas_edges() {
  Dram dram;
  dram.writeCell(3, 4, 1);
  dram.setAddress(3);
  dram.setRas(0);
  TEST_ASSERT_EQUAL(LZ, dram.out);  // a row alone reads nothing
  dram.setAddress(4);
  dram.setCas(0);
  TEST_ASSERT_EQUAL(L1, dram.out);
  dram.setCas(1);
  TEST_ASSERT_EQUAL(LZ, dram.out);
  dram.setRas(1);
}

void test_a_4116_write_does_not_put_data_out() {
  // The write line low when CAS* falls: an "early write". The output stays
  // off, which is why the Model I can tie data in and data out to one bus.
  Dram dram;
  dram.dataIn = 1;
  dram.setAddress(9);
  dram.setRas(0);
  dram.setWrite(0);
  dram.setCas(0);
  TEST_ASSERT_EQUAL(LZ, dram.out);
  dram.setWrite(1);
  dram.setCas(1);
  dram.setRas(1);
  TEST_ASSERT_EQUAL(L1, dram.readCell(9, 9));
}

void test_a_4116_write_with_the_write_line_late() {
  Dram dram;
  dram.writeCell(10, 20, 0);
  dram.writeCell(10, 20, 1, true);
  TEST_ASSERT_EQUAL(L1, dram.readCell(10, 20));
  dram.writeCell(10, 20, 0, true);
  TEST_ASSERT_EQUAL(L0, dram.readCell(10, 20));
}

void test_a_4116_refresh_changes_nothing() {
  Dram dram;
  dram.writeCell(1, 2, 1);
  dram.writeCell(0x7F, 0x7F, 0);
  // RAS* alone, on every row, with the write line low and the other data.
  dram.dataIn = 0;
  dram.setWrite(0);
  for (uint8_t row = 0; row < 128; row++) {
    dram.setAddress(row);
    dram.setRas(0);
    dram.setRas(1);
  }
  dram.setWrite(1);
  TEST_ASSERT_EQUAL(L1, dram.readCell(1, 2));
  TEST_ASSERT_EQUAL(L0, dram.readCell(0x7F, 0x7F));
}

void test_a_4116_ignores_cas_without_ras() {
  Dram dram;
  dram.writeCell(1, 2, 1);
  dram.dataIn = 0;
  dram.setAddress(2);
  dram.setWrite(0);
  dram.setCas(0);
  TEST_ASSERT_EQUAL(LZ, dram.out);  // nothing is read
  dram.setCas(1);
  dram.setWrite(1);
  TEST_ASSERT_EQUAL(L1, dram.readCell(1, 2));  // and nothing was written
}

void test_a_4116_takes_the_row_when_ras_falls_and_not_later() {
  // The address changes to the column while RAS* is low: the row is the one
  // that was there on the falling edge.
  Dram dram;
  dram.writeCell(5, 6, 1);
  dram.writeCell(6, 6, 0);
  dram.setAddress(5);
  dram.setRas(0);
  dram.setAddress(6);
  dram.setCas(0);
  TEST_ASSERT_EQUAL(L1, dram.out);  // row 5, column 6
  dram.setCas(1);
  dram.setRas(1);
}

// ---------------------------------------------------------------------------
// 7490
// ---------------------------------------------------------------------------

namespace {

// A 7490 with Q0 wired to the second clock, as a decade counter is.
struct Decade {
  Decade() : q(0) {
    chip.powerUp(0);
    q = chip.step(1, 0, true, false);  // through its reset, to a known count
    q = chip.step(1, (uint8_t)(q & 1), false, false);
  }
  // One period of the input clock.
  void clock() {
    q = chip.step(0, (uint8_t)(q & 1), false, false);
    q = chip.step(0, (uint8_t)(q & 1), false, false);  // Q0 has moved: the second clock sees it
    q = chip.step(1, (uint8_t)(q & 1), false, false);
  }
  Divider7490 chip;
  uint8_t q;
};

}  // namespace

void test_a_7490_divides_by_two_and_then_by_five() {
  Decade decade;
  TEST_ASSERT_EQUAL_HEX8(0x0, decade.q);
  // Q0 turns over with every clock; Q3 is high for two clocks in ten.
  const uint8_t expected[10] = {0x1, 0x2, 0x3, 0x4, 0x5, 0x6, 0x7, 0x8, 0x9, 0x0};
  for (uint8_t round = 0; round < 2; round++) {
    for (uint8_t i = 0; i < 10; i++) {
      decade.clock();
      TEST_ASSERT_EQUAL_HEX8(expected[i], decade.q);
    }
  }
}

void test_a_7490_counts_on_the_falling_edge_only() {
  Divider7490 chip;
  chip.powerUp(0);
  uint8_t q = chip.step(1, 1, true, false);
  q = chip.step(1, 1, false, false);
  TEST_ASSERT_EQUAL_HEX8(0x0, q);
  q = chip.step(0, 1, false, false);  // falls: counts
  TEST_ASSERT_EQUAL_HEX8(0x1, q);
  q = chip.step(1, 1, false, false);  // rises: nothing
  TEST_ASSERT_EQUAL_HEX8(0x1, q);
  q = chip.step(1, 0, false, false);  // the other clock falls: the fives count
  TEST_ASSERT_EQUAL_HEX8(0x3, q);
}

void test_a_7490_set_to_nine_wins_over_reset() {
  Divider7490 chip;
  chip.powerUp(3);
  TEST_ASSERT_EQUAL_HEX8(0x0, chip.step(1, 1, true, false));
  TEST_ASSERT_EQUAL_HEX8(0x9, chip.step(1, 1, false, true));
  TEST_ASSERT_EQUAL_HEX8(0x9, chip.step(1, 1, true, true));
}

void test_a_7490_finds_no_edge_in_its_first_look() {
  // Whatever the clocks are when the power comes on is not a clock edge.
  Divider7490 chip;
  chip.powerUp(0);
  const uint8_t before = chip.step(0, 0, false, false);
  TEST_ASSERT_EQUAL_HEX8(before, chip.step(0, 0, false, false));
}

// ---------------------------------------------------------------------------
// 4518
// ---------------------------------------------------------------------------

void test_a_4518_counts_ten_on_its_clock_while_enabled() {
  Counter4518 chip;
  chip.powerUp(0);
  TEST_ASSERT_EQUAL_UINT8(0, chip.step(0, 1, true));
  TEST_ASSERT_EQUAL_UINT8(0, chip.step(0, 1, false));
  for (uint8_t i = 1; i <= 12; i++) {
    TEST_ASSERT_EQUAL_UINT8(i % 10, chip.step(1, 1, false));  // rising: counts
    TEST_ASSERT_EQUAL_UINT8(i % 10, chip.step(0, 1, false));  // falling: nothing
  }
  // Not enabled: the clock does nothing. (The enable is taken away while
  // the clock is high; while it is low that would be a count of its own.)
  TEST_ASSERT_EQUAL_UINT8(3, chip.step(1, 1, false));
  TEST_ASSERT_EQUAL_UINT8(3, chip.step(1, 0, false));
  TEST_ASSERT_EQUAL_UINT8(3, chip.step(0, 0, false));
  TEST_ASSERT_EQUAL_UINT8(3, chip.step(1, 0, false));
}

void test_a_4518_counts_on_its_enable_falling_while_the_clock_is_low() {
  // How the timer chain uses it: clock grounded, the stage before on enable.
  Counter4518 chip;
  chip.powerUp(0);
  chip.step(0, 1, true);
  for (uint8_t i = 1; i <= 10; i++) {
    TEST_ASSERT_EQUAL_UINT8((i - 1) % 10, chip.step(0, 1, false));  // rising: nothing
    TEST_ASSERT_EQUAL_UINT8(i % 10, chip.step(0, 0, false));        // falling: counts
  }
}

void test_a_4518_q4_falls_once_in_ten_counts() {
  // Q4 is what clocks the next stage: high at 8 and 9, so it falls once per
  // round - a division by ten.
  Counter4518 chip;
  chip.powerUp(0);
  chip.step(0, 0, true);
  uint8_t falls = 0;
  uint8_t last = 0;
  for (uint8_t i = 0; i < 30; i++) {
    chip.step(0, 1, false);
    const uint8_t q4 = (uint8_t)((chip.step(0, 0, false) >> 3) & 1);
    falls = (uint8_t)(falls + ((last == 1 && q4 == 0) ? 1 : 0));
    last = q4;
  }
  TEST_ASSERT_EQUAL_UINT8(3, falls);
}

// ---------------------------------------------------------------------------
// FD1771, as far as it is modelled
// ---------------------------------------------------------------------------

void test_an_fd1771_reads_its_four_registers_while_selected_and_read() {
  Fd1771 chip;
  chip.powerUp();
  bool driving = true;
  chip.step(true, 1, 1, 0, 0, false, driving);
  TEST_ASSERT_FALSE(driving);  // no strobe
  chip.step(false, 0, 1, 0, 0, false, driving);
  TEST_ASSERT_FALSE(driving);  // not selected
  TEST_ASSERT_EQUAL_HEX8(Fd1771::STATUS_NOT_READY, chip.step(true, 0, 1, 0, 0, false, driving));
  TEST_ASSERT_TRUE(driving);
  TEST_ASSERT_EQUAL_HEX8(0xFF, chip.step(true, 0, 1, 1, 0, false, driving));  // track
  TEST_ASSERT_EQUAL_HEX8(0x01, chip.step(true, 0, 1, 2, 0, false, driving));  // sector
}

void test_an_fd1771_takes_a_write_when_the_strobe_ends() {
  Fd1771 chip;
  chip.powerUp();
  bool driving = false;
  chip.step(true, 1, 0, 2, 0x12, false, driving);  // write strobe on, sector register
  TEST_ASSERT_EQUAL_HEX8(0x01, chip.registers[2]);
  chip.step(true, 1, 1, 2, 0x34, false, driving);  // strobe ends: what is there now
  TEST_ASSERT_EQUAL_HEX8(0x34, chip.registers[2]);
}

void test_an_fd1771_interrupt_request_goes_with_a_status_read_only() {
  Fd1771 chip;
  chip.powerUp();
  bool driving = false;
  TEST_ASSERT_TRUE(chip.interruptRequest);      // it comes up asking
  chip.step(true, 0, 1, 1, 0, false, driving);  // the track register: no
  TEST_ASSERT_TRUE(chip.interruptRequest);
  chip.step(true, 0, 1, 0, 0, false, driving);  // the status register: yes
  TEST_ASSERT_FALSE(chip.interruptRequest);
  // A command: over at once, and it asks again.
  chip.step(true, 1, 0, 0, 0xD0, false, driving);
  chip.step(true, 1, 1, 0, 0xD0, false, driving);
  TEST_ASSERT_TRUE(chip.interruptRequest);
}

void test_an_fd1771_master_reset_clears_it() {
  Fd1771 chip;
  chip.powerUp();
  bool driving = true;
  chip.step(true, 0, 1, 1, 0, true, driving);
  TEST_ASSERT_FALSE(driving);
  TEST_ASSERT_FALSE(chip.interruptRequest);
  TEST_ASSERT_EQUAL_HEX8(0x00, chip.registers[1]);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_2102_keeps_every_cell_apart);
  RUN_TEST(test_a_2102_drives_only_while_enabled);
  RUN_TEST(test_a_2102_writes_only_while_enabled);
  RUN_TEST(test_a_2102_does_not_come_up_all_zero_or_all_one);
  RUN_TEST(test_a_4116_keeps_every_cell_apart);
  RUN_TEST(test_a_4116_puts_data_out_only_between_the_cas_edges);
  RUN_TEST(test_a_4116_write_does_not_put_data_out);
  RUN_TEST(test_a_4116_write_with_the_write_line_late);
  RUN_TEST(test_a_4116_refresh_changes_nothing);
  RUN_TEST(test_a_4116_ignores_cas_without_ras);
  RUN_TEST(test_a_4116_takes_the_row_when_ras_falls_and_not_later);
  RUN_TEST(test_a_7490_divides_by_two_and_then_by_five);
  RUN_TEST(test_a_7490_counts_on_the_falling_edge_only);
  RUN_TEST(test_a_7490_set_to_nine_wins_over_reset);
  RUN_TEST(test_a_7490_finds_no_edge_in_its_first_look);
  RUN_TEST(test_a_4518_counts_ten_on_its_clock_while_enabled);
  RUN_TEST(test_a_4518_counts_on_its_enable_falling_while_the_clock_is_low);
  RUN_TEST(test_a_4518_q4_falls_once_in_ten_counts);
  RUN_TEST(test_an_fd1771_reads_its_four_registers_while_selected_and_read);
  RUN_TEST(test_an_fd1771_takes_a_write_when_the_strobe_ends);
  RUN_TEST(test_an_fd1771_interrupt_request_goes_with_a_status_read_only);
  RUN_TEST(test_an_fd1771_master_reset_clears_it);
  return UNITY_END();
}
