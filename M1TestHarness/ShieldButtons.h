#ifndef SHIELD_BUTTONS_H
#define SHIELD_BUTTONS_H

// The shield test: which of the shield's six buttons are down, which have
// been seen down since the screen opened, when MENU leaves a screen whose
// job it is to show that MENU works, and the screen's small form.
//
// No Arduino dependency (FlashData.h stands in for flash access on the
// host): the host tests in test/test_shield_buttons run this.

#include <stdint.h>

#include "./Bits.h"
#include "./FlashData.h"
#include "./FlashList.h"
#include "./TextBuilder.h"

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

// Takes the levels read now, a 1 for every button that is down, and the
// presses the library has handed the screen since the last call (its
// actionTaken()). A press counts as seen once the library has taken it,
// and the button shows down from then until it is let go. A level that went
// down after the library's last poll waits for its next one: the redraw it
// would start blocks the loop for longer than a press may last (about 0.7 s
// on a 480x320 panel), and the library would never see that press. Returns
// whether anything changed that the screen shows.
inline bool update(State& state, uint8_t levels, uint8_t taken) {
  taken = (uint8_t)(taken & ALL);
  const uint8_t down = (uint8_t)(levels & ALL & (state.down | taken));
  const uint8_t seen = (uint8_t)(state.seen | taken);
  const bool changed = down != state.down || seen != state.seen;
  state.down = down;
  state.seen = seen;
  return changed;
}

inline uint8_t count(uint8_t mask) {
  return bitCount((uint8_t)(mask & ALL));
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

// The names of the buttons in `mask`, a space between two, or a dash for
// none.
inline void addNames(TextBuilder& text, uint8_t mask) {
  const uint8_t start = text.used;
  for (uint8_t button = 0; button < COUNT; button++) {
    if (((mask >> button) & 1) == 0) {
      continue;
    }
    if (text.used != start) {
      text.add(' ');
    }
    text.addFlash(NAMES[button]);
  }
  if (text.used == start) {
    text.add('-');
  }
}

// "UP RT": the names of the buttons in `mask`, or a dash for none. `out`
// holds NAMES_SIZE characters.
inline void formatNames(uint8_t mask, char* out) {
  TextBuilder text(out, NAMES_SIZE);
  addNames(text, mask);
}

// The directions of the stick, by JoystickDirection.
constexpr char DIRECTIONS[] PROGMEM =
    "centre\0"
    "left\0"
    "right\0"
    "up\0"
    "down\0"
    "up-left\0"
    "up-right\0"
    "down-left\0"
    "down-right\0";
const uint8_t DIRECTION_COUNT = 9;
static_assert(FlashList::entries(DIRECTIONS) == DIRECTION_COUNT, "one name a direction");

// The stick as the screen shows it: whether one was found at power-on, the
// direction it is held in (JoystickDirection) and whether its button is
// down.
struct Stick {
  bool found;
  uint8_t direction;
  bool pressed;
};

// The name of a direction; centre for one there is not.
inline const char* directionName(uint8_t direction) {
  return FlashList::nth(DIRECTIONS, direction < DIRECTION_COUNT ? direction : 0);
}

// ---------------------------------------------------------------------------
// The small form, for the panels 128 pixels high or lower:
//
//   Down: UP RT              "-" for none, "all six" for all
//   Seen 2 of 6, not yet:    "All six buttons seen." once they are,
//   M SEL DN LT              and this line goes
//   Stick: down-right +      "none" without one, "+" while its button is down
//   MENU twice: back.
//
// At most SMALL_LINES lines of SMALL_COLUMNS characters in every state.
// The screen pages in auto-clear, where a 128x64 page holds six lines
// (Paging::pageLines()): one is left for a line about the stick.
// ---------------------------------------------------------------------------

const uint8_t SMALL_COLUMNS = 21;
const uint8_t SMALL_LINES = 5;
const uint8_t SMALL_LINE_SIZE = SMALL_COLUMNS + 1;

// How a line of the small form is printed: the screen picks the ink.
enum class Look : uint8_t { TEXT, WARN, PASS, PROMPT };

const char SMALL_DOWN[] PROGMEM = "Down: ";
const char SMALL_ALL_DOWN[] PROGMEM = "all six";
const char SMALL_SEEN[] PROGMEM = "Seen ";
const char SMALL_NOT_YET[] PROGMEM = " of 6, not yet:";
const char SMALL_ALL_SEEN[] PROGMEM = "All six buttons seen.";
const char SMALL_STICK[] PROGMEM = "Stick: ";
const char SMALL_NO_STICK[] PROGMEM = "none";
const char SMALL_STICK_PRESSED[] PROGMEM = " +";
const char SMALL_BACK[] PROGMEM = "MENU twice: back.";
static_assert(sizeof(SMALL_ALL_SEEN) <= SMALL_LINE_SIZE && sizeof(SMALL_BACK) <= SMALL_LINE_SIZE,
              "a line of the small form fits 21 columns");
static_assert(COUNT == 6, "the small form says six");

// How many lines the small form has now.
inline uint8_t smallLineCount(const State& state) {
  return allSeen(state) ? SMALL_LINES - 1 : SMALL_LINES;
}

// Line `line` of the small form (0 first, below smallLineCount()) into
// `out`, which holds SMALL_LINE_SIZE characters. Returns how it is printed.
inline Look smallLine(const State& state, const Stick& stick, uint8_t line, char* out) {
  TextBuilder text(out, SMALL_LINE_SIZE);
  if (line >= 2 && allSeen(state)) {
    line++;  // no line of what is missing
  }
  switch (line) {
    case 0:
      text.addFlash(SMALL_DOWN);
      if ((state.down & ALL) == ALL) {
        text.addFlash(SMALL_ALL_DOWN);
      } else {
        addNames(text, state.down);
      }
      return Look::TEXT;
    case 1:
      if (allSeen(state)) {
        text.addFlash(SMALL_ALL_SEEN);
        return Look::PASS;
      }
      text.addFlash(SMALL_SEEN);
      text.number(count(state.seen));
      text.addFlash(SMALL_NOT_YET);
      return Look::WARN;
    case 2:
      addNames(text, missing(state));
      return Look::WARN;
    case 3:
      text.addFlash(SMALL_STICK);
      if (!stick.found) {
        text.addFlash(SMALL_NO_STICK);
        return Look::TEXT;
      }
      text.addFlash(directionName(stick.direction));
      if (stick.pressed) {
        text.addFlash(SMALL_STICK_PRESSED);
      }
      return Look::TEXT;
    default:
      text.addFlash(SMALL_BACK);
      return Look::PROMPT;
  }
}

}  // namespace ShieldButtons

#endif  // SHIELD_BUTTONS_H
