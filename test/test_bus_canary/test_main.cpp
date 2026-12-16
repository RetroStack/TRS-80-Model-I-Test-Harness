// The takeover canary: the first 256 bytes of ROM, read whenever a test has
// taken the bus, and compared with what they were at earlier takeovers.
//
// ROM does not change. When it reads differently from one takeover to the
// next, or from one reading to the next within a takeover, what a test finds
// in that takeover says nothing about the chips it tests.
#include <stdint.h>
#include <unity.h>

#include "BusCanary.h"
#include "Model1Memory.h"
#include "ModelIo.h"

using BusCanary::Known;
using BusCanary::Reading;
using BusCanary::Verdict;

void setUp() {}
void tearDown() {}

namespace {

// The 256 bytes the canary reads, and a count of what is done to the bus.
struct Bus {
  uint8_t cells[256];
  uint32_t reads;
  uint32_t writes;
  uint16_t lowest;
  uint16_t highest;

  Bus() : reads(0), writes(0), lowest(0xFFFF), highest(0) {
    for (uint16_t address = 0; address < 256; address++) {
      cells[address] = (uint8_t)((address * 7) ^ (address >> 3));
    }
  }

  void fill(uint8_t value) {
    for (uint16_t address = 0; address < 256; address++) {
      cells[address] = value;
    }
  }
  void flipInEveryByte(uint8_t bits) {
    for (uint16_t address = 0; address < 256; address++) {
      cells[address] ^= bits;
    }
  }

  uint8_t read(uint16_t address) {
    reads++;
    lowest = address < lowest ? address : lowest;
    highest = address > highest ? address : highest;
    return cells[address & 0xFF];
  }
  void write(uint16_t, uint8_t) {
    writes++;
  }
};

// A bus that reads otherwise from its 257th read on: a data line goes from
// the second reading of a takeover on.
struct Unsteady : Bus {
  uint8_t read(uint16_t address) {
    const uint8_t value = Bus::read(address);
    return reads > 256 ? (uint8_t)(value ^ 0x80) : value;
  }
};

void assertVerdict(Verdict expected, Verdict actual) {
  TEST_ASSERT_EQUAL_UINT8((uint8_t)expected, (uint8_t)actual);
}

}  // namespace

void test_a_reading_is_the_first_256_bytes_read_once_and_nothing_written() {
  Bus bus;
  const Reading reading = BusCanary::read(bus);
  TEST_ASSERT_EQUAL_UINT32(256, bus.reads);
  TEST_ASSERT_EQUAL_UINT32(0, bus.writes);
  TEST_ASSERT_EQUAL_HEX16(0x0000, bus.lowest);
  TEST_ASSERT_EQUAL_HEX16(0x00FF, bus.highest);
  TEST_ASSERT_FALSE(reading.oneValue);

  // The same bytes give the same signature.
  Bus again;
  TEST_ASSERT_EQUAL_HEX16(reading.signature, BusCanary::read(again).signature);
}

void test_the_signature_is_a_crc16() {
  // The check value of CRC-16/XMODEM: the nine characters "123456789" give
  // 0x31C3.
  uint16_t signature = 0;
  const char* text = "123456789";
  for (uint8_t i = 0; i < 9; i++) {
    signature = BusCanary::step(signature, (uint8_t)text[i]);
  }
  TEST_ASSERT_EQUAL_HEX16(0x31C3, signature);

  // And a reading is that over the 256 bytes, in the order of their addresses.
  Bus bus;
  uint16_t expected = 0;
  for (uint16_t address = 0; address < 256; address++) {
    expected = BusCanary::step(expected, bus.cells[address]);
  }
  TEST_ASSERT_EQUAL_HEX16(expected, BusCanary::read(bus).signature);
}

void test_the_faults_a_sum_would_not_see_change_the_signature() {
  Bus good;
  const uint16_t signature = BusCanary::read(good).signature;

  // A data line that reads inverted, any of the eight: in these bytes as
  // many go up as down, and a sum - or a sum of rotated bytes - is the same.
  for (uint8_t line = 0; line < 8; line++) {
    Bus inverted;
    inverted.flipInEveryByte((uint8_t)(1 << line));
    TEST_ASSERT_NOT_EQUAL(signature, BusCanary::read(inverted).signature);
  }

  // Two bytes that changed places: an address line that does not come
  // through on its way.
  Bus swapped;
  const uint8_t kept = swapped.cells[0x10];
  swapped.cells[0x10] = swapped.cells[0x90];
  swapped.cells[0x90] = kept;
  TEST_ASSERT_NOT_EQUAL(signature, BusCanary::read(swapped).signature);

  // One bit in one byte.
  Bus oneBit;
  oneBit.cells[0x42] ^= 0x01;
  TEST_ASSERT_NOT_EQUAL(signature, BusCanary::read(oneBit).signature);
}

void test_one_value_everywhere_is_told_apart() {
  Bus bus;
  bus.fill(0xFF);
  TEST_ASSERT_TRUE(BusCanary::read(bus).oneValue);
  bus.fill(0x00);
  TEST_ASSERT_TRUE(BusCanary::read(bus).oneValue);
  bus.fill(0x3C);  // the last byte written, echoed: nothing answers either
  TEST_ASSERT_TRUE(BusCanary::read(bus).oneValue);
  bus.cells[200] = 0x3D;  // one byte that differs: something answers
  TEST_ASSERT_FALSE(BusCanary::read(bus).oneValue);
}

void test_the_first_reading_is_remembered_and_the_next_takeovers_agree() {
  Known known = {false, 0};
  Bus bus;
  assertVerdict(Verdict::SAME, BusCanary::check(bus, known));
  TEST_ASSERT_TRUE(known.valid);
  const uint16_t remembered = known.signature;
  assertVerdict(Verdict::SAME, BusCanary::check(bus, known));
  assertVerdict(Verdict::SAME, BusCanary::check(bus, known));
  TEST_ASSERT_EQUAL_HEX16(remembered, known.signature);
  TEST_ASSERT_TRUE(BusCanary::trustworthy(Verdict::SAME));
}

void test_a_takeover_that_reads_the_rom_differently_is_not_trusted() {
  Known known = {false, 0};
  Bus bus;
  BusCanary::check(bus, known);

  bus.flipInEveryByte(0x04);  // this time a data line does not come through
  const Verdict verdict = BusCanary::check(bus, known);
  assertVerdict(Verdict::CHANGED, verdict);
  TEST_ASSERT_FALSE(BusCanary::trustworthy(verdict));
}

void test_what_reads_now_is_what_the_next_takeover_is_compared_with() {
  // Which of the two was the bad one cannot be known. Had it been the first,
  // every later takeover would be flagged for ever: so one run is flagged,
  // and the next one that agrees with it is trusted again.
  Known known = {false, 0};
  Bus bus;
  bus.flipInEveryByte(0x04);
  BusCanary::check(bus, known);  // a bad first takeover
  bus.flipInEveryByte(0x04);     // and a good second one
  assertVerdict(Verdict::CHANGED, BusCanary::check(bus, known));
  assertVerdict(Verdict::SAME, BusCanary::check(bus, known));
}

void test_two_readings_in_one_takeover_that_differ_are_unstable() {
  Known known = {false, 0};
  Bus bus;
  BusCanary::check(bus, known);
  const uint16_t remembered = known.signature;

  const Reading first = BusCanary::read(bus);
  bus.flipInEveryByte(0x80);
  const Reading second = BusCanary::read(bus);
  const Verdict verdict = BusCanary::judge(known, first, second);
  assertVerdict(Verdict::UNSTABLE, verdict);
  TEST_ASSERT_FALSE(BusCanary::trustworthy(verdict));
  TEST_ASSERT_EQUAL_HEX16(remembered, known.signature);  // nothing is learned from it

  // Unstable from the first takeover on: nothing is remembered.
  Known none = {false, 0};
  assertVerdict(Verdict::UNSTABLE, BusCanary::judge(none, first, second));
  TEST_ASSERT_FALSE(none.valid);
}

void test_the_readings_handed_out_are_the_two_that_were_judged() {
  // The firmware logs both sides of what was compared (busCanaryAgrees()),
  // and reads them through check(): what is tested here is what it runs.
  Known known = {false, 0};
  Unsteady bus;
  Reading first;
  Reading second;
  assertVerdict(Verdict::UNSTABLE, BusCanary::check(bus, known, first, second));
  TEST_ASSERT_EQUAL_UINT32(512, bus.reads);
  TEST_ASSERT_FALSE(known.valid);

  Bus steady;
  TEST_ASSERT_EQUAL_HEX16(BusCanary::read(steady).signature, first.signature);
  steady.flipInEveryByte(0x80);
  TEST_ASSERT_EQUAL_HEX16(BusCanary::read(steady).signature, second.signature);
}

void test_a_machine_without_a_rom_that_answers_says_nothing_about_the_takeover() {
  // No ROM, or a dead one: there is nothing to compare, and the tests run as
  // they did before there was a canary.
  Known known = {false, 0};
  Bus bus;
  bus.fill(0xFF);
  const Verdict verdict = BusCanary::check(bus, known);
  assertVerdict(Verdict::NO_ROM, verdict);
  TEST_ASSERT_TRUE(BusCanary::trustworthy(verdict));
  TEST_ASSERT_FALSE(known.valid);
  assertVerdict(Verdict::NO_ROM, BusCanary::check(bus, known));
}

void test_a_rom_that_answered_before_and_is_silent_now_is_a_change() {
  // The Model I was switched off, or the cable came loose, since.
  Known known = {false, 0};
  Bus bus;
  BusCanary::check(bus, known);
  const uint16_t remembered = known.signature;

  Bus silent;
  silent.fill(0xFF);
  const Verdict verdict = BusCanary::check(silent, known);
  assertVerdict(Verdict::CHANGED, verdict);
  TEST_ASSERT_FALSE(BusCanary::trustworthy(verdict));
  // Silence is not remembered: when the ROM answers again as it did, that is
  // the same machine.
  TEST_ASSERT_EQUAL_HEX16(remembered, known.signature);
  assertVerdict(Verdict::SAME, BusCanary::check(bus, known));
}

void test_the_model_of_the_machine_reads_the_same_at_every_takeover() {
  Model1Memory memory(16);
  ModelIo io(memory);
  Known known = {false, 0};
  assertVerdict(Verdict::SAME, BusCanary::check(io, known));
  assertVerdict(Verdict::SAME, BusCanary::check(io, known));
  TEST_ASSERT_TRUE(known.valid);
}

void test_the_tally_counts_takeovers_and_refusals_apart() {
  // The report says how many rolls of the dice a session made: a refused
  // takeover is no takeover, and the raw ones are their own count.
  BusCanary::Tally tally = {0, 0, 0, 0, 0};
  tally.takeover(true);
  tally.takeover(true);
  tally.takeover(false);
  tally.rawTakeover();
  TEST_ASSERT_EQUAL_UINT32(2, tally.taken);
  TEST_ASSERT_EQUAL_UINT16(1, tally.refused);
  TEST_ASSERT_EQUAL_UINT16(1, tally.raw);
  TEST_ASSERT_EQUAL_UINT16(0, tally.canaryUnstable);
  TEST_ASSERT_EQUAL_UINT16(0, tally.canaryChanged);
}

void test_the_tally_counts_only_the_verdicts_that_distrust_a_takeover() {
  // Judged as the firmware judges them: a takeover that learns, one that
  // agrees, one that reads otherwise, one whose two readings differ.
  BusCanary::Tally tally = {0, 0, 0, 0, 0};
  Known known = {false, 0};
  Bus bus;
  tally.judged(BusCanary::check(bus, known));  // learnt: SAME
  tally.judged(BusCanary::check(bus, known));  // SAME
  bus.flipInEveryByte(0x04);
  tally.judged(BusCanary::check(bus, known));  // CHANGED
  Unsteady unsteady;
  tally.judged(BusCanary::check(unsteady, known));  // UNSTABLE
  Bus silent;
  silent.fill(0xFF);
  Known none = {false, 0};
  tally.judged(BusCanary::check(silent, none));  // NO_ROM: says nothing of the takeover
  TEST_ASSERT_EQUAL_UINT16(1, tally.canaryChanged);
  TEST_ASSERT_EQUAL_UINT16(1, tally.canaryUnstable);
  TEST_ASSERT_EQUAL_UINT32(0, tally.taken);
}

void test_a_count_stops_at_its_largest_value() {
  // Screen Mirror takes the bus twice a second for as long as it is open: a
  // count that wrapped would say a few where there were very many.
  BusCanary::Tally tally = {0xFFFFFFFEUL, 0xFFFE, 0xFFFF, 0xFFFF, 0xFFFE};
  tally.takeover(true);
  tally.takeover(true);
  tally.takeover(false);
  tally.takeover(false);
  tally.rawTakeover();
  tally.judged(Verdict::UNSTABLE);
  tally.judged(Verdict::CHANGED);
  tally.judged(Verdict::CHANGED);
  TEST_ASSERT_EQUAL_UINT32(0xFFFFFFFFUL, tally.taken);
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, tally.refused);
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, tally.raw);
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, tally.canaryUnstable);
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, tally.canaryChanged);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_reading_is_the_first_256_bytes_read_once_and_nothing_written);
  RUN_TEST(test_the_signature_is_a_crc16);
  RUN_TEST(test_the_faults_a_sum_would_not_see_change_the_signature);
  RUN_TEST(test_one_value_everywhere_is_told_apart);
  RUN_TEST(test_the_first_reading_is_remembered_and_the_next_takeovers_agree);
  RUN_TEST(test_a_takeover_that_reads_the_rom_differently_is_not_trusted);
  RUN_TEST(test_what_reads_now_is_what_the_next_takeover_is_compared_with);
  RUN_TEST(test_two_readings_in_one_takeover_that_differ_are_unstable);
  RUN_TEST(test_the_readings_handed_out_are_the_two_that_were_judged);
  RUN_TEST(test_a_machine_without_a_rom_that_answers_says_nothing_about_the_takeover);
  RUN_TEST(test_a_rom_that_answered_before_and_is_silent_now_is_a_change);
  RUN_TEST(test_the_model_of_the_machine_reads_the_same_at_every_takeover);
  RUN_TEST(test_the_tally_counts_takeovers_and_refusals_apart);
  RUN_TEST(test_the_tally_counts_only_the_verdicts_that_distrust_a_takeover);
  RUN_TEST(test_a_count_stops_at_its_largest_value);
  return UNITY_END();
}
