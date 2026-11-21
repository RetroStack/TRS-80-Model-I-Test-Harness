#ifndef CONTROL_LINES_H
#define CONTROL_LINES_H

// The twelve control lines of the expansion connector, in one order.
//
// The order is the bit position each line has in a mask of control lines:
// bit 0 is RAS, bit 11 is WAIT. Code that needs a line by number - a loop
// over them, a mask of stuck ones, a table of names - uses this enum and
// these functions instead of a switch of its own.
//
// SYS_RES and INT_ACK are inputs of the harness only: config() and write()
// leave them alone.

#include <Arduino.h>

enum class ControlLine : uint8_t {
  RAS,
  MUX,
  CAS,
  RD,
  WR,
  IN,
  OUT,
  SYS_RES,
  INT_ACK,
  INT,
  TEST,
  WAIT,
  COUNT
};

namespace ControlLines {

const uint8_t COUNT = (uint8_t)ControlLine::COUNT;

// The first seven lines, RAS to OUT, are the ones the harness drives to run
// the bus while it owns it.
const uint8_t BUS_CONTROL_COUNT = 7;

// The bit a line has in a mask of control lines.
inline uint16_t maskOf(ControlLine line) {
  return (uint16_t)(1U << (uint8_t)line);
}

// The level on the line: HIGH or LOW.
uint8_t read(ControlLine line);

// The direction of the harness's pin: INPUT or OUTPUT.
void config(ControlLine line, uint8_t mode);

// The level the pin drives as an output. On an input: HIGH switches the
// pull-up on, LOW off.
void write(ControlLine line, uint8_t level);

// Lets go of a line: input, pull-up off. Direction first, so that a pin which
// was driving HIGH never drives LOW on the way.
void release(ControlLine line);

// Lets go of RAS to OUT, in that order.
void releaseBusControl();

// The line's name, for every text that names it - a menu row, a result, a
// log line: "RAS*", "MUX", "CAS*", "RD*", "WR*", "IN*", "OUT*", "SYS_RES*",
// "INT_ACK*", "INT*", "TEST*", "WAIT*". The asterisk marks a line whose
// active level is LOW; MUX is the one that is active HIGH.
const __FlashStringHelper* name(ControlLine line);

// The line in at most three characters, for a label with no room for its
// name: "RAS", "MUX", "CAS", "RD", "WR", "IN", "OUT", "RST" (SYS_RES*), "IAK"
// (INT_ACK*), "INT", "TST" (TEST*), "WAI" (WAIT*).
const __FlashStringHelper* shortName(ControlLine line);

}  // namespace ControlLines

#endif  // CONTROL_LINES_H
