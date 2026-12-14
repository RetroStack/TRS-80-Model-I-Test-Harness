// HeldLines.h: which line a screen that takes the bus would drive although
// the last Bus Check found it held.
//
// Detection and the keyboard tester hold the address lines and the strobes;
// a RAM test drives the data lines at every write as well. What a Rev A
// holds by design is not held as far as this record is concerned: its owner
// keeps the start as it was.
#include <stdint.h>
#include <unity.h>

#include "HeldLines.h"

using HeldLines::Bus;
using HeldLines::Line;
using HeldLines::Record;

void setUp() {}
void tearDown() {}

namespace {

const uint16_t RAS = 1u << 0;
const uint16_t MUX = 1u << 1;
const uint16_t CAS = 1u << 2;
const uint16_t RD = 1u << 3;
const uint16_t WR = 1u << 4;
const uint16_t OUT = 1u << 6;
const uint16_t SYS_RES = 1u << 7;
const uint16_t INT_ACK = 1u << 8;
const uint16_t INT = 1u << 9;
const uint16_t TEST = 1u << 10;
const uint16_t WAIT = 1u << 11;

void assertLine(Bus bus, uint8_t index, Line line) {
  TEST_ASSERT_EQUAL_UINT8((uint8_t)bus, (uint8_t)line.bus);
  if (bus != Bus::NONE) {
    TEST_ASSERT_EQUAL_UINT8(index, line.index);
  }
}

}  // namespace

void test_nothing_held_is_nothing_driven() {
  const Record record = HeldLines::of(0, 0, 0, 0, 0, 0, false);
  assertLine(Bus::NONE, 0, HeldLines::drivenHeld(record, false));
  assertLine(Bus::NONE, 0, HeldLines::drivenHeld(record, true));
  assertLine(Bus::NONE, 0, HeldLines::drivenHeld(HeldLines::none(), true));
}

void test_an_address_line_held_either_way_is_driven_by_every_takeover() {
  // A12 stuck low, as a short to ground leaves it.
  const Record low = HeldLines::of(0, 1u << 12, 0, 0, 0, 0, false);
  assertLine(Bus::ADDRESS, 12, HeldLines::drivenHeld(low, false));
  assertLine(Bus::ADDRESS, 12, HeldLines::drivenHeld(low, true));
  // A3 stuck high.
  const Record high = HeldLines::of(1u << 3, 0, 0, 0, 0, 0, false);
  assertLine(Bus::ADDRESS, 3, HeldLines::drivenHeld(high, false));
}

void test_a_data_line_counts_only_for_a_screen_that_writes_memory() {
  // D3 stuck low: detection and the keyboard tester read the data bus and
  // write it only for a moment; a RAM test drives it at every write.
  const Record record = HeldLines::of(0, 0, 0, 1u << 3, 0, 0, false);
  assertLine(Bus::NONE, 0, HeldLines::drivenHeld(record, false));
  assertLine(Bus::DATA, 3, HeldLines::drivenHeld(record, true));
}

void test_only_the_strobes_count_among_the_control_lines() {
  // RD* and OUT* are driven by a takeover.
  assertLine(Bus::CONTROL, 3,
             HeldLines::drivenHeld(HeldLines::of(0, 0, 0, 0, RD, 0, false), false));
  assertLine(Bus::CONTROL, 6,
             HeldLines::drivenHeld(HeldLines::of(0, 0, 0, 0, 0, OUT, false), false));
  // SYS_RES*, INT_ACK*, INT*, TEST* and WAIT* are not: a takeover reads them,
  // leaves them to the library, or asks for TEST* itself.
  const Record notDriven = HeldLines::of(0, 0, 0, 0, SYS_RES | INT | WAIT, INT_ACK | TEST, false);
  assertLine(Bus::NONE, 0, HeldLines::drivenHeld(notDriven, true));
}

void test_what_a_rev_a_holds_is_not_counted() {
  // RAS* and CAS* high and MUX low: the Rev A pattern, set or not.
  const Record revA = HeldLines::of(0, 0, 0, 0, RAS | CAS, MUX, true);
  assertLine(Bus::NONE, 0, HeldLines::drivenHeld(revA, true));
  // The same three without the pattern - one held the other way, or the
  // pattern not seen - are three stuck strobes.
  const Record notRevA = HeldLines::of(0, 0, 0, 0, RAS | CAS, MUX, false);
  assertLine(Bus::CONTROL, 0, HeldLines::drivenHeld(notRevA, false));
  // Anything else held beside the pattern still counts.
  const Record revAAndRd = HeldLines::of(0, 0, 0, 0, RAS | CAS | RD, MUX, true);
  assertLine(Bus::CONTROL, 3, HeldLines::drivenHeld(revAAndRd, false));
}

// The record says whether the Bus Check saw what a Rev A holds, also where
// Board Rev is not set to Rev A: the Signal Generator's Walk all then leaves
// RAS*, CAS* and MUX alone. The mark is not a line, and drives nothing.
void test_the_record_says_whether_it_saw_a_rev_a() {
  TEST_ASSERT_FALSE(HeldLines::revASeen(HeldLines::none()));
  TEST_ASSERT_FALSE(HeldLines::revASeen(HeldLines::of(0, 0, 0, 0, RAS | CAS, MUX, false)));
  const Record revA = HeldLines::of(0, 0, 0, 0, RAS | CAS, MUX, true);
  TEST_ASSERT_TRUE(HeldLines::revASeen(revA));
  assertLine(Bus::NONE, 0, HeldLines::drivenHeld(revA, true));
  // Every control line held as well: the mark is beside them, not one of them.
  const Record everything = HeldLines::of(0, 0, 0, 0, 0x0FFF, 0, true);
  TEST_ASSERT_TRUE(HeldLines::revASeen(everything));
  TEST_ASSERT_FALSE(HeldLines::revASeen(HeldLines::of(0, 0, 0, 0, 0x0FFF, 0, false)));
}

// WR* held LOW makes every read at 37E0-37FF a write to the Expansion
// Interface (constraints, section 14): the record says so, and only of WR*
// held LOW. Held HIGH it writes nothing; another strobe held LOW is no
// write; and the mark is not a line, so the line a takeover would drive is
// still WR* itself.
void test_the_record_says_whether_wr_was_held_low() {
  TEST_ASSERT_FALSE(HeldLines::writeStrobeHeldLow(HeldLines::none()));
  const Record low = HeldLines::of(0, 0, 0, 0, 0, WR, false);
  TEST_ASSERT_TRUE(HeldLines::writeStrobeHeldLow(low));
  assertLine(Bus::CONTROL, 4, HeldLines::drivenHeld(low, false));
  TEST_ASSERT_FALSE(HeldLines::writeStrobeHeldLow(HeldLines::of(0, 0, 0, 0, WR, 0, false)));
  TEST_ASSERT_FALSE(HeldLines::writeStrobeHeldLow(HeldLines::of(0, 0, 0, 0, 0, RD | OUT, false)));
  TEST_ASSERT_FALSE(HeldLines::writeStrobeHeldLow(
      HeldLines::of(0xFFFF, 0xFFFF, 0xFF, 0xFF, 0x0FEF, 0x0FEF, false)));
  // Beside what a Rev A holds, both marks stand.
  const Record revA = HeldLines::of(0, 0, 0, 0, RAS | CAS, MUX | WR, true);
  TEST_ASSERT_TRUE(HeldLines::writeStrobeHeldLow(revA));
  TEST_ASSERT_TRUE(HeldLines::revASeen(revA));
  assertLine(Bus::CONTROL, 4, HeldLines::drivenHeld(revA, false));
  TEST_ASSERT_FALSE(HeldLines::revASeen(low));
}

// A takeover that drove a held line says so once a record (BusScope.cpp):
// the mark is kept beside the lines, changes neither the line a takeover
// would drive nor the other marks, and the next Bus Check's record starts
// without it.
void test_the_record_says_once_that_a_held_line_was_driven() {
  TEST_ASSERT_FALSE(HeldLines::drivenSaid(HeldLines::none()));
  const Record held = HeldLines::of(0, 1u << 12, 0, 0, 0, WR, true);
  TEST_ASSERT_FALSE(HeldLines::drivenSaid(held));
  const Record said = HeldLines::withDrivenSaid(held);
  TEST_ASSERT_TRUE(HeldLines::drivenSaid(said));
  assertLine(Bus::ADDRESS, 12, HeldLines::drivenHeld(said, false));
  TEST_ASSERT_TRUE(HeldLines::revASeen(said));
  TEST_ASSERT_TRUE(HeldLines::writeStrobeHeldLow(said));
  TEST_ASSERT_EQUAL_UINT16(held.address, said.address);
  TEST_ASSERT_EQUAL_UINT8(held.data, said.data);
  // A strobe alone: the mark is no strobe a takeover would drive.
  const Record strobe = HeldLines::withDrivenSaid(HeldLines::of(0, 0, 0, 0, 0, WR, false));
  assertLine(Bus::CONTROL, 4, HeldLines::drivenHeld(strobe, false));
  assertLine(Bus::NONE, 0,
             HeldLines::drivenHeld(HeldLines::withDrivenSaid(HeldLines::none()), true));
  // Said twice is said once; every line held and every mark set, still
  // none of them is taken for it.
  TEST_ASSERT_TRUE(HeldLines::drivenSaid(HeldLines::withDrivenSaid(said)));
  TEST_ASSERT_FALSE(
      HeldLines::drivenSaid(HeldLines::of(0xFFFF, 0xFFFF, 0xFF, 0xFF, 0x0FFF, 0x0FFF, true)));
  // A new Bus Check's record, for the same lines: not said yet.
  TEST_ASSERT_FALSE(HeldLines::drivenSaid(HeldLines::of(0, 1u << 12, 0, 0, 0, WR, true)));
}

void test_the_address_lines_are_named_before_the_strobes_and_the_data() {
  const Record record = HeldLines::of(0, 1u << 9, 0, 1u << 1, 0, RD, false);
  assertLine(Bus::ADDRESS, 9, HeldLines::drivenHeld(record, true));
  const Record noAddress = HeldLines::of(0, 0, 0, 1u << 1, 0, RD, false);
  assertLine(Bus::CONTROL, 3, HeldLines::drivenHeld(noAddress, true));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_nothing_held_is_nothing_driven);
  RUN_TEST(test_an_address_line_held_either_way_is_driven_by_every_takeover);
  RUN_TEST(test_a_data_line_counts_only_for_a_screen_that_writes_memory);
  RUN_TEST(test_only_the_strobes_count_among_the_control_lines);
  RUN_TEST(test_what_a_rev_a_holds_is_not_counted);
  RUN_TEST(test_the_record_says_whether_it_saw_a_rev_a);
  RUN_TEST(test_the_record_says_whether_wr_was_held_low);
  RUN_TEST(test_the_record_says_once_that_a_held_line_was_driven);
  RUN_TEST(test_the_address_lines_are_named_before_the_strobes_and_the_data);
  return UNITY_END();
}
