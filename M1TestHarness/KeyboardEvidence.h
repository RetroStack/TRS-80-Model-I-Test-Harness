#ifndef KEYBOARD_EVIDENCE_H
#define KEYBOARD_EVIDENCE_H

// What the keyboard test can tell the parts ledger: which rows and columns
// of the matrix work, and which do not.
//
// A row of the matrix is an address line through a row driver - kb.Z1 for
// the rows of A0, A1, A4 and A5, kb.Z2 for A2, A3, A6 and A7, 74LS05s - and
// a column is a data bit through a column buffer, kb.Z3 or kb.Z4 (74LS368s;
// TRS80_M1_Info, keyboard.md). A key that went down shows that its row and
// its column work. A row or column none of whose keys did is not a fault by
// that alone - its keys may not have been pressed - so it counts as failed
// only once the operator has said so: on the Done page each line that
// registered nothing is listed, and the operator ticks the ones whose every
// key was pressed.
//
// No Arduino dependency: test/test_keyboard_evidence runs this as it is.

#include <stdint.h>

#include "./KeyTestState.h"
#include "./KeyboardLayout.h"
#include "./Probes.h"

namespace KeyboardEvidence {

// The positions of a row that have a key, and the columns that have one in
// any row.
inline uint8_t keysOf(uint8_t row) {
  uint8_t mask = 0;
  for (uint8_t column = 0; column < KeyboardLayout::COLUMNS; column++) {
    if (KeyboardLayout::hasKeyAt(row, column)) {
      mask = (uint8_t)(mask | (1 << column));
    }
  }
  return mask;
}

inline uint8_t columnsWithKeys() {
  uint8_t mask = 0;
  for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
    mask = (uint8_t)(mask | keysOf(row));
  }
  return mask;
}

inline uint8_t rowsWithKeys() {
  uint8_t mask = 0;
  for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
    if (keysOf(row) != 0) {
      mask = (uint8_t)(mask | (1 << row));
    }
  }
  return mask;
}

// The rows and the columns a key of which went down.
struct Seen {
  uint8_t rows;
  uint8_t columns;
};

inline Seen seenIn(const KeyTest::State& keys) {
  Seen seen = {0, 0};
  for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
    const uint8_t pressed = (uint8_t)(keysOf(row) & ~keys.notPressed(row));
    if (pressed != 0) {
      seen.rows = (uint8_t)(seen.rows | (1 << row));
      seen.columns = (uint8_t)(seen.columns | pressed);
    }
  }
  return seen;
}

// The Done page: the rows, then the columns, that registered nothing, one
// a line; UP and DOWN move, SELECT ticks the one at the cursor.
struct DonePage {
  uint8_t deadRows;
  uint8_t deadColumns;
  uint8_t tickedRows;
  uint8_t tickedColumns;
  uint8_t cursor;

  void begin(const Seen& seen) {
    deadRows = (uint8_t)(rowsWithKeys() & ~seen.rows);
    deadColumns = (uint8_t)(columnsWithKeys() & ~seen.columns);
    tickedRows = 0;
    tickedColumns = 0;
    cursor = 0;
  }

  uint8_t count() const {
    return (uint8_t)(bitCount(deadRows) + bitCount(deadColumns));
  }

  // The i-th line: a row or a column, and its number. False past the end.
  bool lineAt(uint8_t i, bool& isRow, uint8_t& index) const {
    for (uint8_t pass = 0; pass < 2; pass++) {
      const uint8_t dead = pass == 0 ? deadRows : deadColumns;
      for (uint8_t line = 0; line < 8; line++) {
        if ((dead & (1 << line)) == 0) {
          continue;
        }
        if (i == 0) {
          isRow = pass == 0;
          index = line;
          return true;
        }
        i--;
      }
    }
    return false;
  }

  bool ticked(uint8_t i) const {
    bool isRow = false;
    uint8_t index = 0;
    if (!lineAt(i, isRow, index)) {
      return false;
    }
    return ((isRow ? tickedRows : tickedColumns) & (1 << index)) != 0;
  }

  // The cursor one line up or down, held at the ends.
  void move(int8_t step) {
    const int16_t to = (int16_t)cursor + step;
    if (to >= 0 && to < count()) {
      cursor = (uint8_t)to;
    }
  }

  void tick() {
    bool isRow = false;
    uint8_t index = 0;
    if (!lineAt(cursor, isRow, index)) {
      return;
    }
    if (isRow) {
      tickedRows = (uint8_t)(tickedRows ^ (1 << index));
    } else {
      tickedColumns = (uint8_t)(tickedColumns ^ (1 << index));
    }
  }
};

// What is recorded: a pass for each line seen, a failure for each dead line
// ticked. The lines neither seen nor ticked say nothing.
struct Lines {
  uint8_t rowsPassed;
  uint8_t columnsPassed;
  uint8_t rowsFailed;
  uint8_t columnsFailed;

  // Nothing pressed and nothing ticked: nothing to record, and the test has
  // not run.
  bool empty() const {
    return (rowsPassed | columnsPassed | rowsFailed | columnsFailed) == 0;
  }
};

inline Lines linesOf(const Seen& seen, const DonePage& page) {
  Lines lines;
  lines.rowsPassed = seen.rows;
  lines.columnsPassed = seen.columns;
  lines.rowsFailed = (uint8_t)(page.tickedRows & page.deadRows);
  lines.columnsFailed = (uint8_t)(page.tickedColumns & page.deadColumns);
  return lines;
}

// The probes of the lines: KEY_ROW and KEY_COLUMN, by line.
inline void note(const Lines& lines, Probes::Findings& findings) {
  findings.noteBits(Probes::KEY_ROW, 0, (uint8_t)(lines.rowsPassed | lines.rowsFailed),
                    lines.rowsFailed);
  findings.noteBits(Probes::KEY_COLUMN, 0, (uint8_t)(lines.columnsPassed | lines.columnsFailed),
                    lines.columnsFailed);
}

}  // namespace KeyboardEvidence

#endif  // KEYBOARD_EVIDENCE_H
