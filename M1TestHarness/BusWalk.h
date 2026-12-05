#ifndef BUS_WALK_H
#define BUS_WALK_H

// The walks of the Signal Generator: the value a bus shows at each position
// of a walking pattern (SignalRules::BusPattern, WALK_ONE to MULTI_ZERO).
//
//   Walk   one HIGH line, from the lowest to the highest, then again.
//   Sweep  one HIGH line, up to the highest and back down, without a jump:
//          2 x bits - 2 positions.
//   Multi  one line as Walk does; then every second line (0x55.., 0xAA..);
//          then 2 lines together, 3, ... up to one fewer than the bus has,
//          each group slid from the lowest line to the highest without
//          wrapping. 37 positions on the data bus, 137 on the address bus.
//
// The ZERO patterns are the same values inverted: one LOW line among HIGH
// ones, which shows a line that is held HIGH.
//
// A bus that walks keeps its position, not its value; value() gives the
// value. Pure functions without an Arduino dependency, for the host tests
// in test/test_bus_walk. No switch: one that maps values becomes a table in
// RAM on the Mega.

#include <stdint.h>

#include "./SignalRules.h"

namespace BusWalk {

using SignalRules::BusPattern;

const uint8_t ADDRESS_BITS = 16;
const uint8_t DATA_BITS = 8;

inline bool isWalk(BusPattern pattern) {
  return pattern >= BusPattern::WALK_ONE && pattern <= BusPattern::MULTI_ZERO;
}

// One LOW line among HIGH ones.
inline bool walksZero(BusPattern pattern) {
  return pattern >= BusPattern::WALK_ZERO && pattern <= BusPattern::MULTI_ZERO;
}

enum class Kind : uint8_t { WALK, SWEEP, MULTI };

// For a walk only.
inline Kind kindOf(BusPattern pattern) {
  return (Kind)(((uint8_t)pattern - (uint8_t)BusPattern::WALK_ONE) % 3);
}

// Every line of a bus of this many bits.
inline uint16_t allLines(uint8_t bits) {
  return bits >= 16 ? (uint16_t)0xFFFF : (uint16_t)((1u << bits) - 1u);
}

// `width` adjacent lines HIGH, the lowest of them at `first`. A width of
// at most 15, which is all a walk needs.
inline uint16_t linesAt(uint8_t width, uint8_t first) {
  return (uint16_t)((uint16_t)((1u << width) - 1u) << first);
}

// The positions of one lap of a walk.
inline uint8_t lapLength(BusPattern pattern, uint8_t bits) {
  const Kind kind = kindOf(pattern);
  if (kind == Kind::WALK) {
    return bits;
  }
  if (kind == Kind::SWEEP) {
    return (uint8_t)(2 * bits - 2);
  }
  return (uint8_t)(bits + 1 + bits * (bits - 1) / 2);
}

// Multi at a position within its lap.
inline uint16_t multiValue(uint8_t bits, uint8_t position) {
  if (position < bits) {
    return linesAt(1, position);
  }
  position = (uint8_t)(position - bits);
  if (position < 2) {
    return (uint16_t)((position == 0 ? 0x5555u : 0xAAAAu) & allLines(bits));
  }
  position = (uint8_t)(position - 2);
  for (uint8_t width = 2; width < bits; width++) {
    const uint8_t places = (uint8_t)(bits - width + 1);
    if (position < places) {
      return linesAt(width, position);
    }
    position = (uint8_t)(position - places);
  }
  return linesAt(1, 0);  // not a position of the lap
}

// The value a walk shows at a position; a position past the lap counts on
// from its start.
inline uint16_t value(BusPattern pattern, uint8_t bits, uint8_t position) {
  const uint8_t lap = lapLength(pattern, bits);
  position = (uint8_t)(position % lap);
  const Kind kind = kindOf(pattern);
  uint16_t lines;
  if (kind == Kind::WALK) {
    lines = linesAt(1, position);
  } else if (kind == Kind::SWEEP) {
    lines = linesAt(1, position < bits ? position : (uint8_t)(lap - position));
  } else {
    lines = multiValue(bits, position);
  }
  return walksZero(pattern) ? (uint16_t)(~lines & allLines(bits)) : lines;
}

// The position after this one, and after the last the first.
inline uint8_t next(BusPattern pattern, uint8_t bits, uint8_t position) {
  return (uint8_t)((position + 1) % lapLength(pattern, bits));
}

// Whether the address bus may show this value under the rules in force:
// addressForDrive() leaves it where it is.
inline bool addressAllowed(uint16_t address, bool writeAsserted, bool keyboardFights) {
  return SignalRules::addressForDrive(address, writeAsserted, keyboardFights) == address;
}

// Where a walking address goes on from: this position if its value is
// allowed, else the next one whose value is. A walk does not jump to the end
// of a block as the counter does, which would leave the pattern; it leaves
// out the position. Every lap has allowed values, so this ends within one.
inline uint8_t allowedAddressPosition(BusPattern pattern, uint8_t position, bool writeAsserted,
                                      bool keyboardFights) {
  const uint8_t lap = lapLength(pattern, ADDRESS_BITS);
  position = (uint8_t)(position % lap);
  for (uint8_t i = 0; i < lap; i++) {
    if (addressAllowed(value(pattern, ADDRESS_BITS, position), writeAsserted, keyboardFights)) {
      return position;
    }
    position = next(pattern, ADDRESS_BITS, position);
  }
  return position;
}

// The next position of a walking address under the rules in force.
inline uint8_t nextAddressPosition(BusPattern pattern, uint8_t position, bool writeAsserted,
                                   bool keyboardFights) {
  return allowedAddressPosition(pattern, next(pattern, ADDRESS_BITS, position), writeAsserted,
                                keyboardFights);
}

}  // namespace BusWalk

#endif  // BUS_WALK_H
