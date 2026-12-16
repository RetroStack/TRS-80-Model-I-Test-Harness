#ifndef BUS_SNAPSHOT_H
#define BUS_SNAPSHOT_H

// The state of the Model I's bus as the library reads it in one word, and
// that word as text for the log; and which lines the harness drives, in a
// word of the same layout.
//
// Model1.getStateData() packs the lines from bit 63 down: A15-A0, D7-D0,
// seven bus-control lines (RD*, WR*, IN*, OUT*, RAS*, CAS*, MUX), one bit
// that is not a line of the bus - the library puts the level of pin 17 there,
// edge pin 39 (docs/constraints.md, section 21), which this does not show -
// and five system lines (SYS_RES*, INT_ACK*, INT*, TEST*, WAIT*). The
// oscilloscope draws them in this order, one trace per bit: trace n is bit
// 63 - n. The library packs each line's direction at the bit of its level,
// 1 for an output (Model1LowLevel.h, getStateConfigData()): the same helpers
// read a word of directions.
//
// No Arduino dependency: the host tests in test/test_bus_snapshot run this.

#include <stdint.h>

#include "./LineList.h"

namespace BusSnapshot {

const uint8_t TRACE_COUNT = 37;
const uint8_t LAST_TRACE_BIT = 63 - (TRACE_COUNT - 1);  // 27, WAIT*'s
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

// The traces from the control lines on, as the low bits of a word: bit 0
// the last trace, WAIT*'s, bit 12 RD*'s - bits 39 to 27 of the state. In
// sixteen bits, where the 64 of the state cost a shift each to read.
inline uint16_t controlsOf(uint64_t state) {
  return (uint16_t)((state >> LAST_TRACE_BIT) & 0x1FFF);
}

// The control lines whose bit in `controls` (controlsOf()) is `set` - set,
// or clear - by name, separated by commas, in the order of the traces:
// "RD*,RAS*,INT*". A dash when there is none.
//
// `out` holds `size` characters. A name that does not fit any more ends the
// list: it never ends inside a name.
inline void formatLines(uint16_t controls, bool set, Namer namer, char* out, uint8_t size) {
  uint8_t used = 0;
  for (uint8_t trace = FIRST_CONTROL_TRACE; trace < TRACE_COUNT; trace++) {
    const bool high = ((controls >> (TRACE_COUNT - 1 - trace)) & 1) != 0;
    if (trace == UNUSED_TRACE || high != set) {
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

// The control lines that read LOW in getStateData(), as formatLines() names
// them. Every line that is not named reads HIGH.
inline void formatLowLines(uint64_t state, Namer namer, char* out, uint8_t size) {
  formatLines(controlsOf(state), false, namer, out, size);
}

// Room for the control lines that are outputs in a word of directions, and
// the end, on a line of at most 100 characters after "Scope: snapshot out
// addr=FFFF data=FF ctrl=": 57 characters. The ten lines the harness can
// drive fit with room to spare; SYS_RES* and INT_ACK* are never outputs
// while the oscilloscope shows (ControlLines.cpp).
const uint8_t OUT_LINES_SIZE =
    100 - (sizeof("Scope: snapshot out addr=FFFF data=FF ctrl=") - 1) + 1;

}  // namespace BusSnapshot

#endif  // BUS_SNAPSHOT_H
