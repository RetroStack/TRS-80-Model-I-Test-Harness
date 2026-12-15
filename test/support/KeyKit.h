#ifndef KEY_KIT_H
#define KEY_KIT_H

// What the host tests of the keyboard tester's state share: a state begun
// with no key closed, and every key of the keyboard pressed and let go but
// some. KeyTestState.h is a source of the fault tables, so these are here.

#include <stdint.h>

#include "KeyTestState.h"
#include "KeyboardLayout.h"

namespace KeyKit {

inline KeyTest::State freshKeys() {
  const uint8_t nothingClosed[KeyboardLayout::ROWS] = {0};
  KeyTest::State keys;
  keys.begin(nothingClosed);
  return keys;
}

// Every key pressed and let go, a row at a time, but those `skip` holds: a
// mask of columns for each row.
inline void pressAllBut(KeyTest::State& keys, const uint8_t skip[KeyboardLayout::ROWS]) {
  for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
    for (uint8_t column = 0; column < KeyboardLayout::COLUMNS; column++) {
      if (KeyboardLayout::hasKeyAt(row, column) && (skip[row] & (1 << column)) == 0) {
        keys.press(row, column);
        keys.release(row, column);
      }
    }
  }
}

// A fresh state with every key pressed and let go but those of one row.
inline KeyTest::State allButRow(uint8_t row) {
  uint8_t skip[KeyboardLayout::ROWS] = {0};
  skip[row] = 0xFF;
  KeyTest::State keys = freshKeys();
  pressAllBut(keys, skip);
  return keys;
}

// The same with the keys of one column left out.
inline KeyTest::State allButColumn(uint8_t column) {
  uint8_t skip[KeyboardLayout::ROWS];
  for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
    skip[row] = (uint8_t)(1 << column);
  }
  KeyTest::State keys = freshKeys();
  pressAllBut(keys, skip);
  return keys;
}

}  // namespace KeyKit

#endif  // KEY_KIT_H
