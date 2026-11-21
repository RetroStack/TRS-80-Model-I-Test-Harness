#ifndef PRESENCE_H
#define PRESENCE_H

// Whether a Model I is running at the other end of the cable.
//
// The bus check listens before it touches anything. A running Z80 starts a
// memory cycle every few microseconds: RAS* and RD* change between almost any
// two looks at them, thousands of times in the few milliseconds this takes. A
// machine that is switched off, a cable that is not plugged in, or a CPU that
// stands still - held in reset, without a clock - leaves the two lines where
// they are.
//
// What this is for: a machine that is off reads as a row of stuck lines, and
// without this the check reports it like a board full of faults. It only
// listens. It does not decide what is tested: a machine whose CPU does not
// run is what the checks that follow are for.
//
// No Arduino dependency: the host tests in test/test_presence run this.

#include <stdint.h>

namespace Presence {

// How often the lines changed between `samples` looks at them.
struct Activity {
  uint16_t samples;
  uint16_t rasEdges;
  uint16_t rdEdges;
};

// How often the check looks: on the Mega about ten milliseconds.
const uint16_t SAMPLES = 4000;

// Fewer changes than this on both lines are not a machine. An input with
// nothing connected can follow the mains: a change or two in the time the
// check listens.
const uint16_t MIN_EDGES = 16;

// Looks at both lines `samples` times. `io.ras()` and `io.rd()` return the
// level of the line, true for HIGH; they must only read.
template <typename Io>
Activity listen(Io& io, uint16_t samples) {
  Activity activity = {samples, 0, 0};
  if (samples == 0) {
    return activity;
  }
  bool ras = io.ras();
  bool rd = io.rd();
  for (uint16_t i = 1; i < samples; i++) {
    const bool rasNow = io.ras();
    const bool rdNow = io.rd();
    activity.rasEdges = (uint16_t)(activity.rasEdges + (rasNow != ras ? 1 : 0));
    activity.rdEdges = (uint16_t)(activity.rdEdges + (rdNow != rd ? 1 : 0));
    ras = rasNow;
    rd = rdNow;
  }
  return activity;
}

// One line that moves is enough: the other may be the fault that is looked
// for.
inline bool running(const Activity& activity) {
  return activity.rasEdges >= MIN_EDGES || activity.rdEdges >= MIN_EDGES;
}

}  // namespace Presence

#endif  // PRESENCE_H
