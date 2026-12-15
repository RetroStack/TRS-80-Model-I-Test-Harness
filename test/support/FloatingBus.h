#ifndef FLOATING_BUS_H
#define FLOATING_BUS_H

// The bus of a cable with nothing at its other end, or of a machine that is
// off, as the harness's own pins make it (docs/constraints.md, section 20):
// every read returns what they hold - the level a test starts with, then the
// pull-ups of the last byte written, sent or pulled. INT* is never pulled
// low, and time passes only when asked to. A light io for the algorithms that
// take one; boardsim/BareCable.h's BareCableMachine is the same cable in the
// board model, pin by pin.

#include <stdint.h>

struct FloatingBus {
  explicit FloatingBus(uint8_t startingLevel) : level(startingLevel), now(0), writes(0) {}

  uint8_t read(uint16_t) {
    return level;
  }
  void write(uint16_t, uint8_t value) {
    level = value;
    writes++;
  }
  uint8_t in(uint8_t) {
    return level;
  }
  void out(uint8_t, uint8_t value) {
    level = value;
  }
  void pull(uint8_t value) {
    level = value;
  }
  void pause(uint32_t ms) {
    now += ms;
  }
  uint32_t millis() const {
    return now;
  }
  bool intLow() {
    return false;
  }

  uint8_t level;    // what a read returns
  uint32_t now;     // the milliseconds paused
  uint16_t writes;  // memory writes
};

#endif  // FLOATING_BUS_H
