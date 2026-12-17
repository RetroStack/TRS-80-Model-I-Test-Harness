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

  // Start, or restart, the delay. Not inlined: one copy for its many callers.
  __attribute__((noinline)) void arm(uint32_t now, uint32_t delayMs) {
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

  // How much of the delay has passed at `now`, 0 to 100: what a progress bar
  // shows of the wait. 0 when nothing is pending - not armed, cancelled, or
  // due() has said so. The delays are seconds: the product stays in 32 bits.
  uint8_t percent(uint32_t now) const {
    if (!_armed) {
      return 0;
    }
    const uint32_t passed = now - _since;
    return passed >= _delayMs ? (uint8_t)100 : (uint8_t)(passed * 100UL / _delayMs);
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

// Lets an input that keeps being reported through at a set rate: the first
// report at once, then one per interval for as long as they keep coming.
class RepeatGuard {
 public:
  RepeatGuard() : _last(0), _seen(false) {}

  // True when the report at `now` is to be acted on.
  bool accept(uint32_t now, uint32_t intervalMs) {
    if (_seen && !Timing::elapsed(now, _last, intervalMs)) {
      return false;
    }
    _seen = true;
    _last = now;
    return true;
  }

 private:
  uint32_t _last;
  bool _seen;
};

// What a press does to a question that a second press answers.
enum class Confirm : uint8_t {
  IGNORED,    // the stick that asked, still pushed: it does not answer
  ASKED,      // the first press, or one after the question lapsed: it asks
  CONFIRMED,  // the second press, while the question is open: go ahead
};

// A question that a second press answers: "press again within 3 s". The
// first press arms it; a press while it is open is the answer; a press once
// it has lapsed asks again. A screen that shows the question - a row's value
// - draws it again when lapsed() says so.
class ConfirmWindow {
 public:
  // Every question the harness asks this way, and the notification that asks.
  static const uint16_t WINDOW_MS = 3000;

  ConfirmWindow() : _since(0), _armed(false) {}

  // A press on what the question is about, at `now`. While it is open the
  // press answers - CONFIRMED, and the window closes - unless `deliberate`
  // (pressIsDeliberate(), Buttons.h) says it is the stick that asked, still
  // pushed: IGNORED. `deliberate` is asked then only. Otherwise the press
  // asks: ASKED, and the window is armed. What a screen shows and logs for
  // each is the screen's.
  Confirm press(uint32_t now, bool (*deliberate)()) {
    if (isOpen(now)) {
      if (!deliberate()) {
        return Confirm::IGNORED;
      }
      close();
      return Confirm::CONFIRMED;
    }
    arm(now);
    return Confirm::ASKED;
  }

  void arm(uint32_t now) {
    _since = now;
    _armed = true;
  }

  // Answered, or let go: nothing is pending any more.
  void close() {
    _armed = false;
  }

  // Asked and not lapsed: a press now is the answer.
  bool isOpen(uint32_t now) const {
    return _armed && !Timing::elapsed(now, _since, WINDOW_MS);
  }

  // Asked and neither answered nor seen to lapse by lapsed().
  bool isArmed() const {
    return _armed;
  }

  // True exactly once, on the first call after the window has lapsed
  // unanswered.
  // Not inlined: three callers.
  __attribute__((noinline)) bool lapsed(uint32_t now) {
    if (!_armed || !Timing::elapsed(now, _since, WINDOW_MS)) {
      return false;
    }
    _armed = false;
    return true;
  }

 private:
  uint32_t _since;
  bool _armed;
};

// The question of a ConfirmWindow about one choice: which item of a list
// (a menu row, a cell of a bar) and which of its options. Only a press that
// chooses the same option of the same item, while the window is open,
// answers it.
class PendingChoice {
 public:
  static const uint8_t NONE = 0xFF;

  PendingChoice() : _item(NONE), _option(0) {}

  void arm(uint8_t item, uint8_t option, uint32_t now) {
    _item = item;
    _option = option;
    _window.arm(now);
  }

  void close() {
    _item = NONE;
    _window.close();
  }

  // This choice answers the question that is open.
  bool answers(uint8_t item, uint8_t option, uint32_t now) const {
    return _item == item && _option == option && _window.isOpen(now);
  }

  // The question is about this item, asked and not seen to lapse: its row
  // or cell says "Again?".
  bool waitsOn(uint8_t item) const {
    return _item == item;
  }

  bool waitsOn(uint8_t item, uint8_t option) const {
    return _item == item && _option == option;
  }

  // True exactly once, when the question has lapsed unanswered.
  bool lapsed(uint32_t now) {
    if (!_window.lapsed(now)) {
      return false;
    }
    _item = NONE;
    return true;
  }

 private:
  uint8_t _item;
  uint8_t _option;
  ConfirmWindow _window;
};

#endif  // TIMING_H
