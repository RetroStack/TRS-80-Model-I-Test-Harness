// The clock's aliases at 37E1-37E3 (EiAliases.h) on a fake interface: a
// latch the clock sets every 25 ms and any read of its group clears. An
// interface that decodes A0 or A1 there, or none at all, does not answer as
// 37E0 does. One whose clock ticks on its own, between two reads, still does.
#include <stdint.h>
#include <unity.h>

#include "EiAliases.h"

void setUp() {}
void tearDown() {}

namespace {

struct FakeInterface {
  uint32_t now;          // ms
  uint32_t cleared;      // when a read last cleared the latch
  uint8_t bus;           // what a read nobody answers returns: the last value
  uint16_t decodedMask;  // the low address bits the group decodes (0: none)
  bool present;

  FakeInterface() : now(0), cleared(0), bus(0x00), decodedMask(0), present(true) {}

  void pause(uint32_t ms) {
    now += ms;
  }
  uint8_t read(uint16_t address) {
    const bool inGroup = (address & 0xFFF0) == 0x37E0 && (address & 0x000C) == 0;
    if (present && inGroup && (address & decodedMask) == 0) {
      const bool set = now - cleared >= 25;
      cleared = now;
      bus = set ? 0x80 : 0x00;
    }
    return bus;
  }
};

// The latch as the interface's netlist has it (docs/reference/
// expansion-interface.md, "Latch semantics"): a 40 Hz edge every 25 ms,
// whatever is read, sets it; one that falls during a read's strobe is lost;
// the end of a read clears it. Time in microseconds: the harness takes 30
// before each read, and a read's strobe 2. `lateTicks` counts the ticks that
// set the latch again between two reads with no pause between them.
struct TickingInterface {
  static const uint32_t PERIOD_US = 25000;
  static const uint32_t GAP_US = 30;
  static const uint32_t READ_US = 2;
  uint32_t now;
  uint32_t nextTick;
  bool asked;
  bool paused;
  uint8_t reads;
  uint8_t lateTicks;

  explicit TickingInterface(uint32_t firstTick)
      : now(0), nextTick(firstTick), asked(false), paused(false), reads(0), lateTicks(0) {}

  void advance(uint32_t until) {
    while (nextTick <= until) {
      if (!paused && !asked && reads != 0) {
        lateTicks++;
      }
      asked = true;
      nextTick += PERIOD_US;
    }
    now = until;
  }
  void pause(uint32_t ms) {
    paused = true;
    advance(now + ms * 1000);
  }
  uint8_t read(uint16_t) {
    advance(now + GAP_US);
    paused = false;
    const uint8_t value = asked ? 0x80 : 0x00;
    while (nextTick < now + READ_US) {
      nextTick += PERIOD_US;  // fell during the strobe: lost
    }
    now += READ_US;
    asked = false;
    reads++;
    return value;
  }
};

}  // namespace

void test_each_alias_answers_as_37e0_on_a_stock_interface() {
  FakeInterface ei;
  TEST_ASSERT_EQUAL_HEX8(EiAliases::ALL, EiAliases::check(ei));
}

void test_an_interface_that_decodes_a0_answers_only_at_37e2() {
  FakeInterface ei;
  ei.decodedMask = 0x0001;
  TEST_ASSERT_EQUAL_HEX8(0x02, EiAliases::check(ei));
}

// check() pauses 30 ms before each alias and reads it twice. With no tick
// between reads, 37E3's first read ends at 2 * (30,000 + 2 * 32) + 30,000 +
// 32 = 90,160 us and its second begins at 90,190: a tick at 90,175 falls
// between them and sets the bit again. The clock's first tick is three
// periods earlier. EI Check reaches the aliases at nearly the same phase of
// the clock every run, so on a machine whose timing puts a tick there the
// alias would read "No" every time. Asked once more, it answers, and that
// third read is the only one added.
void test_an_alias_whose_clock_ticks_between_its_two_reads_still_answers() {
  TickingInterface ei(90175 - 3 * TickingInterface::PERIOD_US);
  TEST_ASSERT_EQUAL_HEX8(EiAliases::ALL, EiAliases::check(ei));
  TEST_ASSERT_EQUAL_UINT8(1, ei.lateTicks);
  TEST_ASSERT_EQUAL_UINT8(7, ei.reads);
}

// Wherever the clock's ticks fall, each alias answers, and a read is added
// only for a tick that fell between the two reads of an alias.
void test_each_alias_answers_at_every_phase_of_the_clock() {
  for (uint32_t firstTick = 0; firstTick < TickingInterface::PERIOD_US; firstTick++) {
    TickingInterface ei(firstTick);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(EiAliases::ALL, EiAliases::check(ei),
                                   "each alias must answer at every phase of the clock");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(6 + ei.lateTicks, ei.reads,
                                    "a third read only after a tick between two");
  }
}

void test_a_bus_nobody_drives_never_answers_however_it_floats() {
  FakeInterface absent;
  absent.present = false;
  absent.bus = 0x80;
  TEST_ASSERT_EQUAL_HEX8(0x00, EiAliases::check(absent));
  absent.bus = 0x00;
  TEST_ASSERT_EQUAL_HEX8(0x00, EiAliases::check(absent));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_each_alias_answers_as_37e0_on_a_stock_interface);
  RUN_TEST(test_an_interface_that_decodes_a0_answers_only_at_37e2);
  RUN_TEST(test_an_alias_whose_clock_ticks_between_its_two_reads_still_answers);
  RUN_TEST(test_each_alias_answers_at_every_phase_of_the_clock);
  RUN_TEST(test_a_bus_nobody_drives_never_answers_however_it_floats);
  return UNITY_END();
}
