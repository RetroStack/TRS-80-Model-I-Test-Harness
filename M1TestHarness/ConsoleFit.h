#ifndef CONSOLE_FIT_H
#define CONSOLE_FIT_H

// What fits a line of the console. The console is the display's width less
// a pixel at each side, 6 pixels to the character (Texts.cpp): from 21
// columns on a 128-pixel panel to 79 on a 480-pixel one. A line that does
// not fit is broken at the character - inside a checksum, a chip's name, a
// word - so the lines that would not fit the narrowest panels take another
// form there. No Arduino dependency: test/test_console_fit runs this.

#include <stdint.h>

#include "./DisplayBasics.h"

namespace ConsoleFit {

const uint8_t MAX_COLUMNS = 80;  // the widest panel shows 79

// The console's columns on a display `widthPx` pixels wide.
inline uint8_t columns(uint16_t widthPx) {
  const uint16_t columns = widthPx > 2 ? (uint16_t)((widthPx - 2) / DisplayBasics::FONT_WIDTH) : 1;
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

// ROM Dump's line for an area while it is sent: "ROM A 0000-0FFF..." and its
// sum, " 0xAE5D", or " stopped" - 26 at most. Where that does not fit, the
// line is "ROM A..." and the sum, whose range ROM Detection shows: on the
// 128x64 panels, where the long one broke inside the sum.
const uint8_t ROM_DUMP_LINE = 26;
inline bool romDumpLineFits(uint8_t columns) {
  return columns >= ROM_DUMP_LINE;
}

// Whether a line of `length` characters - a label and its value - fits a
// line of `columns` whole. A line that just fits is not wrapped. Where it
// does not, the value goes on a line of its own (valueIndent()).
inline bool fitsOnLine(uint8_t columns, uint16_t length) {
  return length <= columns;
}

// The indent of a value of `length` characters on a line of its own, under
// its label: 2 where that still fits, else none. A ROM set's name is up to
// 21 characters, the line of a 128x64 panel.
inline uint8_t valueIndent(uint8_t columns, uint16_t length) {
  return fitsOnLine(columns, (uint16_t)(2 + length)) ? 2 : 0;
}

// "ROM Type: ", ROM Detection's label for the set it found.
const uint8_t ROM_TYPE_LABEL = 10;

// A line under the cassette tests' "Did not pass:": "  Output levels: FAIL",
// two spaces, the step's name and a colon, a space and its word - 30 at the
// longest, "Input pulse rates" and "NO ANSWER". Where it does not fit
// (fitsOnLine()), the word goes under the name, after four spaces.
const uint8_t CASSETTE_STEP_NAME = 17;  // "Input pulse rates"
const uint8_t CASSETTE_STEP_WORD = 9;   // "NO ANSWER"
inline uint16_t notPassedLine(uint8_t nameLength, uint8_t wordLength) {
  return (uint16_t)(2 + nameLength + 2 + wordLength);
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

// About's display line, "Display: ST7796S 480x320 (480x320)": the driver's
// name, which tells the images apart, and the size in brackets where the
// line has room for both. The name alone fits every panel but the two OLEDs:
// on their 21 columns the library's names since 2.x, "SSD1306 128x64 SPI",
// take a second line.
inline bool displaySizeFits(uint8_t columns, uint8_t nameLength, uint8_t sizeLength) {
  return (uint16_t)9 + nameLength + 2 + sizeLength + 1 <= columns;
}

}  // namespace ConsoleFit

#endif  // CONSOLE_FIT_H
