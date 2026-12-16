#ifndef SHIELD_BUTTONS_H
#define SHIELD_BUTTONS_H

// The shield test: which of the shield's six buttons are down, which have
// been seen down since the screen opened, which directions of the joystick
// and its button have been seen, when MENU leaves a screen whose job it is
// to show that MENU works, and the screen's small form.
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
  uint16_t stickSeen;   // the joystick's parts seen since then, see STICK_PARTS

  State() : down(0), seen(0), menuPresses(0), stickSeen(0) {}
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
constexpr char NAMES[] PROGMEM =
    "M\0"
    "SEL\0"
    "UP\0"
    "DN\0"
    "LT\0"
    "RT\0";
static_assert(FlashList::entries(NAMES) == COUNT, "one name a button");

// Room for all six names, the spaces between them and the end.
const uint8_t NAMES_SIZE = 18;

// The names of the bits set in `mask` - bit n is entry `first` + n of the
// flash list `list` - a space between two, or a dash for none. One copy for
// the buttons and the stick.
__attribute__((noinline)) inline void addListed(TextBuilder& text, uint16_t mask, const char* list,
                                                uint8_t first) {
  const uint8_t start = text.used;
  for (uint8_t bit = 0; mask != 0; bit++, mask = (uint16_t)(mask >> 1)) {
    if ((mask & 1) == 0) {
      continue;
    }
    if (text.used != start) {
      text.add(' ');
    }
    text.addFlash(FlashList::nth(list, (uint8_t)(first + bit)));
  }
  if (text.used == start) {
    text.add('-');
  }
}

// The names of the buttons in `mask`, a space between two, or a dash for
// none.
inline void addNames(TextBuilder& text, uint8_t mask) {
  addListed(text, (uint8_t)(mask & ALL), NAMES, 0);
}

// "UP RT": the names of the buttons in `mask`, or a dash for none. `out`
// holds NAMES_SIZE characters.
inline void formatNames(uint8_t mask, char* out) {
  TextBuilder text(out, NAMES_SIZE);
  addNames(text, mask);
}

// The directions of the stick, by JoystickDirection, and after them its
// button, as the log names it (formatStickMissing()).
constexpr char DIRECTIONS[] PROGMEM =
    "centre\0"
    "left\0"
    "right\0"
    "up\0"
    "down\0"
    "up-left\0"
    "up-right\0"
    "down-left\0"
    "down-right\0"
    "button\0";
const uint8_t DIRECTION_COUNT = 9;
static_assert(FlashList::entries(DIRECTIONS) == DIRECTION_COUNT + 1,
              "one name a direction, and the button's");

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

// What a trial of the joystick has seen of it: its eight directions, bit
// direction - 1, and its button, bit 8. Centre is none of them.
const uint8_t STICK_PARTS = 9;
const uint16_t STICK_ALL = (uint16_t)((1u << STICK_PARTS) - 1);
const uint16_t STICK_BUTTON = (uint16_t)(1u << (STICK_PARTS - 1));
static_assert(DIRECTION_COUNT == STICK_PARTS, "eight directions and centre, eight and the button");

// Takes the stick as it is held now, where one was found: its direction
// and its button join what has been seen of it. Returns whether that grew.
inline bool update(State& state, const Stick& stick) {
  uint16_t seen = state.stickSeen;
  if (stick.found && stick.direction != 0 && stick.direction < DIRECTION_COUNT) {
    seen = (uint16_t)(seen | (1u << (stick.direction - 1)));
  }
  if (stick.found && stick.pressed) {
    seen = (uint16_t)(seen | STICK_BUTTON);
  }
  const bool changed = seen != state.stickSeen;
  state.stickSeen = seen;
  return changed;
}

inline uint8_t stickCount(const State& state) {
  return (uint8_t)(bitCount((uint8_t)state.stickSeen) + ((state.stickSeen & STICK_BUTTON) != 0));
}

// Room for the parts of the stick not seen: eight of the nine names - all
// nine are "all" - the spaces between them and the end, 61 with "up" seen.
const uint8_t STICK_NAMES_SIZE = 61;

const char STICK_ALL_MISSING[] PROGMEM = "all";

// "left down-right button": the parts of the stick not seen yet, a space
// between two, "all" for every one of them, a dash for none. `out` holds
// STICK_NAMES_SIZE characters. For the log line Shield Test writes when it
// closes, which stays within 100 characters with any of them.
inline void formatStickMissing(const State& state, char* out) {
  TextBuilder text(out, STICK_NAMES_SIZE);
  const uint16_t missing = (uint16_t)(STICK_ALL & ~state.stickSeen);
  if (missing == STICK_ALL) {
    text.addFlash(STICK_ALL_MISSING);
    return;
  }
  addListed(text, missing, DIRECTIONS, 1);  // bit 0 is "left", bit 8 the button
}

// ---------------------------------------------------------------------------
// The small form, for the panels 128 pixels high or lower:
//
//   Down: UP RT              "-" for none, "all six" for all
//   Seen 2 of 6, not yet:    "All six buttons seen." once they are,
//   M SEL DN LT              and this line goes
//   Stick: down-right +      "none" without one, "+" while its button is down
//   Stick seen: 3 of 9       with a stick only: its directions and button
//   MENU twice: back.
//
// At most SMALL_LINES lines of SMALL_COLUMNS characters in every state:
// the screen pages in auto-clear, where a 128x64 page holds six lines
// (Paging::pageLines()).
// ---------------------------------------------------------------------------

const uint8_t SMALL_COLUMNS = 21;
const uint8_t SMALL_LINES = 6;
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
const char SMALL_STICK_SEEN[] PROGMEM = "Stick seen: 0 of 9";
const uint8_t SMALL_STICK_DIGIT = 12;  // the 0, which the count takes
const char SMALL_BACK[] PROGMEM = "MENU twice: back.";
static_assert(sizeof(SMALL_ALL_SEEN) <= SMALL_LINE_SIZE && sizeof(SMALL_BACK) <= SMALL_LINE_SIZE,
              "a line of the small form fits 21 columns");
static_assert(COUNT == 6 && STICK_PARTS == 9, "the small form says six, and nine");

// How many lines the small form has now.
inline uint8_t smallLineCount(const State& state, const Stick& stick) {
  return (uint8_t)(SMALL_LINES - (allSeen(state) ? 1 : 0) - (stick.found ? 0 : 1));
}

// "Stick seen: 3 of 9" into `out`, which holds SMALL_LINE_SIZE characters,
// as the small form has it and the large one too.
inline Look stickSeenLine(const State& state, char* out) {
  static_assert(sizeof(SMALL_STICK_SEEN) <= SMALL_LINE_SIZE, "the line fits 21 columns");
  const uint8_t seen = stickCount(state);
  strcpy_P(out, SMALL_STICK_SEEN);
  out[SMALL_STICK_DIGIT] = (char)('0' + seen);
  return seen == STICK_PARTS ? Look::PASS : Look::WARN;
}

// Line `line` of the small form (0 first, below smallLineCount()) into
// `out`, which holds SMALL_LINE_SIZE characters. Returns how it is printed.
inline Look smallLine(const State& state, const Stick& stick, uint8_t line, char* out) {
  TextBuilder text(out, SMALL_LINE_SIZE);
  if (line >= 2 && allSeen(state)) {
    line++;  // no line of what is missing
  }
  if (line >= 4 && !stick.found) {
    line++;  // no tally of a stick there is not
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
    case 4:
      return stickSeenLine(state, out);
    default:
      text.addFlash(SMALL_BACK);
      return Look::PROMPT;
  }
}

}  // namespace ShieldButtons

#endif  // SHIELD_BUTTONS_H
