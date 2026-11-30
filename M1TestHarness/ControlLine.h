#ifndef CONTROL_LINE_H
#define CONTROL_LINE_H

// The twelve control lines of the expansion connector, in one order.
//
// The order is the bit position each line has in a mask of control lines:
// bit 0 is RAS, bit 11 is WAIT. Code that needs a line by number - a loop
// over them, a mask of stuck ones, a table of names - uses this enum and
// these functions instead of a switch or a number of its own. The pins are
// in ControlLines.h; this half has no Arduino dependency, so that the host
// headers count the lines from it as well.

#include <stdint.h>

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

// Probes.h numbers its probes of the stuck bus control lines RAS* to OUT* in
// this order (CONTROL_NOT_HIGH, CONTROL_NOT_LOW); it is a source of the
// fault tables and does not include this.
static_assert((uint8_t)ControlLine::RAS == 0 && (uint8_t)ControlLine::MUX == 1 &&
                  (uint8_t)ControlLine::CAS == 2 && (uint8_t)ControlLine::RD == 3 &&
                  (uint8_t)ControlLine::WR == 4 && (uint8_t)ControlLine::IN == 5 &&
                  (uint8_t)ControlLine::OUT == 6,
              "Probes.h numbers the bus control lines as ControlLine does");

namespace ControlLines {

const uint8_t COUNT = (uint8_t)ControlLine::COUNT;

// The first seven lines, RAS to OUT, are the ones the harness drives to run
// the bus while it owns it.
const uint8_t BUS_CONTROL_COUNT = (uint8_t)ControlLine::OUT + 1;

// The bit a line has in a mask of control lines.
constexpr uint16_t maskOf(ControlLine line) {
  return (uint16_t)(1U << (uint8_t)line);
}

}  // namespace ControlLines

#endif  // CONTROL_LINE_H
