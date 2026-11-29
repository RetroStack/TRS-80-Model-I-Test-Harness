#ifndef KEY_TEST_STATE_H
#define KEY_TEST_STATE_H

// What the keyboard tester knows about each key: whether it is down, whether
// it has been pressed, and whether it was already closed when the test
// began. One bit per matrix position for each of these.
//
// No Arduino dependency: test/test_key_test_state runs this as it is.

#include <stdint.h>

#include "./KeyboardLayout.h"

namespace KeyTest {

// How a key is shown. The first that applies, from the bottom up.
enum class Look : uint8_t {
  UNTESTED,         // not pressed yet
  TESTED,           // has been pressed and released
  DOWN,             // held right now
  CLOSED_AT_ENTRY,  // was closed when the test began and has not opened since
};

// What the keys that were never pressed have in common.
enum class SharedLine : uint8_t {
  NONE,
  ROW,     // one row of the matrix: an address line of the keyboard
  COLUMN,  // one column: a data bit
};

// "ENT CLR BRK UP DN LF RT SP" and the end.
const uint8_t ROW_LABELS_SIZE = 27;

// Writes the labels of the keys in `mask` of a row to `out` (ROW_LABELS_SIZE
// characters), separated by spaces. Positions without a key are left out.
inline void formatLabels(uint8_t row, uint8_t mask, char* out) {
  uint8_t used = 0;
  for (uint8_t column = 0; column < KeyboardLayout::COLUMNS; column++) {
    if ((mask & (1 << column)) == 0 || !KeyboardLayout::hasKeyAt(row, column)) {
      continue;
    }
    if (used > 0) {
      out[used++] = ' ';
    }
    char label[KeyboardLayout::LABEL_SIZE];
    KeyboardLayout::copyLabel(row, column, label);
    for (uint8_t i = 0; label[i] != '\0'; i++) {
      out[used++] = label[i];
    }
  }
  out[used] = '\0';
}

class State {
 public:
  State() {
    clear();
  }

  // The test begins. `rows` is what each row of the matrix reads now: bit c
  // of rows[r] is set when the key at row r, column c is closed. Those keys
  // are closed at entry - held by the operator, or stuck.
  void begin(const uint8_t rows[KeyboardLayout::ROWS]) {
    clear();
    for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
      _down[row] = rows[row];
      _closedAtEntry[row] = rows[row];
    }
  }

  // A key went down. True when it had not been pressed before.
  bool press(uint8_t row, uint8_t column) {
    const uint8_t bit = (uint8_t)(1 << column);
    const bool isNew = KeyboardLayout::hasKeyAt(row, column) && (_tested[row] & bit) == 0;
    _down[row] |= bit;
    _tested[row] |= bit;
    _dirty[row] |= bit;
    return isNew;
  }

  // A key came up. One that was closed at entry has now been seen both ways.
  void release(uint8_t row, uint8_t column) {
    const uint8_t bit = (uint8_t)(1 << column);
    if (_closedAtEntry[row] & bit) {
      _closedAtEntry[row] &= (uint8_t)~bit;
      _tested[row] |= bit;
    }
    _down[row] &= (uint8_t)~bit;
    _dirty[row] |= bit;
  }

  // Forgets which keys were pressed. What is down stays down, and a key that
  // is down counts as pressed once it is released.
  void resetProgress() {
    for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
      _tested[row] = (uint8_t)(_down[row] & ~_closedAtEntry[row]);
    }
  }

  Look look(uint8_t row, uint8_t column) const {
    const uint8_t bit = (uint8_t)(1 << column);
    if (_closedAtEntry[row] & bit) {
      return Look::CLOSED_AT_ENTRY;
    }
    if (_down[row] & bit) {
      return Look::DOWN;
    }
    return (_tested[row] & bit) ? Look::TESTED : Look::UNTESTED;
  }

  bool anyDown() const {
    for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
      if (_down[row] != 0) {
        return true;
      }
    }
    return false;
  }

  // The positions of a row that were closed at entry and have not opened.
  uint8_t closedAtEntry(uint8_t row) const {
    return _closedAtEntry[row];
  }

  // How many keys were closed at entry: positions without a key are not
  // counted, though a data line held high closes them too.
  uint8_t closedAtEntryCount() const {
    uint8_t count = 0;
    for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
      count = (uint8_t)(count + bits((uint8_t)(_closedAtEntry[row] & keysOf(row))));
    }
    return count;
  }

  // All 64 positions closed, the twelve without a key among them: that is
  // not the keyboard. The Model I is off, or the bus or the decoding is at
  // fault.
  bool everyPositionClosedAtEntry() const {
    for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
      if (_closedAtEntry[row] != 0xFF) {
        return false;
      }
    }
    return true;
  }

  // Whether a key's look has changed since clearDirty(). Not cleared by
  // asking: two keys of the drawing can be the same position (SHIFT).
  bool isDirty(uint8_t row, uint8_t column) const {
    return (_dirty[row] & (1 << column)) != 0;
  }

  // Host tests only.
  bool anyDirty() const {
    for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
      if (_dirty[row] != 0) {
        return true;
      }
    }
    return false;
  }

  void clearDirty() {
    for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
      _dirty[row] = 0;
    }
  }

  // The number of keys on the keyboard, and how many of them were pressed.
  // Positions without a key do not count.
  static uint8_t keyCount() {
    uint8_t count = 0;
    for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
      count = (uint8_t)(count + bits(keysOf(row)));
    }
    return count;
  }

  uint8_t testedCount() const {
    uint8_t count = 0;
    for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
      count = (uint8_t)(count + bits((uint8_t)(_tested[row] & keysOf(row))));
    }
    return count;
  }

  // The keys of a row that were never pressed.
  uint8_t notPressed(uint8_t row) const {
    return (uint8_t)(keysOf(row) & ~_tested[row]);
  }

  // Whether the keys that were never pressed all lie in one row or in one
  // column of the matrix - then that line is the suspect, not the keys.
  // `index` is the row or column. Two keys at least: one key says nothing.
  SharedLine notPressedShare(uint8_t& index) const {
    uint8_t rowsUsed = 0;
    uint8_t columns = 0;
    uint8_t count = 0;
    uint8_t lastRow = 0;
    for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
      const uint8_t mask = notPressed(row);
      if (mask != 0) {
        rowsUsed++;
        lastRow = row;
        columns |= mask;
        count = (uint8_t)(count + bits(mask));
      }
    }
    if (count < 2) {
      return SharedLine::NONE;
    }
    if (rowsUsed == 1) {
      index = lastRow;
      return SharedLine::ROW;
    }
    if (bits(columns) == 1) {
      index = 0;
      while ((columns & (1 << index)) == 0) {
        index++;
      }
      return SharedLine::COLUMN;
    }
    return SharedLine::NONE;
  }

 private:
  uint8_t _down[KeyboardLayout::ROWS];
  uint8_t _tested[KeyboardLayout::ROWS];
  uint8_t _closedAtEntry[KeyboardLayout::ROWS];
  uint8_t _dirty[KeyboardLayout::ROWS];

  void clear() {
    for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
      _down[row] = 0;
      _tested[row] = 0;
      _closedAtEntry[row] = 0;
      _dirty[row] = 0;
    }
  }

  static uint8_t bits(uint8_t mask) {
    uint8_t count = 0;
    for (; mask != 0; mask >>= 1) {
      count = (uint8_t)(count + (mask & 1));
    }
    return count;
  }

  // The positions of a row that have a key.
  static uint8_t keysOf(uint8_t row) {
    uint8_t mask = 0;
    for (uint8_t column = 0; column < KeyboardLayout::COLUMNS; column++) {
      if (KeyboardLayout::hasKeyAt(row, column)) {
        mask |= (uint8_t)(1 << column);
      }
    }
    return mask;
  }
};

}  // namespace KeyTest

#endif  // KEY_TEST_STATE_H
