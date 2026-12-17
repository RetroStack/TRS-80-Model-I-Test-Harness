#ifndef SOAK_H
#define SOAK_H

// A RAM suite run again and again until the operator holds MENU: for a
// fault that comes only when the chips are warm, or now and then. SELECT at
// the suite's start asks for it (RAMTestSuiteConsole).
//
// Each run of the whole suite is a lap. Only the laps that ran to their end
// count: the one MENU stops is dropped, errors and all, as a run stopped by
// MENU gives no verdict. A failure in any lap that counts fails the soak,
// and what it found goes to the parts ledger with the rest. A soak stopped
// in its first lap has no lap that counts: it ends as a stopped run, with no
// verdict and its counts kept chip by chip.
//
// No Arduino dependency: test/test_soak runs it.

#include <stdint.h>

namespace Soak {

const uint8_t REPORT_MINUTES = 10;  // a line in the log this often
const uint32_t MS_PER_MINUTE = 60000UL;

inline uint16_t minuteOf(uint32_t ms) {
  const uint32_t minute = ms / MS_PER_MINUTE;
  return minute > 0xFFFF ? (uint16_t)0xFFFF : (uint16_t)minute;
}

struct Laps {
  uint16_t done;         // laps that ran to their end
  uint16_t failing;      // of them, the ones that found something
  uint16_t firstMinute;  // when the first failing lap ended, from the start
  uint16_t lastMinute;   // and the last
  uint16_t reported;     // the minute of the last progress line

  void clear() {
    done = 0;
    failing = 0;
    firstMinute = 0;
    lastMinute = 0;
    reported = 0;
  }

  // A lap ran to its end, `ms` after the soak began. Not inlined: the RAM
  // suites and HW Detection's soak share one copy.
  __attribute__((noinline)) void lapEnded(bool failed, uint32_t ms) {
    done = (uint16_t)(done < 0xFFFF ? done + 1 : done);
    if (!failed) {
      return;
    }
    const uint16_t minute = minuteOf(ms);
    if (failing == 0) {
      firstMinute = minute;
    }
    lastMinute = minute;
    failing = (uint16_t)(failing < 0xFFFF ? failing + 1 : failing);
  }

  // Whether a progress line is due `ms` after the soak began: once in every
  // ten minutes, the first at ten.
  bool reportDue(uint32_t ms) {
    const uint16_t minute = minuteOf(ms);
    if (minute < (uint16_t)(reported + REPORT_MINUTES)) {
      return false;
    }
    reported = (uint16_t)(minute - minute % REPORT_MINUTES);
    return true;
  }

  bool failed() const {
    return failing != 0;
  }
};

}  // namespace Soak

#endif  // SOAK_H
