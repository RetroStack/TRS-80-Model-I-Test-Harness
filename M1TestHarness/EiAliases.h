#ifndef EI_ALIASES_H
#define EI_ALIASES_H

// The clock's bit at 37E1, 37E2 and 37E3. The interface decodes neither A0
// nor A1 in its 37E0 group (docs/constraints.md, section 13a), so each of
// them answers as 37E0 does: the bit set once the clock has asked, and
// cleared by the read. Shown on EI Check, not judged: no fault of the board
// models makes them differ from 37E0, which EiChecks.h asks about.
//
// Each is read twice, 30 ms after the clock last asked: the first read must
// find the bit set, the second find it cleared by the first - unless a tick
// fell just then, so once more, as EiChecks::clearsAt() does. The clock ticks
// every 25 ms whatever is read, and EI Check comes here at nearly the same
// phase of it every run: without the third read, a tick between the two
// would cost one alias its answer every time. A bus that nothing drives
// holds what it last read, which gives the same value each time, never set
// and then clear.
//
// `io`: read(address), pause(ms) - as in EiWrites.h.
//
// No Arduino dependency: test/test_ei_aliases runs it on a fake interface.

#include <stdint.h>

#include "./EiChecks.h"

namespace EiAliases {

const uint16_t FIRST = EiChecks::STATUS + 1;
const uint8_t COUNT = 3;  // 37E1, 37E2, 37E3
const uint8_t ALL = 0x07;
const uint8_t CLOCK_BIT = EiChecks::CLOCK_BIT;
const uint8_t SET_MS = EiChecks::TICK_WAIT_MS;  // the clock asks every 25 ms

// Bit n: 37E1 + n answered as 37E0 does.
template <typename Io>
uint8_t check(Io& io) {
  uint8_t answered = 0;
  for (uint8_t i = 0; i < COUNT; i++) {
    const uint16_t address = (uint16_t)(FIRST + i);
    io.pause(SET_MS);
    const bool set = (io.read(address) & CLOCK_BIT) != 0;
    const bool cleared = (io.read(address) & CLOCK_BIT) == 0;
    if (set && (cleared || (io.read(address) & CLOCK_BIT) == 0)) {
      answered = (uint8_t)(answered | (1 << i));
    }
  }
  return answered;
}

}  // namespace EiAliases

#endif  // EI_ALIASES_H
