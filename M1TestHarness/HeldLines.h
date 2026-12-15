#ifndef HELD_LINES_H
#define HELD_LINES_H

// The lines the last Bus Check found held, and whether a screen that takes
// the bus would drive one of them.
//
// Bus Check drives each line for a moment only: holding one against a short
// would keep it at its short-circuit current. A screen that takes the bus
// holds the address lines and the strobes for as long as it runs, and one
// that tests RAM drives the data lines at every write as well. So after a Bus
// Check that found such a line held, those screens open only at a second
// press, and the start does not go on to hardware detection by itself.
//
// What a Rev A holds by design - RAS* and CAS* high, MUX low - is not
// recorded, whether the board is set to Rev A or only looks like one: the
// bus check names it, and a Rev A owner keeps the start as it was.
//
// WR* held LOW is worse than a short: it makes every read at 37E0-37FF a
// write to the Expansion Interface, so the screens that read there refuse
// outright (writeStrobeHeldLow below).
//
// No Arduino dependency: test/test_held_lines runs it.

#include <stdint.h>

#include "./ControlLine.h"

namespace HeldLines {

// Bit n for line n of each bus: A0-A15, D0-D7, and the control lines in the
// order of ControlLine (RAS* 0, MUX 1, CAS* 2, RD* 3, WR* 4, IN* 5, OUT* 6,
// SYS_RES* 7, INT_ACK* 8, INT* 9, TEST* 10, WAIT* 11).
struct Record {
  uint16_t address;
  uint8_t data;
  uint16_t control;
};

// The control lines a takeover drives: the strobes, RAS* to OUT*. The other
// five it reads, or leaves to the library: TEST* a takeover asks for itself
// (BusScope.h).
const uint16_t DRIVEN_CONTROL = (uint16_t)((1U << ControlLines::BUS_CONTROL_COUNT) - 1);

// What a Rev A holds, as RevisionHints.h counts it: RAS*, MUX and CAS*.
const uint16_t REV_A_LINES = ControlLines::maskOf(ControlLine::RAS) |
                             ControlLines::maskOf(ControlLine::MUX) |
                             ControlLines::maskOf(ControlLine::CAS);

// Not a line: the bit above them says that the Bus Check saw what a Rev A
// holds, whether Board Rev is set to Rev A or not. The Signal Generator's
// Walk all leaves those three lines to such a board.
const uint16_t REV_A_SEEN = 0x8000;

// WR*.
const uint16_t WRITE_STROBE = ControlLines::maskOf(ControlLine::WR);

// Not a line either: the bit below REV_A_SEEN says that WR* was held LOW,
// which the lines alone do not tell from HIGH.
const uint16_t WRITE_STROBE_LOW = 0x4000;

// Nor this one, below it: a takeover has logged that it drove a held line
// (BusScope.cpp), which is said once a record. of() never sets it, so the
// next Bus Check's record starts without it.
const uint16_t DRIVEN_SAID = 0x2000;

inline Record none() {
  const Record record = {0, 0, 0};
  return record;
}

// What to record from one Bus Check: the lines stuck high and the lines stuck
// low, and whether the control lines show exactly what a Rev A holds.
inline Record of(uint16_t addressHigh, uint16_t addressLow, uint8_t dataHigh, uint8_t dataLow,
                 uint16_t controlHigh, uint16_t controlLow, bool revAPattern) {
  uint16_t control = (uint16_t)(controlHigh | controlLow);
  if (revAPattern) {
    control = (uint16_t)((control & ~REV_A_LINES) | REV_A_SEEN);
  }
  if ((controlLow & WRITE_STROBE) != 0) {
    control = (uint16_t)(control | WRITE_STROBE_LOW);
  }
  const Record record = {(uint16_t)(addressHigh | addressLow), (uint8_t)(dataHigh | dataLow),
                         control};
  return record;
}

// Whether the Bus Check that made the record saw what a Rev A holds.
inline bool revASeen(const Record& record) {
  return (record.control & REV_A_SEEN) != 0;
}

// Whether the Bus Check that made the record found WR* held LOW. The
// Expansion Interface makes its write strobes from the address and WR* (and
// RAS*), and nothing waits for an edge: with WR* held low every read at
// 37E0-37FF is a write there - drives selected, the printer latch loaded, a
// command to the floppy controller (docs/constraints.md, section 14). EI
// Check and EI Writes, which read there, do not run then, at any press. Held
// HIGH, WR* writes nothing.
inline bool writeStrobeHeldLow(const Record& record) {
  return (record.control & WRITE_STROBE_LOW) != 0;
}

// Whether a takeover has said that it drove a line of this record.
inline bool drivenSaid(const Record& record) {
  return (record.control & DRIVEN_SAID) != 0;
}

// The record, once a takeover has said so.
inline Record withDrivenSaid(Record record) {
  record.control = (uint16_t)(record.control | DRIVEN_SAID);
  return record;
}

enum class Bus : uint8_t { NONE, ADDRESS, DATA, CONTROL };

struct Line {
  Bus bus;
  uint8_t index;  // the bit of that bus
};

// The first held line a takeover would drive - address lines first, then the
// strobes, then, for a screen that writes memory, the data lines. Bus::NONE
// when it would drive none.
inline Line drivenHeld(const Record& record, bool writesData) {
  Line line = {Bus::NONE, 0};
  const uint16_t control = (uint16_t)(record.control & DRIVEN_CONTROL);
  const uint16_t data = writesData ? record.data : 0;
  const uint16_t masks[] = {record.address, control, data};
  const Bus buses[] = {Bus::ADDRESS, Bus::CONTROL, Bus::DATA};
  for (uint8_t b = 0; b < 3; b++) {
    for (uint8_t bit = 0; bit < 16; bit++) {
      if ((masks[b] >> bit) & 1) {
        line.bus = buses[b];
        line.index = bit;
        return line;
      }
    }
  }
  return line;
}

}  // namespace HeldLines

#endif  // HELD_LINES_H
