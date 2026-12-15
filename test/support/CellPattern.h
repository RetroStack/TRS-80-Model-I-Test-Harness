#ifndef CELL_PATTERN_H
#define CELL_PATTERN_H

// A bit for every cell of a memory chip that depends on each of its address
// lines, so that a cell read at a wrong address shows: what the host tests of
// the board model's RAM chips write and read back (test_boardsim_chips, on a
// chip alone, and test_boardsim_engine, on a board).

#include <stdint.h>

namespace CellPattern {

inline uint8_t bitOf(uint16_t cell) {
  uint8_t parity = 0;
  for (uint8_t i = 0; i < 14; i++) {
    parity = (uint8_t)(parity ^ ((cell >> i) & 1));
  }
  return (uint8_t)(parity ^ ((cell % 3) == 0 ? 1 : 0));
}

}  // namespace CellPattern

#endif  // CELL_PATTERN_H
