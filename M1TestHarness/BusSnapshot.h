#ifndef BUS_SNAPSHOT_H
#define BUS_SNAPSHOT_H

// The state of the Model I's bus as the library reads it in one word, and
// that word as text for the log.
//
// Model1.getStateData() packs the lines from bit 63 down: A15-A0, D7-D0,
// seven bus-control lines (RD*, WR*, IN*, OUT*, RAS*, CAS*, MUX), one bit
// that is not a line of the bus - the library puts the level of pin 17 there,
// edge pin 39 (docs/constraints.md, section 21), which this does not show -
// and five system lines (SYS_RES*, INT_ACK*, INT*, TEST*, WAIT*). The
// oscilloscope draws them in this order, one trace per bit: trace n is bit
// 63 - n.
//
// No Arduino dependency: the host tests in test/test_bus_snapshot run this.

#include <stdint.h>

#include "./LineList.h"

namespace BusSnapshot {

const uint8_t TRACE_COUNT = 37;
const uint8_t FIRST_CONTROL_TRACE = 24;  // after sixteen address and eight data lines
const uint8_t UNUSED_TRACE = 31;         // a bit without a line of the bus

// The level of a trace: true for HIGH.
inline bool level(uint64_t state, uint8_t trace) {
  return ((state >> (63 - trace)) & 1) != 0;
}

inline uint16_t address(uint64_t state) {
  return (uint16_t)(state >> 48);
}

inline uint8_t data(uint64_t state) {
  return (uint8_t)(state >> 40);
}

// Writes the name of the control line behind a trace to `out`, terminated,
// and returns its length: at most MAX_NAME_LENGTH characters. LineList's
// namer, given a trace's number.
typedef LineList::Namer Namer;

const uint8_t MAX_NAME_LENGTH = LineList::MAX_NAME_LENGTH;  // "INT_ACK*"

// Room for all twelve control lines with the longest name, the commas
// between them and the end.
const uint8_t LOW_LINES_SIZE = 12 * MAX_NAME_LENGTH + 11 + 1;

// The control lines that read LOW, by name, separated by commas, in the
// order of the traces: "RD*,RAS*,INT*". A dash when none does. Every line
// that is not named reads HIGH.
//
// `out` holds `size` characters. A name that does not fit any more ends the
// list: it never ends inside a name.
inline void formatLowLines(uint64_t state, Namer namer, char* out, uint8_t size) {
  uint8_t used = 0;
  for (uint8_t trace = FIRST_CONTROL_TRACE; trace < TRACE_COUNT; trace++) {
    if (trace == UNUSED_TRACE || level(state, trace)) {
      continue;
    }
    char name[MAX_NAME_LENGTH + 1];
    const uint8_t length = namer(trace, name);
    const uint8_t needed = (uint8_t)(length + (used > 0 ? 1 : 0));
    if ((uint16_t)used + needed + 1 > size) {
      break;
    }
    if (used > 0) {
      out[used++] = ',';
    }
    for (uint8_t i = 0; i < length; i++) {
      out[used++] = name[i];
    }
  }
  if (used == 0 && size >= 2) {
    out[used++] = '-';
  }
  if (size > 0) {
    out[used] = '\0';
  }
}

}  // namespace BusSnapshot

#endif  // BUS_SNAPSHOT_H
