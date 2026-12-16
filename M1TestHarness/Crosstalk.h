#ifndef CROSSTALK_H
#define CROSSTALK_H

// Finding lines of the expansion bus that follow each other: two lines that
// are bridged, by solder, a bent pin or a fault in the cable.
//
// How. The harness holds the bus, so the Model I drives none of the lines
// that are pulled. Every line the harness can pull up is made an input with
// its pull-up on, and reads HIGH. Then one line at a time is pulled LOW for a
// moment. A line that goes LOW with it, and HIGH again when it is let go,
// every time, is connected to it. Rest and test are the same electrical
// state except for the one line that is pulled.
//
// SYS_RES* and INT_ACK*, which the harness only reads, get no pull-up from
// it: the board holds them. A Model I's main board drives both from a gate
// (Z37 and Z73 on every US board); an Expansion Interface pulls SYS_RES* up
// (R28) and has nothing on INT_ACK*. A line that nothing holds reads what it
// likes: the caller leaves it out (run()), and it is neither pulled nor
// judged - INT_ACK* on an Expansion Interface alone, which the bus check
// does not judge either (Target::BusCheckPlan::judgeIntAck).
//
// What is never pulled LOW:
// - WR* and OUT*. With a write strobe LOW, whatever the address and data
//   lines read is written: to a port, or to the floppy controller's command
//   register (docs/constraints.md, section 14). A bridge to either of them
//   is found from the other line's side.
// - TEST*, which holds the bus, and SYS_RES* and INT_ACK*, which the harness
//   only reads.
// - RAS*, CAS* and MUX on a board that keeps driving them (Rev A,
//   docs/constraints.md, section 19).
//
// What it cannot find: a bridge between two lines of which neither is
// pulled, such as WR* to OUT*.
//
// The logic is here, apart from the pins, so that the host tests in
// test/test_crosstalk run it against a model of the bus. No Arduino
// dependency.

#include <stdint.h>

#include "./ControlLine.h"
#include "./LineList.h"

namespace Crosstalk {

// The lines by number: D0-D7, A0-A15, then the twelve control lines in the
// order of ControlLine (ControlLine.h).
const uint8_t DATA_FIRST = 0;  // the first of the three ranges; the host test names D3 and D4 by it
const uint8_t ADDRESS_FIRST = 8;
const uint8_t CONTROL_FIRST = 24;
const uint8_t LINE_COUNT = CONTROL_FIRST + ControlLines::COUNT;
const uint16_t ALL_CONTROL = (uint16_t)((1U << ControlLines::COUNT) - 1);  // bit n: line n

const uint8_t RAS = CONTROL_FIRST + (uint8_t)ControlLine::RAS;
const uint8_t MUX = CONTROL_FIRST + (uint8_t)ControlLine::MUX;
const uint8_t CAS = CONTROL_FIRST + (uint8_t)ControlLine::CAS;
const uint8_t RD = CONTROL_FIRST + (uint8_t)ControlLine::RD;
const uint8_t WR = CONTROL_FIRST + (uint8_t)ControlLine::WR;
const uint8_t IN = CONTROL_FIRST + (uint8_t)ControlLine::IN;
const uint8_t OUT = CONTROL_FIRST + (uint8_t)ControlLine::OUT;
const uint8_t SYS_RES = CONTROL_FIRST + (uint8_t)ControlLine::SYS_RES;
const uint8_t INT_ACK = CONTROL_FIRST + (uint8_t)ControlLine::INT_ACK;
const uint8_t INT = CONTROL_FIRST + (uint8_t)ControlLine::INT;
const uint8_t TEST = CONTROL_FIRST + (uint8_t)ControlLine::TEST;
const uint8_t WAIT = CONTROL_FIRST + (uint8_t)ControlLine::WAIT;

// The name of a line by its number here, as LineList.h names it: "D3", "A15",
// "WR*". At most LineList::MAX_NAME_LENGTH characters; returns how many.
inline uint8_t lineName(uint8_t line, char* out) {
  if (line < ADDRESS_FIRST) {
    return LineList::dataLineName(line, out);
  }
  if (line < CONTROL_FIRST) {
    return LineList::addressLineName((uint8_t)(line - ADDRESS_FIRST), out);
  }
  return LineList::controlLineName((uint8_t)(line - CONTROL_FIRST), out);
}

// A set of lines, one bit per line. As the levels of the bus at one moment,
// a set bit is a line that reads HIGH.
struct Levels {
  uint8_t data;
  uint16_t address;
  uint16_t control;  // bit n: control line n
};

inline bool has(const Levels& set, uint8_t line) {
  if (line < ADDRESS_FIRST) {
    return (set.data & (uint8_t)(1U << line)) != 0;
  }
  if (line < CONTROL_FIRST) {
    return (set.address & (uint16_t)(1U << (line - ADDRESS_FIRST))) != 0;
  }
  return line < LINE_COUNT && (set.control & (uint16_t)(1U << (line - CONTROL_FIRST))) != 0;
}

inline bool isHigh(const Levels& levels, uint8_t line) {
  return has(levels, line);
}

inline void clear(Levels& set, uint8_t line) {
  if (line < ADDRESS_FIRST) {
    set.data = (uint8_t)(set.data & ~(1U << line));
  } else if (line < CONTROL_FIRST) {
    set.address = (uint16_t)(set.address & ~(1U << (line - ADDRESS_FIRST)));
  } else if (line < LINE_COUNT) {
    set.control = (uint16_t)(set.control & ~(1U << (line - CONTROL_FIRST)));
  }
}

inline bool none(const Levels& set) {
  return set.data == 0 && set.address == 0 && set.control == 0;
}

// The lines that are in both sets.
inline Levels both(const Levels& a, const Levels& b) {
  Levels result;
  result.data = (uint8_t)(a.data & b.data);
  result.address = (uint16_t)(a.address & b.address);
  result.control = (uint16_t)(a.control & b.control);
  return result;
}

// The lines that are not in the set.
inline Levels allBut(const Levels& set) {
  Levels result;
  result.data = (uint8_t)~set.data;
  result.address = (uint16_t)~set.address;
  result.control = (uint16_t)(~set.control & ALL_CONTROL);
  return result;
}

// The control lines that nothing holds on a target, for run() to leave out:
// INT_ACK* where no main board drives it (judgeIntAck false, Target.h).
inline uint16_t linesNothingHolds(bool judgeIntAck) {
  return judgeIntAck ? 0 : (uint16_t)(1U << (INT_ACK - CONTROL_FIRST));
}

// Whether the check may pull a line LOW. boardDrivesDramControl: the board
// drives RAS*, CAS* and MUX although TEST* is held.
inline bool isSource(uint8_t line, bool boardDrivesDramControl) {
  switch (line) {
    case WR:
    case OUT:
    case SYS_RES:
    case INT_ACK:
    case TEST:
      return false;
    case RAS:
    case MUX:
    case CAS:
      return !boardDrivesDramControl;
    default:
      return line < LINE_COUNT;
  }
}

// Whether `victim` is judged while `source` is pulled LOW.
//
// A control line that is pulled LOW is a strobe, and the Model I answers it:
// RD* and IN* are a read, RAS* and CAS* part of a memory cycle, and what
// answers drives the data bus. So no data line is judged then. A bridge
// between a data line and a control line is found when the data line is the
// one that is pulled.
inline bool isVictimOf(uint8_t victim, uint8_t source) {
  if (victim == source || victim == TEST || victim >= LINE_COUNT) {
    return false;
  }
  return !(source >= CONTROL_FIRST && victim < ADDRESS_FIRST);
}

// Two lines that follow each other; a is the lower number.
struct Pair {
  uint8_t a;
  uint8_t b;
};

const uint8_t MAX_PAIRS = 8;

struct Result {
  // The pairs that were found, each once: `count` of them, at most MAX_PAIRS.
  // `more` says that there were pairs beyond those. One bridge is one pair,
  // and a fault that makes more than eight is one where the list has said
  // enough.
  uint8_t count;
  bool more;
  Pair pairs[MAX_PAIRS];
  // The lines that read LOW before anything was pulled, TEST* and the lines
  // left out apart. They are neither pulled nor judged: a line that is LOW
  // cannot show that it follows another.
  Levels idleLow;
  // The control lines the caller left out (run()), bit n ControlLine n:
  // neither pulled nor judged, whatever they read.
  uint16_t leftOut;
};

inline void addPair(Result& result, uint8_t one, uint8_t other) {
  Pair pair;
  pair.a = one < other ? one : other;
  pair.b = one < other ? other : one;
  for (uint8_t i = 0; i < result.count; i++) {
    if (result.pairs[i].a == pair.a && result.pairs[i].b == pair.b) {
      return;  // found from the other side already
    }
  }
  if (result.count < MAX_PAIRS) {
    result.pairs[result.count++] = pair;
  } else {
    result.more = true;
  }
}

// The strobes the Model I answers by driving the data bus.
inline bool startsACycle(uint8_t line) {
  return line == RD || line == IN || line == RAS || line == CAS;
}

// How often a line is pulled and let go. A line is reported only when it
// went LOW and came back every time.
const uint8_t REPEATS = 8;

// Runs the check. `Io` is the bus:
//   void prepare()             every line that can be: input, pull-up on
//   Levels read()              the level of all 36 lines
//   void pull(uint8_t line)    drive the line LOW, and wait until it is
//   void release(uint8_t line) input with pull-up again, and wait
//   void finish()              leave the lines as the caller expects them
//
// A pair that is found from both sides is reported once. `leftOut` are the
// control lines (bit n: ControlLine n) that nothing holds on this target,
// which are neither pulled nor judged.
template <typename Io>
void run(Io& io, bool boardDrivesDramControl, uint16_t leftOut, Result& result) {
  result.count = 0;
  result.more = false;
  result.leftOut = (uint16_t)(leftOut & ALL_CONTROL);
  io.prepare();

  // At rest: a line counts as HIGH when every reading says so.
  Levels idle = io.read();
  for (uint8_t i = 1; i < REPEATS; i++) {
    idle = both(idle, io.read());
  }
  result.idleLow = allBut(idle);
  clear(result.idleLow, TEST);
  // A line left out is neither: not LOW at rest, and not HIGH either - so it
  // is never pulled and never follows.
  result.idleLow.control = (uint16_t)(result.idleLow.control & ~result.leftOut);
  idle.control = (uint16_t)(idle.control & ~result.leftOut);

  for (uint8_t source = 0; source < LINE_COUNT; source++) {
    if (!isSource(source, boardDrivesDramControl) || !isHigh(idle, source)) {
      continue;
    }

    // Every line that is HIGH at rest and judged against this one could
    // follow it. Each pull strikes off those that did not.
    Levels followers = idle;
    for (uint8_t victim = 0; victim < LINE_COUNT; victim++) {
      if (!isVictimOf(victim, source)) {
        clear(followers, victim);
      }
    }
    for (uint8_t i = 0; i < REPEATS && !none(followers); i++) {
      io.pull(source);
      const Levels pulled = io.read();
      io.release(source);
      const Levels released = io.read();
      followers = both(followers, both(allBut(pulled), released));
    }

    // A strobe that followed was a bus cycle, and the Model I answered it:
    // the data lines that went LOW with it did so because of that, not
    // because they are bridged to the line that was pulled.
    for (uint8_t line = CONTROL_FIRST; line < LINE_COUNT; line++) {
      if (startsACycle(line) && has(followers, line)) {
        followers.data = 0;
      }
    }

    for (uint8_t victim = 0; victim < LINE_COUNT; victim++) {
      if (has(followers, victim)) {
        addPair(result, source, victim);
      }
    }
  }

  io.finish();
}

}  // namespace Crosstalk

#endif  // CROSSTALK_H
