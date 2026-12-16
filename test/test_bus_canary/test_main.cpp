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

// What the ROM reads at one takeover, for the retry policy's tests.
enum class Scene : uint8_t { GOOD, OTHER, SILENT, UNSTEADY };

// A takeover the retry policy (BusCanary::acquireTrusted()) asks: the
// canary on what the ROM reads at each takeover in turn, against what is
// known, and a count of what was asked.
struct Takeovers {
  Scene scenes[4];
  uint8_t refusedAt;  // the retake that is refused, 0 for none
  Known known;
  uint8_t at;  // the takeover that holds the bus
  uint8_t checks;
  uint8_t retakes;
  uint32_t writes;

  Verdict check() {
    checks++;
    switch (scenes[at]) {
      case Scene::GOOD: {
        Bus bus;
        return judged(bus);
      }
      case Scene::OTHER: {
        Bus bus;
        bus.flipInEveryByte(0x01);  // an output of the ROM held LOW, say
        return judged(bus);
      }
      case Scene::SILENT: {
        Bus bus;
        bus.fill(0xFF);
        return judged(bus);
      }
      default: {
        Unsteady bus;
        return judged(bus);
      }
    }
  }
  template <typename Io>
  Verdict judged(Io& bus) {
    const Verdict verdict = BusCanary::check(bus, known);
    writes += bus.writes;
    return verdict;
  }
  bool retake(uint8_t retry) {
    retakes++;
    TEST_ASSERT_EQUAL_UINT8(retakes, retry);  // counted from 1, as the log says
    if (retry == refusedAt) {
      return false;
    }
    at++;
    return true;
  }
};

// Takeovers that read `a`, then `b`, then `c`, with the canary learnt from a
// good one before when `learnt`.
Takeovers takeoversOf(bool learnt, Scene a, Scene b = Scene::GOOD, Scene c = Scene::GOOD) {
  Takeovers takeovers = {{a, b, c, Scene::GOOD}, 0, {false, 0}, 0, 0, 0, 0};
  if (learnt) {
    Bus bus;
    BusCanary::check(bus, takeovers.known);
  }
  return takeovers;
}

void assertTaken(BusCanary::Taken expected, BusCanary::Taken actual) {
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
  BusCanary::Tally tally = {0, 0, 0, 0, 0, 0};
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
  BusCanary::Tally tally = {0, 0, 0, 0, 0, 0};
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
  BusCanary::Tally tally = {0xFFFFFFFEUL, 0xFFFE, 0xFFFF, 0xFFFF, 0xFFFE, 0};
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

void test_a_takeover_the_canary_trusts_is_not_taken_again() {
  Takeovers takeovers = takeoversOf(true, Scene::GOOD);
  assertTaken(BusCanary::Taken::TRUSTED, BusCanary::acquireTrusted(takeovers, BusCanary::RETRIES));
  TEST_ASSERT_EQUAL_UINT8(0, takeovers.retakes);
  TEST_ASSERT_EQUAL_UINT8(1, takeovers.checks);

  // Nor one where no ROM answers: there is nothing to compare, as before.
  Takeovers silent = takeoversOf(false, Scene::SILENT);
  assertTaken(BusCanary::Taken::TRUSTED, BusCanary::acquireTrusted(silent, BusCanary::RETRIES));
  TEST_ASSERT_EQUAL_UINT8(0, silent.retakes);
}

void test_a_rom_that_reads_otherwise_at_two_takeovers_is_trusted_at_the_retry() {
  // CHANGED: the ROM reads otherwise than at the start, steadily. The next
  // takeover reads it the same way: two takeovers agree, and the test runs
  // as on a trusted bus.
  Takeovers takeovers = takeoversOf(true, Scene::OTHER, Scene::OTHER);
  assertTaken(BusCanary::Taken::TRUSTED, BusCanary::acquireTrusted(takeovers, BusCanary::RETRIES));
  TEST_ASSERT_EQUAL_UINT8(1, takeovers.retakes);
  TEST_ASSERT_EQUAL_UINT8(2, takeovers.checks);
}

void test_an_unsteady_takeover_is_trusted_when_the_next_one_agrees() {
  Takeovers takeovers = takeoversOf(true, Scene::UNSTEADY, Scene::GOOD);
  assertTaken(BusCanary::Taken::TRUSTED, BusCanary::acquireTrusted(takeovers, BusCanary::RETRIES));
  TEST_ASSERT_EQUAL_UINT8(1, takeovers.retakes);

  // And a bad first takeover, the good one after it: CHANGED, and the
  // retry reads what was known before - CHANGED again, then SAME.
  Takeovers back = takeoversOf(true, Scene::OTHER, Scene::GOOD, Scene::GOOD);
  assertTaken(BusCanary::Taken::TRUSTED, BusCanary::acquireTrusted(back, BusCanary::RETRIES));
  TEST_ASSERT_EQUAL_UINT8(2, back.retakes);
}

void test_a_canary_that_never_agrees_is_asked_three_times_and_not_trusted() {
  // A ROM gone silent, as the Model I switched off: silence is not
  // remembered, so every takeover is CHANGED. Two retries, not more: each
  // is one more roll of the dice of the TEST* flaw.
  Takeovers silent = takeoversOf(true, Scene::SILENT, Scene::SILENT, Scene::SILENT);
  assertTaken(BusCanary::Taken::UNTRUSTED, BusCanary::acquireTrusted(silent, BusCanary::RETRIES));
  TEST_ASSERT_EQUAL_UINT8(2, silent.retakes);
  TEST_ASSERT_EQUAL_UINT8(3, silent.checks);

  Takeovers unsteady = takeoversOf(true, Scene::UNSTEADY, Scene::UNSTEADY, Scene::UNSTEADY);
  assertTaken(BusCanary::Taken::UNTRUSTED, BusCanary::acquireTrusted(unsteady, BusCanary::RETRIES));
  TEST_ASSERT_EQUAL_UINT8(2, unsteady.retakes);
  TEST_ASSERT_EQUAL_UINT8(2, BusCanary::RETRIES);
}

void test_after_a_retry_only_same_is_trusted() {
  // Unsteady, and nothing known before: then one value everywhere. Alone
  // that is NO_ROM and runs as before; after a takeover that did not agree
  // it is no ROM known to answer.
  Takeovers takeovers = takeoversOf(false, Scene::UNSTEADY, Scene::SILENT, Scene::SILENT);
  assertTaken(BusCanary::Taken::UNTRUSTED,
              BusCanary::acquireTrusted(takeovers, BusCanary::RETRIES));
  TEST_ASSERT_EQUAL_UINT8(1, takeovers.retakes);  // NO_ROM is not tried again

  // Unsteady before anything was learnt, then steady: what reads then is
  // learnt, and trusted.
  Takeovers learns = takeoversOf(false, Scene::UNSTEADY, Scene::GOOD);
  assertTaken(BusCanary::Taken::TRUSTED, BusCanary::acquireTrusted(learns, BusCanary::RETRIES));
  TEST_ASSERT_TRUE(learns.known.valid);
}

void test_a_retake_that_is_refused_ends_it_with_no_bus() {
  Takeovers takeovers = takeoversOf(true, Scene::OTHER, Scene::OTHER);
  takeovers.refusedAt = 1;
  assertTaken(BusCanary::Taken::REFUSED, BusCanary::acquireTrusted(takeovers, BusCanary::RETRIES));
  TEST_ASSERT_EQUAL_UINT8(1, takeovers.checks);  // nothing asked of a bus not held

  Takeovers second = takeoversOf(true, Scene::SILENT, Scene::SILENT, Scene::SILENT);
  second.refusedAt = 2;
  assertTaken(BusCanary::Taken::REFUSED, BusCanary::acquireTrusted(second, BusCanary::RETRIES));
  TEST_ASSERT_EQUAL_UINT8(2, second.checks);
}

void test_without_retries_it_is_the_canary_as_before() {
  Takeovers takeovers = takeoversOf(true, Scene::OTHER, Scene::OTHER);
  assertTaken(BusCanary::Taken::UNTRUSTED, BusCanary::acquireTrusted(takeovers, 0));
  TEST_ASSERT_EQUAL_UINT8(0, takeovers.retakes);
}

void test_the_retries_write_nothing() {
  Takeovers takeovers = takeoversOf(true, Scene::SILENT, Scene::UNSTEADY, Scene::OTHER);
  BusCanary::acquireTrusted(takeovers, BusCanary::RETRIES);
  TEST_ASSERT_EQUAL_UINT8(3, takeovers.checks);
  TEST_ASSERT_EQUAL_UINT32(0, takeovers.writes);
}

void test_the_tally_counts_the_retries() {
  BusCanary::Tally tally = {0, 0, 0, 0, 0, 0};
  tally.retry();
  tally.retry();
  TEST_ASSERT_EQUAL_UINT16(2, tally.retried);
  tally.retried = 0xFFFF;
  tally.retry();
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, tally.retried);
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
  RUN_TEST(test_a_takeover_the_canary_trusts_is_not_taken_again);
  RUN_TEST(test_a_rom_that_reads_otherwise_at_two_takeovers_is_trusted_at_the_retry);
  RUN_TEST(test_an_unsteady_takeover_is_trusted_when_the_next_one_agrees);
  RUN_TEST(test_a_canary_that_never_agrees_is_asked_three_times_and_not_trusted);
  RUN_TEST(test_after_a_retry_only_same_is_trusted);
  RUN_TEST(test_a_retake_that_is_refused_ends_it_with_no_bus);
  RUN_TEST(test_without_retries_it_is_the_canary_as_before);
  RUN_TEST(test_the_retries_write_nothing);
  RUN_TEST(test_the_tally_counts_the_retries);
  return UNITY_END();
}
