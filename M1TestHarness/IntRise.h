#ifndef INT_RISE_H
#define INT_RISE_H

// INT*, read once it has had time to rise.
//
// EI Check reads INT* right after the read of 37E0 that lets it go
// (EiChecks::checkClock). Alone on the cable only the Mega's pull-up, 20 to
// 50 kOhm, raises the line: against the bus and the cable a time constant of
// some 15 microseconds, the figure the bus check works with
// (DiagnosticConsole.cpp). Read sooner, a line that has been let go still
// reads LOW. An estimate from the project's own figures, not a measurement
// (TODO.md, "To check on real hardware").
//
// No Arduino dependency: test/test_ei_checks.

#include <stdint.h>

namespace IntRise {

// As long as the bus check gives its lines to come back up.
const uint16_t WAIT_US = 300;

// An Io for EiChecks::checkClock whose intLow() waits WAIT_US before it
// reads. Everything else is handed on. Io needs, beside what checkClock
// asks of it, pauseMicros(us).
template <typename Io>
struct Settled {
  Io& io;

  uint8_t read(uint16_t address) {
    return io.read(address);
  }
  void write(uint16_t address, uint8_t value) {
    io.write(address, value);
  }
  void pause(uint32_t ms) {
    io.pause(ms);
  }
  uint32_t millis() const {
    return io.millis();
  }
  void pull(uint8_t value) {
    io.pull(value);
  }
  bool intLow() {
    io.pauseMicros(WAIT_US);
    return io.intLow();
  }
};

}  // namespace IntRise

#endif  // INT_RISE_H
