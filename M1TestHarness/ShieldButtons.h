#ifndef SHIELD_BUTTONS_H
#define SHIELD_BUTTONS_H

// The shield test: which of the shield's six buttons are down, which have
// been seen down since the screen opened, and when MENU leaves a screen
// whose job it is to show that MENU works.
//
// No Arduino dependency (FlashData.h stands in for flash access on the
// host): the host tests in test/test_shield_buttons run this.

#include <stdint.h>

#include "./FlashData.h"

namespace ShieldButtons {

// The buttons, as bits of a mask: bit 0 is MENU.
enum Button : uint8_t { MENU, SELECT, UP, DOWN, LEFT, RIGHT, COUNT };
const uint8_t ALL = (uint8_t)((1 << COUNT) - 1);

struct State {
  uint8_t down;         // down right now
  uint8_t seen;         // seen down since the screen opened
  uint8_t menuPresses;  // presses of MENU so far, see menuLeaves()

  State() : down(0), seen(0), menuPresses(0) {}
};

// Takes the levels read now, a 1 for every button that is down. Returns
// whether anything changed that the screen shows.
inline bool update(State& state, uint8_t downNow) {
  downNow = (uint8_t)(downNow & ALL);
  const bool changed = downNow != state.down;
  state.down = downNow;
  state.seen = (uint8_t)(state.seen | downNow);
  return changed;
}

inline uint8_t count(uint8_t mask) {
  uint8_t buttons = 0;
  for (uint8_t button = 0; button < COUNT; button++) {
    buttons = (uint8_t)(buttons + ((mask >> button) & 1));
  }
  return buttons;
}

// The buttons that have not been seen down yet.
inline uint8_t missing(const State& state) {
  return (uint8_t)(ALL & ~state.seen);
}

inline bool allSeen(const State& state) {
  return missing(state) == 0;
}

// The first press of MENU is the test of that button and stays on the
// screen; the second one leaves, and every one after it.
inline bool menuLeaves(State& state) {
  if (state.menuPresses < 2) {
    state.menuPresses++;
  }
  return state.menuPresses >= 2;
}

// The buttons as the footers name them (docs/conventions.md, section 2.4).
const char NAMES[COUNT][4] PROGMEM = {"M", "SEL", "UP", "DN", "LT", "RT"};

// Room for all six names, the spaces between them and the end.
const uint8_t NAMES_SIZE = 18;

// "UP RT": the names of the buttons in `mask`, or a dash for none. `out`
// holds NAMES_SIZE characters.
inline void formatNames(uint8_t mask, char* out) {
  uint8_t used = 0;
  for (uint8_t button = 0; button < COUNT; button++) {
    if (((mask >> button) & 1) == 0) {
      continue;
    }
    if (used > 0) {
      out[used++] = ' ';
    }
    for (uint8_t i = 0;; i++) {
      const char c = (char)pgm_read_byte(&NAMES[button][i]);
      if (c == '\0') {
        break;
      }
      out[used++] = c;
    }
  }
  if (used == 0) {
    out[used++] = '-';
  }
  out[used] = '\0';
}

}  // namespace ShieldButtons

#endif  // SHIELD_BUTTONS_H
