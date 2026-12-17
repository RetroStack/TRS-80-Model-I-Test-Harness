#ifndef KEYBOARD_LAYOUT_H
#define KEYBOARD_LAYOUT_H

// The Model I keyboard: which key sits where in the key matrix, and how the
// keys are arranged on the machine.
//
// No Arduino dependency (FlashData.h stands in for flash access on the
// host): test/test_keyboard_layout checks the two tables against each other.

#include <stdint.h>

#include "./FlashData.h"
#include "./memory_map.h"

namespace KeyboardLayout {

// ---------------------------------------------------------------------------
// The matrix
// ---------------------------------------------------------------------------

const uint8_t ROWS = 8;
const uint8_t COLUMNS = 8;
const uint8_t LABEL_SIZE = 4;  // the longest labels, "ENT", "CLR", "BRK", "SHF", and the end

// The address at which a row of the matrix is read: address line r selects
// row r.
inline uint16_t rowAddress(uint8_t row) {
  return (uint16_t)(MemoryMap::KEYBOARD_FIRST | (1 << row));
}

// The key at each position. Row r is read at rowAddress(r), and a pressed key
// sets data bit c. An empty label: no key at that position.
const char LABELS[ROWS][COLUMNS][LABEL_SIZE] PROGMEM = {
    {"@", "A", "B", "C", "D", "E", "F", "G"},             // row 0 (0x3801)
    {"H", "I", "J", "K", "L", "M", "N", "O"},             // row 1 (0x3802)
    {"P", "Q", "R", "S", "T", "U", "V", "W"},             // row 2 (0x3804)
    {"X", "Y", "Z", "", "", "", "", ""},                  // row 3 (0x3808)
    {"0", "1", "2", "3", "4", "5", "6", "7"},             // row 4 (0x3810)
    {"8", "9", ":", ";", ",", "-", ".", "/"},             // row 5 (0x3820)
    {"ENT", "CLR", "BRK", "UP", "DN", "LT", "RT", "SP"},  // row 6 (0x3840)
    {"SHF", "", "", "", "", "", "", ""}                   // row 7 (0x3880)
};

// Copies the label of a matrix position to `out`, which holds LABEL_SIZE
// characters.
__attribute__((noinline)) inline void copyLabel(uint8_t row, uint8_t column, char* out) {
  strncpy_P(out, LABELS[row][column], LABEL_SIZE);
  out[LABEL_SIZE - 1] = '\0';
}

// Whether there is a key at this position.
inline bool hasKeyAt(uint8_t row, uint8_t column) {
  return pgm_read_byte(&LABELS[row][column][0]) != '\0';
}

// The positions of a row that have a key: bit c for column c.
inline uint8_t keysOf(uint8_t row) {
  uint8_t mask = 0;
  for (uint8_t column = 0; column < COLUMNS; column++) {
    if (hasKeyAt(row, column)) {
      mask = (uint8_t)(mask | (1 << column));
    }
  }
  return mask;
}

// ---------------------------------------------------------------------------
// The keyboard as it is laid out on the machine
// ---------------------------------------------------------------------------

// A key's position in the matrix, in one byte.
constexpr uint8_t keyAt(uint8_t row, uint8_t column) {
  return (uint8_t)((row << 3) | column);
}

inline uint8_t rowOf(uint8_t key) {
  return (uint8_t)(key >> 3);
}

inline uint8_t columnOf(uint8_t key) {
  return (uint8_t)(key & 0x07);
}

const uint8_t SPACE_KEY = keyAt(6, 7);

// The keys in the order they are drawn: five rows, each from left to right.
// SHIFT is one position in the matrix and two keys on the keyboard.
const uint8_t DRAWN_KEYS[] PROGMEM = {
    // 1 2 3 4 5 6 7 8 9 0 : - BREAK
    keyAt(4, 1), keyAt(4, 2), keyAt(4, 3), keyAt(4, 4), keyAt(4, 5), keyAt(4, 6), keyAt(4, 7),
    keyAt(5, 0), keyAt(5, 1), keyAt(4, 0), keyAt(5, 2), keyAt(5, 5), keyAt(6, 2),
    // UP Q W E R T Y U I O P @ LEFT RIGHT
    keyAt(6, 3), keyAt(2, 1), keyAt(2, 7), keyAt(0, 5), keyAt(2, 2), keyAt(2, 4), keyAt(3, 1),
    keyAt(2, 5), keyAt(1, 1), keyAt(1, 7), keyAt(2, 0), keyAt(0, 0), keyAt(6, 5), keyAt(6, 6),
    // DOWN A S D F G H J K L ; ENTER CLEAR
    keyAt(6, 4), keyAt(0, 1), keyAt(2, 3), keyAt(0, 4), keyAt(0, 6), keyAt(0, 7), keyAt(1, 0),
    keyAt(1, 2), keyAt(1, 3), keyAt(1, 4), keyAt(5, 3), keyAt(6, 0), keyAt(6, 1),
    // SHIFT Z X C V B N M , . / SHIFT
    keyAt(7, 0), keyAt(3, 2), keyAt(3, 0), keyAt(0, 3), keyAt(2, 6), keyAt(0, 2), keyAt(1, 6),
    keyAt(1, 5), keyAt(5, 4), keyAt(5, 6), keyAt(5, 7), keyAt(7, 0),
    // the space bar
    keyAt(6, 7)};
const uint8_t DRAWN_KEY_COUNT = 53;  // host tests only
static_assert(sizeof(DRAWN_KEYS) / sizeof(DRAWN_KEYS[0]) == DRAWN_KEY_COUNT, "every key drawn");

// One row of the drawing, top to bottom: which of DRAWN_KEYS it holds, and
// how far it is set in from the left edge of the keyboard, in eighths of the
// distance from one key to the next. The rows of the machine are staggered:
// the number row begins a little more than a key in, the home row and the
// one below it half a key, the space bar four and a half. How many pixels
// that is depends on the display (KeyGeometry.h).
struct DrawnRow {
  uint8_t first;
  uint8_t count;
  uint8_t offsetEighths;
};

const DrawnRow DRAWN_ROWS[] PROGMEM = {
    {0, 13, 9}, {13, 14, 0}, {27, 13, 4}, {40, 12, 4}, {52, 1, 36}};
const uint8_t DRAWN_ROW_COUNT = 5;

inline DrawnRow drawnRow(uint8_t index) {
  DrawnRow row;
  memcpy_P(&row, &DRAWN_ROWS[index], sizeof(row));
  return row;
}

inline uint8_t drawnKey(uint8_t index) {
  return pgm_read_byte(&DRAWN_KEYS[index]);
}

// The label of a key in the drawing: its label in the matrix, except that the
// space bar is wide enough for its name. `out` holds DRAWN_LABEL_SIZE
// characters.
const uint8_t DRAWN_LABEL_SIZE = 6;
const char SPACE_BAR_LABEL[DRAWN_LABEL_SIZE] PROGMEM = "SPACE";

inline void copyDrawnLabel(uint8_t key, char* out) {
  if (key == SPACE_KEY) {
    strcpy_P(out, SPACE_BAR_LABEL);
  } else {
    copyLabel(rowOf(key), columnOf(key), out);
  }
}

}  // namespace KeyboardLayout

#endif  // KEYBOARD_LAYOUT_H
