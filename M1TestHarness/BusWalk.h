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

// ---------------------------------------------------------------------------
// Walk all: every line the generator drives, one at a time, the others
// idle, to see each of them on the oscilloscope.
//
//   steps  0-15  A0-A15 HIGH, one at a time; the data bus driven 00
//   steps 16-23  D0-D7 HIGH, one at a time; the address 0000
//   steps 24-30  RAS*, CAS*, MUX, RD*, IN*, WAIT*, INT* asserted one at a
//                time - LOW, MUX HIGH; the address 0000 and the data bus
//                floating, so that nothing drives against the Model I when
//                RD* or IN* makes it drive the data bus
//
// Idle, the strobes are HIGH, MUX LOW, and WAIT* and INT* let go with the
// pull-up on - their HIGH (SignalRules::pinSettingOf). WR* and OUT* are
// never asserted: each would be a write to the Model I. A Rev A drives RAS*,
// CAS* and MUX itself under TEST* (docs/constraints.md, section 19): on one
// those three float and are left out, and a lap has 28 steps.
// ---------------------------------------------------------------------------

using SignalRules::GeneratorLine;
using SignalRules::LineDrive;

// The line a step asserts, where it asserts a control line.
const uint8_t NO_LINE = 0xFF;

struct WalkAllStep {
  uint16_t address;
  uint8_t data;
  bool dataDriven;
  uint8_t line;  // the GeneratorLine asserted, or NO_LINE
};

inline uint8_t walkAllLength(bool revA) {
  return revA ? 28 : 31;
}

// The control line of the walk's control phase at an index.
inline GeneratorLine walkAllLine(uint8_t index, bool revA) {
  if (revA) {
    index = (uint8_t)(index + 3);  // past RAS*, CAS* and MUX
  }
  if (index <= (uint8_t)GeneratorLine::RD) {
    return (GeneratorLine)index;  // RAS*, CAS*, MUX, RD*: GeneratorLine's own order
  }
  if (index == 4) {
    return GeneratorLine::IN;
  }
  if (index == 5) {
    return GeneratorLine::WAIT;
  }
  return GeneratorLine::INT;
}

// A step of the walk; a step past the lap counts on from its start.
inline WalkAllStep walkAll(uint8_t step, bool revA) {
  step = (uint8_t)(step % walkAllLength(revA));
  WalkAllStep result = {0x0000, 0x00, true, NO_LINE};
  if (step < ADDRESS_BITS) {
    result.address = linesAt(1, step);
  } else if (step < ADDRESS_BITS + DATA_BITS) {
    result.data = (uint8_t)linesAt(1, (uint8_t)(step - ADDRESS_BITS));
  } else {
    result.dataDriven = false;
    result.line = (uint8_t)walkAllLine((uint8_t)(step - ADDRESS_BITS - DATA_BITS), revA);
  }
  return result;
}

// Whether the walk leaves a line to the board: RAS*, CAS* and MUX on a Rev A.
inline bool walkAllLeavesAlone(GeneratorLine line, bool revA) {
  return revA &&
         (line == GeneratorLine::RAS || line == GeneratorLine::CAS || line == GeneratorLine::MUX);
}

// The level of a line at a step: asserted where the step asserts it, idle
// otherwise, floating where the walk leaves it to the board.
inline LineDrive walkAllDrive(GeneratorLine line, uint8_t step, bool revA) {
  if (walkAllLeavesAlone(line, revA)) {
    return LineDrive::FLOATING;
  }
  const bool asserted = walkAll(step, revA).line == (uint8_t)line;
  if (line == GeneratorLine::MUX) {
    return asserted ? LineDrive::DRIVEN_HIGH : LineDrive::DRIVEN_LOW;
  }
  return asserted ? LineDrive::DRIVEN_LOW : LineDrive::DRIVEN_HIGH;
}

}  // namespace BusWalk

#endif  // BUS_WALK_H
