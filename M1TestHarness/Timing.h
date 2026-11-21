#ifndef TIMING_H
#define TIMING_H

// Time arithmetic on the millis() counter.
//
// No Arduino dependency: callers pass millis() in, so the host tests in
// test/test_timing run this as it is. Everything is uint32_t on purpose.
// millis() is 32 bits wide on the target and wraps after 49.7 days; unsigned
// 32-bit subtraction wraps the same way, on the target and on a host whose
// unsigned long is 64 bits wide.

#include <stdint.h>

namespace Timing {

// True when intervalMs or more has passed since `since`. Correct across the
// wrap of the counter. Never write this as `now >= since + intervalMs`.
inline bool elapsed(uint32_t now, uint32_t since, uint32_t intervalMs) {
  return (uint32_t)(now - since) >= intervalMs;
}

}  // namespace Timing

// A timer that fires once.
class OneShotTimer {
 public:
  OneShotTimer() : _since(0), _delayMs(0), _armed(false) {}

  // Start, or restart, the delay.
  void arm(uint32_t now, uint32_t delayMs) {
    _since = now;
    _delayMs = delayMs;
    _armed = true;
  }

  void cancel() {
    _armed = false;
  }

  bool isArmed() const {
    return _armed;
  }

  // True exactly once, on the first call after the delay has passed.
  bool due(uint32_t now) {
    if (!_armed || !Timing::elapsed(now, _since, _delayMs)) {
      return false;
    }
    _armed = false;
    return true;
  }

 private:
  uint32_t _since;
  uint32_t _delayMs;
  bool _armed;
};

#endif  // TIMING_H
