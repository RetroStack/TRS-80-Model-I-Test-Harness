#ifndef KEY_WATCH_H
#define KEY_WATCH_H

// The keyboard tester's hands-off watch (LEFT): for a minute nobody touches
// the keyboard, and a key that goes down meanwhile has closed by itself - a
// contact that closes now and then, which the tester otherwise shows only
// while someone is looking. A key that closes during the watch is the
// watch's: logged, listed at its end, and never counted as pressed. The
// tester's tally (KeyTest::State) does not hear of it, and so neither the
// Done page nor the ledger does.
//
// No Arduino dependency: test/test_key_watch runs it. KeyTestState.h and
// KeyboardLayout.h, sources of the fault tables, are only read.

#include <stdint.h>

#include "./Bits.h"
#include "./KeyTestState.h"
#include "./KeyboardLayout.h"

namespace KeyWatch {

// How long a watch lasts: LEFT again ends it sooner.
const uint8_t SECONDS = 60;
const uint32_t LENGTH_MS = SECONDS * 1000UL;

class Watch {
 public:
  Watch() : _since(0), _on(false) {
    _forget();
  }

  // LEFT: the watch begins at `now`, with no key closed yet.
  void start(uint32_t now) {
    _since = now;
    _on = true;
    _forget();
  }

  // Its end: what closed stays for count() and closedIn().
  void stop() {
    _on = false;
  }

  bool on() const {
    return _on;
  }

  // Whole seconds since it began, at most SECONDS. Not inlined: the one
  // division for the log, the progress bar and the end.
  __attribute__((noinline)) uint8_t second(uint32_t now) const {
    const uint32_t seconds = (now - _since) / 1000UL;
    return seconds < SECONDS ? (uint8_t)seconds : SECONDS;
  }

  // Whether its time is up at `now`.
  bool over(uint32_t now) const {
    return _on && second(now) == SECONDS;
  }

  // How much of it has passed, 0 to 100: the progress bar, a step a second.
  uint8_t percent(uint32_t now) const {
    return (uint8_t)(second(now) * 5u / 3u);
  }

  // A key went down at this position. During the watch it is noted - a
  // position without a key is not - and true; outside one, nothing and
  // false.
  bool closed(uint8_t row, uint8_t column) {
    if (!_on) {
      return false;
    }
    if (KeyboardLayout::hasKeyAt(row, column)) {
      _closed[row] = (uint8_t)(_closed[row] | (1 << column));
    }
    return true;
  }

  // How many keys closed during the last watch, or this one so far.
  uint8_t count() const {
    uint8_t keys = 0;
    for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
      keys = (uint8_t)(keys + bitCount(_closed[row]));
    }
    return keys;
  }

  // The keys of a row of the matrix that closed: a bit for each column, as
  // KeyTest::formatLabels() takes them.
  uint8_t closedIn(uint8_t row) const {
    return _closed[row];
  }

 private:
  uint32_t _since;
  bool _on;
  uint8_t _closed[KeyboardLayout::ROWS];  // a bit for each key that closed

  void _forget() {
    for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
      _closed[row] = 0;
    }
  }
};

// A key went down. During a watch it is the watch's, and the tester's tally
// is not told: a key that closed by itself was not tested. Outside one it is
// the tally's. What State::press() says - a key pressed for the first time -
// and false during a watch.
inline bool keyDown(Watch& watch, KeyTest::State& keys, uint8_t row, uint8_t column) {
  return !watch.closed(row, column) && keys.press(row, column);
}

}  // namespace KeyWatch

#endif  // KEY_WATCH_H
