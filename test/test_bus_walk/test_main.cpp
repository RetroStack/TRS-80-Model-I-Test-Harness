// The Signal Generator's walking patterns (BusWalk.h), and the rules they
// keep on the address bus: no write cycle at 37E0-37FF, where the address
// alone issues a command to the Expansion Interface, and no address in the
// keyboard's 3800-3BFF while RAS* is asserted and the data bus is driven
// (docs/constraints.md, sections 14 and 24).
#include <stdint.h>
#include <unity.h>

#include "BusWalk.h"
#include "SignalRules.h"

using SignalRules::BusPattern;

void setUp() {}
void tearDown() {}

namespace {

const BusPattern WALKS[] = {BusPattern::WALK_ONE,  BusPattern::SWEEP_ONE,  BusPattern::MULTI_ONE,
                            BusPattern::WALK_ZERO, BusPattern::SWEEP_ZERO, BusPattern::MULTI_ZERO};
const uint8_t WALK_COUNT = sizeof(WALKS) / sizeof(WALKS[0]);

bool inLatchBlock(uint32_t address) {
  return address >= 0x37E0 && address <= 0x37FF;
}

bool inKeyboardWindow(uint32_t address) {
  return address >= 0x3800 && address <= 0x3BFF;
}

// What the rules forbid on the address bus.
bool blocked(uint16_t address, bool writeAsserted, bool keyboardFights) {
  return (writeAsserted && inLatchBlock(address)) || (keyboardFights && inKeyboardWindow(address));
}

void expectLap(BusPattern pattern, uint8_t bits, const uint16_t* expected, uint8_t count) {
  TEST_ASSERT_EQUAL_UINT8(count, BusWalk::lapLength(pattern, bits));
  for (uint8_t i = 0; i < count; i++) {
    TEST_ASSERT_EQUAL_HEX16(expected[i], BusWalk::value(pattern, bits, i));
  }
  // Past the lap it starts again.
  TEST_ASSERT_EQUAL_HEX16(expected[0], BusWalk::value(pattern, bits, count));
  TEST_ASSERT_EQUAL_UINT8(0, BusWalk::next(pattern, bits, (uint8_t)(count - 1)));
}

}  // namespace

// The six walks come after the counter, so the values the log has always
// printed keep their meaning; each of them moves.
void test_the_walks_follow_the_counter_and_move() {
  TEST_ASSERT_EQUAL_UINT8(12, SignalRules::BUS_PATTERN_COUNT);
  for (uint8_t i = 0; i < WALK_COUNT; i++) {
    TEST_ASSERT_EQUAL_UINT8(6 + i, (uint8_t)WALKS[i]);
    TEST_ASSERT_TRUE(BusWalk::isWalk(WALKS[i]));
    TEST_ASSERT_TRUE(SignalRules::isMovingPattern(WALKS[i]));
    TEST_ASSERT_FALSE(SignalRules::isStaticPattern(WALKS[i]));
    TEST_ASSERT_EQUAL(i >= 3, BusWalk::walksZero(WALKS[i]));
  }
  TEST_ASSERT_TRUE(SignalRules::isMovingPattern(BusPattern::COUNT_UP));
  TEST_ASSERT_FALSE(BusWalk::isWalk(BusPattern::COUNT_UP));
  TEST_ASSERT_FALSE(SignalRules::isMovingPattern(BusPattern::XFF));
  TEST_ASSERT_FALSE(SignalRules::isMovingPattern(BusPattern::FLOATING));
  // A press on the last walk leads back to floating.
  TEST_ASSERT_TRUE(BusPattern::FLOATING == SignalRules::nextBusPattern(BusPattern::MULTI_ZERO));
  TEST_ASSERT_TRUE(BusPattern::WALK_ONE == SignalRules::nextBusPattern(BusPattern::COUNT_UP));
}

void test_walk_moves_one_line_up_and_starts_again() {
  const uint16_t data[] = {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80};
  expectLap(BusPattern::WALK_ONE, BusWalk::DATA_BITS, data, 8);
  TEST_ASSERT_EQUAL_UINT8(16, BusWalk::lapLength(BusPattern::WALK_ONE, BusWalk::ADDRESS_BITS));
  for (uint8_t i = 0; i < 16; i++) {
    TEST_ASSERT_EQUAL_HEX16((uint16_t)(1u << i),
                            BusWalk::value(BusPattern::WALK_ONE, BusWalk::ADDRESS_BITS, i));
  }
}

// Up to the top and back down, without the jump from the top line to the
// lowest: the top and the lowest line once, every other line twice.
void test_sweep_goes_up_and_back_down() {
  const uint16_t data[] = {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40,
                           0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02};
  expectLap(BusPattern::SWEEP_ONE, BusWalk::DATA_BITS, data, 14);
  TEST_ASSERT_EQUAL_UINT8(30, BusWalk::lapLength(BusPattern::SWEEP_ONE, BusWalk::ADDRESS_BITS));
  TEST_ASSERT_EQUAL_HEX16(0x8000, BusWalk::value(BusPattern::SWEEP_ONE, BusWalk::ADDRESS_BITS, 15));
  TEST_ASSERT_EQUAL_HEX16(0x4000, BusWalk::value(BusPattern::SWEEP_ONE, BusWalk::ADDRESS_BITS, 16));
  TEST_ASSERT_EQUAL_HEX16(0x0002, BusWalk::value(BusPattern::SWEEP_ONE, BusWalk::ADDRESS_BITS, 29));
  // Each step moves the line by one: no jump anywhere, the wrap included.
  for (uint8_t i = 0; i < 30; i++) {
    const uint16_t now = BusWalk::value(BusPattern::SWEEP_ONE, BusWalk::ADDRESS_BITS, i);
    const uint16_t after = BusWalk::value(BusPattern::SWEEP_ONE, BusWalk::ADDRESS_BITS,
                                          BusWalk::next(BusPattern::SWEEP_ONE, 16, i));
    TEST_ASSERT_TRUE(after == (uint16_t)(now << 1) || after == (uint16_t)(now >> 1));
  }
}

// One line, every second line, then 2, 3, ... lines together, each group
// slid from the lowest line to the highest without wrapping.
void test_multi_runs_its_phases() {
  const uint16_t data[] = {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80,  // one line
                           0x55, 0xAA,                                      // every second
                           0x03, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xC0,        // two
                           0x07, 0x0E, 0x1C, 0x38, 0x70, 0xE0,              // three
                           0x0F, 0x1E, 0x3C, 0x78, 0xF0,                    // four
                           0x1F, 0x3E, 0x7C, 0xF8,                          // five
                           0x3F, 0x7E, 0xFC,                                // six
                           0x7F, 0xFE};                                     // seven
  expectLap(BusPattern::MULTI_ONE, BusWalk::DATA_BITS, data, 37);
}

void test_multi_on_the_address_bus() {
  const BusPattern multi = BusPattern::MULTI_ONE;
  TEST_ASSERT_EQUAL_UINT8(137, BusWalk::lapLength(multi, BusWalk::ADDRESS_BITS));
  TEST_ASSERT_EQUAL_HEX16(0x8000, BusWalk::value(multi, BusWalk::ADDRESS_BITS, 15));
  TEST_ASSERT_EQUAL_HEX16(0x5555, BusWalk::value(multi, BusWalk::ADDRESS_BITS, 16));
  TEST_ASSERT_EQUAL_HEX16(0xAAAA, BusWalk::value(multi, BusWalk::ADDRESS_BITS, 17));
  TEST_ASSERT_EQUAL_HEX16(0x0003, BusWalk::value(multi, BusWalk::ADDRESS_BITS, 18));
  TEST_ASSERT_EQUAL_HEX16(0xC000, BusWalk::value(multi, BusWalk::ADDRESS_BITS, 32));
  TEST_ASSERT_EQUAL_HEX16(0x0007, BusWalk::value(multi, BusWalk::ADDRESS_BITS, 33));
  TEST_ASSERT_EQUAL_HEX16(0x7FFF, BusWalk::value(multi, BusWalk::ADDRESS_BITS, 135));
  TEST_ASSERT_EQUAL_HEX16(0xFFFE, BusWalk::value(multi, BusWalk::ADDRESS_BITS, 136));
  // Every group is lines next to each other, of the width its phase says.
  uint8_t position = 18;
  for (uint8_t width = 2; width < 16; width++) {
    for (uint8_t first = 0; first + width <= 16; first++) {
      TEST_ASSERT_EQUAL_HEX16(BusWalk::linesAt(width, first),
                              BusWalk::value(multi, BusWalk::ADDRESS_BITS, position));
      position++;
    }
  }
  TEST_ASSERT_EQUAL_UINT8(137, position);
}

// The zero walks are the one walks inverted, on the lines the bus has.
void test_the_zero_walks_are_the_one_walks_inverted() {
  const uint8_t widths[] = {BusWalk::DATA_BITS, BusWalk::ADDRESS_BITS};
  for (uint8_t w = 0; w < 2; w++) {
    const uint8_t bits = widths[w];
    for (uint8_t kind = 0; kind < 3; kind++) {
      const BusPattern ones = WALKS[kind];
      const BusPattern zeros = WALKS[kind + 3];
      TEST_ASSERT_EQUAL_UINT8(BusWalk::lapLength(ones, bits), BusWalk::lapLength(zeros, bits));
      for (uint8_t i = 0; i < BusWalk::lapLength(ones, bits); i++) {
        TEST_ASSERT_EQUAL_HEX16(BusWalk::allLines(bits) & (uint16_t)~BusWalk::value(ones, bits, i),
                                BusWalk::value(zeros, bits, i));
      }
    }
  }
  TEST_ASSERT_EQUAL_HEX16(0xFE, BusWalk::value(BusPattern::WALK_ZERO, BusWalk::DATA_BITS, 0));
  TEST_ASSERT_EQUAL_HEX16(0x7FFF, BusWalk::value(BusPattern::WALK_ZERO, BusWalk::ADDRESS_BITS, 15));
}

// A whole lap of every walk under every combination of the two rules: no
// blocked value is ever on the bus, every value of the lap the rules allow
// is, and the lap comes back to where it began.
void test_a_lap_under_the_rules_shows_every_allowed_value_and_no_other() {
  for (uint8_t i = 0; i < WALK_COUNT; i++) {
    const BusPattern pattern = WALKS[i];
    const uint8_t lap = BusWalk::lapLength(pattern, BusWalk::ADDRESS_BITS);
    for (uint8_t rules = 0; rules < 4; rules++) {
      const bool write = (rules & 1) != 0;
      const bool keyboard = (rules & 2) != 0;
      bool seen[137] = {false};
      const uint8_t start = BusWalk::allowedAddressPosition(pattern, 0, write, keyboard);
      uint8_t position = start;
      uint16_t steps = 0;
      do {
        const uint16_t address = BusWalk::value(pattern, BusWalk::ADDRESS_BITS, position);
        TEST_ASSERT_FALSE(blocked(address, write, keyboard));
        seen[position] = true;
        position = BusWalk::nextAddressPosition(pattern, position, write, keyboard);
        steps++;
      } while (position != start && steps <= lap);
      TEST_ASSERT_TRUE(steps <= lap);
      for (uint8_t p = 0; p < lap; p++) {
        const uint16_t address = BusWalk::value(pattern, BusWalk::ADDRESS_BITS, p);
        TEST_ASSERT_EQUAL(!blocked(address, write, keyboard), seen[p]);
      }
    }
  }
}

// The one value any walk ever leaves out: Multi's three lines at A11-A13,
// 3800, the keyboard's first address, while the keyboard would fight.
void test_only_3800_is_ever_left_out() {
  for (uint8_t i = 0; i < WALK_COUNT; i++) {
    const BusPattern pattern = WALKS[i];
    for (uint8_t p = 0; p < BusWalk::lapLength(pattern, BusWalk::ADDRESS_BITS); p++) {
      const uint16_t address = BusWalk::value(pattern, BusWalk::ADDRESS_BITS, p);
      const bool leftOut = blocked(address, true, true);
      TEST_ASSERT_EQUAL(pattern == BusPattern::MULTI_ONE && address == 0x3800, leftOut);
    }
  }
  // Under the write rule alone nothing is left out.
  TEST_ASSERT_EQUAL_UINT8(20,
                          BusWalk::allowedAddressPosition(BusPattern::MULTI_ONE, 20, true, false));
}

// The library writes the low byte of the address first. Between two steps
// of a walk the bus shows the old high byte with the new low byte for a
// moment; that mix has to be allowed as well, as has the other one.
void test_no_mix_of_two_steps_is_blocked() {
  for (uint8_t i = 0; i < WALK_COUNT; i++) {
    const BusPattern pattern = WALKS[i];
    for (uint8_t rules = 0; rules < 4; rules++) {
      const bool write = (rules & 1) != 0;
      const bool keyboard = (rules & 2) != 0;
      uint8_t position = BusWalk::allowedAddressPosition(pattern, 0, write, keyboard);
      for (uint8_t s = 0; s < BusWalk::lapLength(pattern, BusWalk::ADDRESS_BITS); s++) {
        const uint8_t after = BusWalk::nextAddressPosition(pattern, position, write, keyboard);
        const uint16_t from = BusWalk::value(pattern, BusWalk::ADDRESS_BITS, position);
        const uint16_t to = BusWalk::value(pattern, BusWalk::ADDRESS_BITS, after);
        TEST_ASSERT_FALSE(blocked((uint16_t)((from & 0xFF00) | (to & 0x00FF)), write, keyboard));
        TEST_ASSERT_FALSE(blocked((uint16_t)((to & 0xFF00) | (from & 0x00FF)), write, keyboard));
        position = after;
      }
    }
  }
}

// Any move from one allowed address to another, as a pop-up can choose one:
// written as the library writes it, low byte first, no address on the way
// is blocked, and the bus ends where it was sent.
void test_any_move_goes_by_allowed_addresses_only() {
  const uint8_t highs[] = {0x00, 0x36, 0x37, 0x38, 0x3B, 0x3C, 0x7F, 0xFF};
  const uint8_t lows[] = {0x00, 0x12, 0x7F, 0xDF, 0xE0, 0xFE, 0xFF};
  uint32_t detours = 0;
  for (uint8_t rules = 0; rules < 4; rules++) {
    const bool write = (rules & 1) != 0;
    const bool keyboard = (rules & 2) != 0;
    for (uint8_t h = 0; h < sizeof(highs); h++) {
      for (uint8_t l = 0; l < sizeof(lows); l++) {
        const uint16_t from = (uint16_t)((highs[h] << 8) | lows[l]);
        if (blocked(from, write, keyboard)) {
          continue;  // the bus is never there
        }
        for (uint32_t to = 0; to <= 0xFFFF; to++) {
          if (blocked((uint16_t)to, write, keyboard)) {
            continue;
          }
          uint16_t path[3];
          const uint8_t n = SignalRules::addressPath(from, (uint16_t)to, write, keyboard, path);
          TEST_ASSERT_TRUE(n == 1 || n == 3);
          detours += n == 3 ? 1 : 0;
          uint16_t bus = from;
          for (uint8_t k = 0; k < n; k++) {
            const uint16_t mixed = (uint16_t)((bus & 0xFF00) | (path[k] & 0x00FF));
            if (blocked(mixed, write, keyboard) || blocked(path[k], write, keyboard)) {
              TEST_FAIL_MESSAGE("a blocked address on the way");
            }
            bus = path[k];
          }
          TEST_ASSERT_EQUAL_HEX16((uint16_t)to, bus);
        }
      }
    }
  }
  // The way round is taken only where it is needed - and it is needed.
  TEST_ASSERT_TRUE(detours > 0);
  uint16_t path[3];
  TEST_ASSERT_EQUAL_UINT8(3, SignalRules::addressPath(0x3712, 0xFFFE, true, false, path));
  TEST_ASSERT_EQUAL_HEX16(0x3700, path[0]);
  TEST_ASSERT_EQUAL_HEX16(0x0000, path[1]);
  TEST_ASSERT_EQUAL_HEX16(0xFFFE, path[2]);
  TEST_ASSERT_EQUAL_UINT8(1, SignalRules::addressPath(0x3712, 0xFFFE, false, true, path));
  TEST_ASSERT_EQUAL_HEX16(0xFFFE, path[0]);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_walks_follow_the_counter_and_move);
  RUN_TEST(test_walk_moves_one_line_up_and_starts_again);
  RUN_TEST(test_sweep_goes_up_and_back_down);
  RUN_TEST(test_multi_runs_its_phases);
  RUN_TEST(test_multi_on_the_address_bus);
  RUN_TEST(test_the_zero_walks_are_the_one_walks_inverted);
  RUN_TEST(test_a_lap_under_the_rules_shows_every_allowed_value_and_no_other);
  RUN_TEST(test_only_3800_is_ever_left_out);
  RUN_TEST(test_no_mix_of_two_steps_is_blocked);
  RUN_TEST(test_any_move_goes_by_allowed_addresses_only);
  return UNITY_END();
}
