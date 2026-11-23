// The two RAM chips of the board simulator, from their pins: a 2102 (video
// RAM) and a 4116 (main memory). What is checked here is what the data
// sheets say the chips do with the strobes the Model I gives them.
#include <stdint.h>
#include <unity.h>

#include "boardsim/MemoryChips.h"

using BoardSim::DynamicRam4116;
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
  return UNITY_END();
}
