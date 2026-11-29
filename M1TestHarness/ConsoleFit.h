#ifndef CONSOLE_FIT_H
#define CONSOLE_FIT_H

// What fits a line of the console. The console is the display's width less
// a pixel at each side, 6 pixels to the character (Texts.cpp): from 21
// columns on a 128-pixel panel to 79 on a 480-pixel one. A line that does
// not fit is broken at the character - inside a checksum, a chip's name, a
// word - so the lines that would not fit the narrowest panels take another
// form there. No Arduino dependency: test/test_console_fit runs this.

#include <stdint.h>

namespace ConsoleFit {

const uint8_t MAX_COLUMNS = 80;  // the widest panel shows 79

// The console's columns on a display `widthPx` pixels wide.
inline uint8_t columns(uint16_t widthPx) {
  const uint16_t columns = widthPx > 2 ? (uint16_t)((widthPx - 2) / 6) : 1;
  return columns > MAX_COLUMNS ? MAX_COLUMNS : (uint8_t)columns;
}

// Whether the verdict line keeps its frame, "=== RESULT: FAIL ===": eight
// characters more than "RESULT: FAIL". "RESULT: INCONCLUSIVE" is 20 and fits
// 21 columns; framed it is 28. A line that just fits is not wrapped.
inline bool verdictFramed(uint8_t columns, uint8_t whatLength, uint8_t wordLength) {
  return (uint16_t)whatLength + 2 + wordLength + 8 <= columns;
}

// "ROM A 0000-0FFF: 0xAE5D" is 23. Where it does not fit, the sum goes
// without its "0x": a column of a table (conventions 2.2).
const uint8_t ROM_SUM_LINE = 23;
inline bool romSumPrefixed(uint8_t columns) {
  return columns >= ROM_SUM_LINE;
}

// A list of names after a lead, "IC References: Z48,Z47,...": whether a
// name of `length` and its comma still fit a line that has `used` columns.
inline bool nameFits(uint8_t used, uint8_t length, uint8_t columns) {
  return (uint16_t)used + 1 + length <= columns;
}

// EI Check's rows: a label padded to 28 columns and PASS or FAIL. Below 32
// the label goes alone and the word under it.
const uint8_t EI_ROW = 32;
inline bool eiRowOnOneLine(uint8_t columns) {
  return columns >= EI_ROW;
}

}  // namespace ConsoleFit

#endif  // CONSOLE_FIT_H
