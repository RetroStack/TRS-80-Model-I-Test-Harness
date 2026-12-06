#ifndef BOARDSIM_COUNTER_CHIPS_H
#define BOARDSIM_COUNTER_CHIPS_H

// The two counters of the Expansion Interface's timer chain, each seen from
// its pins. BoardSim.h reads the pins and puts the outputs on their nets.
// Its floppy controller is in FloppyChips.h.
//
// No Arduino dependency. C++11.

#include <stdint.h>

namespace BoardSim {

// "Not seen yet": the first step of a chip finds no edge, whatever the level.
const uint8_t LEVEL_UNKNOWN = 2;

// A 7490: a divide-by-two and a divide-by-five, each counting on the falling
// edge of its own clock. Wired output to clock they divide by ten.
struct Divider7490 {
  uint8_t q0;     // the divide-by-two
  uint8_t fives;  // the divide-by-five: 0 to 4 on Q1 (low bit), Q2, Q3
  uint8_t lastCp0;
  uint8_t lastCp1;

  void powerUp(uint32_t seed) {
    q0 = (uint8_t)(seed & 1);
    fives = (uint8_t)((seed >> 1) % 5);
    lastCp0 = LEVEL_UNKNOWN;
    lastCp1 = LEVEL_UNKNOWN;
  }

  // reset0: both "reset to 0" inputs high; set9: both "set to 9" inputs high,
  // which wins. Returns Q0 in bit 0 up to Q3 in bit 3.
  uint8_t step(uint8_t cp0, uint8_t cp1, bool reset0, bool set9) {
    if (set9) {
      q0 = 1;
      fives = 4;
    } else if (reset0) {
      q0 = 0;
      fives = 0;
    } else {
      if (lastCp0 == 1 && cp0 == 0) {
        q0 = (uint8_t)(q0 ^ 1);
      }
      if (lastCp1 == 1 && cp1 == 0) {
        fives = (uint8_t)((fives + 1) % 5);
      }
    }
    lastCp0 = cp0;
    lastCp1 = cp1;
    return (uint8_t)(q0 | (fives << 1));
  }
};

// Half a 4518: a decade counter that counts on the rising edge of its clock
// while its enable is high - or on the falling edge of its enable while the
// clock is low, which is how a chain of them is wired: Q4 of one stage into
// the enable of the next.
struct Counter4518 {
  uint8_t count;  // 0 to 9 on Q1 (low bit) to Q4
  uint8_t lastClock;
  uint8_t lastEnable;

  void powerUp(uint32_t seed) {
    count = (uint8_t)(seed % 10);
    lastClock = LEVEL_UNKNOWN;
    lastEnable = LEVEL_UNKNOWN;
  }

  uint8_t step(uint8_t clock, uint8_t enable, bool reset) {
    if (reset) {
      count = 0;
    } else if ((lastClock == 0 && clock == 1 && enable == 1) ||
               (lastEnable == 1 && enable == 0 && clock == 0)) {
      count = (uint8_t)((count + 1) % 10);
    }
    lastClock = clock;
    lastEnable = enable;
    return count;
  }
};

}  // namespace BoardSim

#endif  // BOARDSIM_COUNTER_CHIPS_H
