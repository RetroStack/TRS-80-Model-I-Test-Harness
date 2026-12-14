#ifndef SIGNAL_RULES_H
#define SIGNAL_RULES_H

// What the Signal Generator can be set to, and the rules it applies before
// it drives the bus.
//
// Types and pure functions with no Arduino dependency, so the host tests in
// test/test_signal_rules run them as they are.

#include <stdint.h>

#include "./memory_map.h"

namespace SignalRules {

// ---------------------------------------------------------------------------
// The settings
// ---------------------------------------------------------------------------

// How one control line is driven. The encoding is electrical. RAS*, CAS*,
// RD*, WR*, IN*, OUT*, WAIT* and INT* are active-low, so LOW is their active
// level; MUX is active-high, so LOW is its inactive level.
enum class LineDrive : uint8_t {
  FLOATING = 0,  // input, pull-up off
  DRIVEN_LOW = 1,
  DRIVEN_HIGH = 2,
};
const uint8_t LINE_DRIVE_COUNT = 3;

// A press on a line's menu row: floating -> LOW -> HIGH -> floating.
inline LineDrive nextLineDrive(LineDrive drive) {
  return (LineDrive)(((uint8_t)drive + 1) % LINE_DRIVE_COUNT);
}

// How the pin of a line is set for its setting. INT* and WAIT* are shared
// lines with pull-ups on the Model I and open-collector drivers in the
// Expansion Interface (docs/constraints.md, section 22): the harness asserts
// them by driving them LOW and never drives them HIGH, which would fight the
// interface whenever it pulls the line. Their HIGH is the pin let go with its
// own pull-up on: the level a released line has, without a driver behind it.
enum class PinSetting : uint8_t {
  INPUT_PLAIN,      // floating
  INPUT_PULLED_UP,  // let go, pull-up on
  OUTPUT_LOW,
  OUTPUT_HIGH,
};

inline PinSetting pinSettingOf(LineDrive drive, bool sharedLine) {
  switch (drive) {
    case LineDrive::DRIVEN_LOW:
      return PinSetting::OUTPUT_LOW;
    case LineDrive::DRIVEN_HIGH:
      return sharedLine ? PinSetting::INPUT_PULLED_UP : PinSetting::OUTPUT_HIGH;
    default:
      return PinSetting::INPUT_PLAIN;
  }
}

// What is put on the address bus or the data bus. From COUNT_UP on the bus
// moves, one step per count period; the walks are in BusWalk.h.
enum class BusPattern : uint8_t {
  FLOATING = 0,  // not driven: every line an input
  X00 = 1,       // all lines LOW
  X55 = 2,       // 0x55 on the data bus, 0x5555 on the address bus
  XAA = 3,
  XFF = 4,        // all lines HIGH
  COUNT_UP = 5,   // a counter
  WALK_ONE = 6,   // one HIGH line, from the lowest to the highest, and again
  SWEEP_ONE = 7,  // one HIGH line, up to the highest and back down
  MULTI_ONE = 8,  // one line, every second line, then 2, 3, ... lines together
  WALK_ZERO = 9,  // the three again with one LOW line among HIGH ones
  SWEEP_ZERO = 10,
  MULTI_ZERO = 11,
};
const uint8_t BUS_PATTERN_COUNT = 12;

// Whether the bus moves: a counter or a walk.
inline bool isMovingPattern(BusPattern pattern) {
  return pattern >= BusPattern::COUNT_UP && (uint8_t)pattern < BUS_PATTERN_COUNT;
}

// A press on the Address or Data row: the next pattern, and from the last
// one back to floating.
inline BusPattern nextBusPattern(BusPattern pattern) {
  return (BusPattern)(((uint8_t)pattern + 1) % BUS_PATTERN_COUNT);
}

// Whether the pattern is one of the four fixed values.
inline bool isStaticPattern(BusPattern pattern) {
  return pattern >= BusPattern::X00 && pattern <= BusPattern::XFF;
}

// The value of a fixed pattern on the 16-bit address bus; the data bus takes
// its low byte. 0 for a bus that floats or counts. 0x0000, 0x5555, 0xAAAA
// and 0xFFFF are 0 to 3 times 0x5555. (Arithmetic and comparisons in this
// header, no switch: a switch that maps values becomes a table in RAM on
// the Mega.)
inline uint16_t staticPatternValue(BusPattern pattern) {
  if (!isStaticPattern(pattern)) {
    return 0x0000;
  }
  return (uint16_t)(0x5555u * (uint16_t)((uint8_t)pattern - (uint8_t)BusPattern::X00));
}

// How long a moving bus stays on one value. The setting is an index into
// this list: 100, 250 and 500 ms, then 1, 5, 10, 30 and 60 seconds. The
// short ones are for the oscilloscope, on which a whole walk then fits one
// screen; 1 s is where a setting starts, and what an index out of the list
// means.
const uint8_t COUNT_PERIOD_COUNT = 8;
const uint8_t DEFAULT_COUNT_PERIOD = 3;

inline uint16_t countPeriodMs(uint8_t index) {
  if (index == 0) {
    return 100;
  }
  if (index == 1) {
    return 250;
  }
  if (index == 2) {
    return 500;
  }
  if (index == 4) {
    return 5000;
  }
  if (index == 5) {
    return 10000;
  }
  if (index == 6) {
    return 30000;
  }
  if (index == 7) {
    return 60000;
  }
  return 1000;
}

// A press on a Count row: the next period, and from the longest back to the
// shortest.
inline uint8_t nextCountPeriod(uint8_t index) {
  return (uint8_t)((index + 1) % COUNT_PERIOD_COUNT);
}

// ---------------------------------------------------------------------------
// The rules
// ---------------------------------------------------------------------------

// The block that must never be on the address bus while WR* is asserted: the
// Expansion Interface's memory-mapped I/O (see memory_map.h).
const uint16_t GUARDED_FIRST = MemoryMap::EI_IO_FIRST;
const uint16_t GUARDED_LAST = MemoryMap::EI_IO_LAST;
const uint16_t GUARDED_RESUME = MemoryMap::EI_IO_LAST + 1;  // first address past the block

// The keyboard's window, and the first address past it. With RAS* low and an
// address in the window the keyboard drives the data bus, whatever RD* and
// WR* are (docs/constraints.md, section 24).
const uint16_t KEYBOARD_FIRST = MemoryMap::KEYBOARD_FIRST;
const uint16_t KEYBOARD_LAST = MemoryMap::KEYBOARD_LAST;
const uint16_t KEYBOARD_RESUME = MemoryMap::KEYBOARD_LAST + 1;

// What a press would start, for the screen to ask about first.
enum class SignalHazard : uint8_t {
  NONE,
  WRITE_STROBE,     // WR* or OUT* asserted: a write to the Model I
  READ_CONTENTION,  // data bus driven while the Model I is told to drive it
  BOARD_DRIVES,     // a line a Rev A drives itself, driven to its other level
};

// The address to drive while WR* is asserted: unchanged, except that an
// address inside the guarded block moves to the first one past it.
inline uint16_t addressForWrite(uint16_t address) {
  return (address >= GUARDED_FIRST && address <= GUARDED_LAST) ? GUARDED_RESUME : address;
}

// Whether the keyboard and the generator would both drive the data bus if
// the address were in the keyboard's window: RAS* asserted, which selects the
// keyboard there, and a data bus that the generator drives.
inline bool keyboardWouldFight(LineDrive ras, BusPattern data) {
  return ras == LineDrive::DRIVEN_LOW && data != BusPattern::FLOATING;
}

// Whether the two rules below apply to the address bus under this pattern.
// They move an address the generator drives. Set to Float, the bus keeps its
// last value for the screen, and nothing puts it on the pins: there is no
// address to move, and no move to log.
inline bool guardsAddress(BusPattern address) {
  return address != BusPattern::FLOATING;
}

// The address to drive under both rules: out of the Expansion Interface's
// block while WR* is asserted, and out of the keyboard's window while the
// keyboard would fight. The first block ends where the window begins, so the
// rules are applied in that order.
inline uint16_t addressForDrive(uint16_t address, bool writeAsserted, bool keyboardFights) {
  if (writeAsserted) {
    address = addressForWrite(address);
  }
  if (keyboardFights && address >= KEYBOARD_FIRST && address <= KEYBOARD_LAST) {
    address = KEYBOARD_RESUME;
  }
  return address;
}

// The values to write, one after the other, to move the driven address bus
// from one allowed address to another. The library writes the low byte
// first, so for a moment the bus shows the old high byte with the new low
// byte, and a write strobe asserted then would reach whatever that mix
// selects: 37FE on the way from 3712 to FFFE. Where the mix is outside both
// blocks the new address is written at once; where not, the bus goes by the
// old high byte with 00, and by 0000, first, and no mix on that way is in
// either block. Fills `path` with 1 or 3 addresses and returns how many.
inline uint8_t addressPath(uint16_t from, uint16_t to, bool writeAsserted, bool keyboardFights,
                           uint16_t path[3]) {
  const uint16_t mixed = (uint16_t)((from & 0xFF00u) | (to & 0x00FFu));
  if (addressForDrive(mixed, writeAsserted, keyboardFights) == mixed) {
    path[0] = to;
    return 1;
  }
  path[0] = (uint16_t)(from & 0xFF00u);
  path[1] = 0x0000;
  path[2] = to;
  return 3;
}

// The next address of the address counter: a 16-bit increment that steps
// over the blocks addressForDrive() keeps the address out of.
inline uint16_t nextCountAddress(uint16_t current, bool writeAsserted,
                                 bool keyboardFights = false) {
  return addressForDrive((uint16_t)(current + 1), writeAsserted, keyboardFights);
}

// Choosing a level for WR* or OUT*: LOW asserts the strobe, a write to the
// Model I, unless it is LOW already.
inline SignalHazard writeStrobeChoiceHazard(LineDrive from, LineDrive to) {
  return (to == LineDrive::DRIVEN_LOW && from != LineDrive::DRIVEN_LOW) ? SignalHazard::WRITE_STROBE
                                                                        : SignalHazard::NONE;
}

// Choosing a level for RD* or IN*. Asserting it makes the Model I drive the
// data bus, which is a conflict only if the harness drives it as well.
inline SignalHazard readStrobeChoiceHazard(LineDrive from, LineDrive to, BusPattern data) {
  return (to == LineDrive::DRIVEN_LOW && from != LineDrive::DRIVEN_LOW &&
          data != BusPattern::FLOATING)
             ? SignalHazard::READ_CONTENTION
             : SignalHazard::NONE;
}

// Choosing a pattern for the data bus. Leaving floating while RD* or IN* is
// asserted starts the same conflict from the other side.
inline SignalHazard dataChoiceHazard(BusPattern from, BusPattern to, LineDrive read, LineDrive in) {
  const bool readAsserted = read == LineDrive::DRIVEN_LOW || in == LineDrive::DRIVEN_LOW;
  return (from == BusPattern::FLOATING && to != BusPattern::FLOATING && readAsserted)
             ? SignalHazard::READ_CONTENTION
             : SignalHazard::NONE;
}

// A press on a row steps to the next value; these are the choices it makes.
// Only the press that takes WR* or OUT* from floating to LOW asserts it.
inline SignalHazard writeStrobePressHazard(LineDrive strobe) {
  return writeStrobeChoiceHazard(strobe, nextLineDrive(strobe));
}

inline SignalHazard readStrobePressHazard(LineDrive strobe, BusPattern data) {
  return readStrobeChoiceHazard(strobe, nextLineDrive(strobe), data);
}

inline SignalHazard dataPressHazard(BusPattern data, LineDrive read, LineDrive in) {
  return dataChoiceHazard(data, nextBusPattern(data), read, in);
}

// ---------------------------------------------------------------------------
// The settings as a list: the rows of the Signal Generator menu, and the
// cells of the oscilloscope's bar. Each setting has a number of options and
// is at one of them; a press on a row chooses the next one, a pop-up any.
// ---------------------------------------------------------------------------

// The control lines the generator can set, in the order of its menu.
enum class GeneratorLine : uint8_t { RAS, CAS, MUX, RD, WR, IN, OUT, WAIT, INT };
const uint8_t GENERATOR_LINE_COUNT = 9;

// The settings, in the order they are listed. The lines come last, in
// GeneratorLine order.
enum class GeneratorSetting : uint8_t {
  TEST,
  WALK_ALL,
  ADDRESS,
  ADDRESS_STEP,
  DATA,
  DATA_STEP,
  RAS,
  CAS,
  MUX,
  RD,
  WR,
  IN,
  OUT,
  WAIT,
  INT,
};
const uint8_t GENERATOR_SETTING_COUNT = 15;
static_assert((uint8_t)GeneratorSetting::INT + 1 == GENERATOR_SETTING_COUNT &&
                  (uint8_t)GeneratorSetting::RAS + GENERATOR_LINE_COUNT == GENERATOR_SETTING_COUNT,
              "the settings end with the lines, one for each");

// TEST*'s two options. Asserted: the harness has taken the Model I's bus.
const uint8_t TEST_RELEASED = 0;
const uint8_t TEST_ASSERTED = 1;

// Walk all's two (BusWalk::walkAll): it runs, or it does not.
const uint8_t WALK_ALL_OFF = 0;
const uint8_t WALK_ALL_ON = 1;

inline bool isLineSetting(GeneratorSetting setting) {
  return (uint8_t)setting >= (uint8_t)GeneratorSetting::RAS;
}

// For a line's setting only.
inline GeneratorLine lineOf(GeneratorSetting setting) {
  return (GeneratorLine)((uint8_t)setting - (uint8_t)GeneratorSetting::RAS);
}

inline GeneratorSetting settingOf(GeneratorLine line) {
  return (GeneratorSetting)((uint8_t)line + (uint8_t)GeneratorSetting::RAS);
}

inline bool isStepSetting(GeneratorSetting setting) {
  return setting == GeneratorSetting::ADDRESS_STEP || setting == GeneratorSetting::DATA_STEP;
}

// How many options a setting has: a bus's patterns, a step's periods, a
// line's levels, TEST*'s two.
inline uint8_t optionCount(GeneratorSetting setting) {
  if (setting == GeneratorSetting::TEST || setting == GeneratorSetting::WALK_ALL) {
    return 2;
  }
  if (setting == GeneratorSetting::ADDRESS || setting == GeneratorSetting::DATA) {
    return BUS_PATTERN_COUNT;
  }
  if (isStepSetting(setting)) {
    return COUNT_PERIOD_COUNT;
  }
  return LINE_DRIVE_COUNT;
}

// A press on a row: the next option, and from the last back to the first.
inline uint8_t nextOption(GeneratorSetting setting, uint8_t option) {
  return (uint8_t)((option + 1) % optionCount(setting));
}

// Whether a setting can be changed now. TEST* always. While Walk all runs it
// sets every line and both buses itself: only Walk all and its rate, the
// address step, can be changed. Otherwise WAIT* and INT*, which are requests
// to the Z80, always; everything else needs TEST* asserted - the steps too,
// which can be set before their bus moves, so that a pattern starts at the
// rate it is to run at.
inline bool settingAvailable(GeneratorSetting setting, bool busTaken, bool walking) {
  if (setting == GeneratorSetting::TEST) {
    return true;
  }
  if (walking) {
    return setting == GeneratorSetting::WALK_ALL || setting == GeneratorSetting::ADDRESS_STEP;
  }
  if (setting == GeneratorSetting::WAIT || setting == GeneratorSetting::INT) {
    return true;
  }
  return busTaken;
}

// Choosing a level for RAS*, CAS* or MUX on a Rev A, which keeps driving
// RAS* and CAS* HIGH and MUX LOW while TEST* is held (docs/constraints.md,
// section 19): the other level drives the line against the board's buffer,
// unless it is driven so already. The board's own level is two drivers that
// agree, and Float leaves the line to the board.
inline SignalHazard boardLineChoiceHazard(GeneratorSetting setting, LineDrive from, LineDrive to) {
  const LineDrive against =
      setting == GeneratorSetting::MUX ? LineDrive::DRIVEN_HIGH : LineDrive::DRIVEN_LOW;
  return (to == against && from != against) ? SignalHazard::BOARD_DRIVES : SignalHazard::NONE;
}

// What choosing an option would start, given where the setting is now, what
// the data bus and the two read strobes are, and whether the board is a
// Rev A. The screens ask for a second press first.
inline SignalHazard choiceHazard(GeneratorSetting setting, uint8_t from, uint8_t to,
                                 BusPattern data, LineDrive read, LineDrive in, bool revA) {
  if (revA && (setting == GeneratorSetting::RAS || setting == GeneratorSetting::CAS ||
               setting == GeneratorSetting::MUX)) {
    return boardLineChoiceHazard(setting, (LineDrive)from, (LineDrive)to);
  }
  if (setting == GeneratorSetting::WR || setting == GeneratorSetting::OUT) {
    return writeStrobeChoiceHazard((LineDrive)from, (LineDrive)to);
  }
  if (setting == GeneratorSetting::RD || setting == GeneratorSetting::IN) {
    return readStrobeChoiceHazard((LineDrive)from, (LineDrive)to, data);
  }
  if (setting == GeneratorSetting::DATA) {
    return dataChoiceHazard((BusPattern)from, (BusPattern)to, read, in);
  }
  return SignalHazard::NONE;
}

}  // namespace SignalRules

#endif  // SIGNAL_RULES_H
