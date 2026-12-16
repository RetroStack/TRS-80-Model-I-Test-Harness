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

// Where the value of a label goes, after the `used` columns of its label: on
// the same line where the two fit, SAME_LINE; else on the next line, after
// the spaces of valueIndent(). "Quick probes: 28 passed" is 23: on 21
// columns "Quick probes:" and under it "  28 passed" (printLabelled(),
// Texts.h).
const uint8_t SAME_LINE = 0xFF;
inline uint8_t valueBreak(uint8_t columns, uint16_t used, uint16_t length) {
  return fitsOnLine(columns, (uint16_t)(used + length)) ? SAME_LINE : valueIndent(columns, length);
}

// A step of a run (docs/conventions.md, 2.5): its label while it runs,
// "Testing data bus...", completed on the same line by its result, " done",
// or a word and a detail in brackets, " OK (HIGH)". The label where it and
// the step's longest result fit the line; else the step's short label,
// "Data bus...", which leaves its word room on 21 columns (printStep(),
// Texts.h).
inline bool stepLabelFits(uint8_t columns, uint8_t labelLength, uint8_t longestResult) {
  return fitsOnLine(columns, (uint16_t)(labelLength + longestResult));
}

// Where a step's result of `length` characters breaks, after the `used`
// columns of its label: at `length`, not at all, where it fits; else before
// its detail in brackets, which begins at `detail` (" OK" and " (HIGH)"),
// where the word before it fits; else before the whole of it, at 0. What goes on the
// next line goes without its first space, after the spaces of
// valueIndent() (printStepResult(), Texts.h).
inline uint8_t stepResultBreak(uint8_t columns, uint8_t used, uint8_t detail, uint8_t length) {
  if (fitsOnLine(columns, (uint16_t)(used + length))) {
    return length;
  }
  if (detail < length && fitsOnLine(columns, (uint16_t)(used + detail))) {
    return detail;
  }
  return 0;
}

// The characters a number takes in decimal.
inline uint8_t digits(uint16_t value) {
  uint8_t count = 1;
  while (value >= 10) {
    value = (uint16_t)(value / 10);
    count++;
  }
  return count;
}

// A line under the cassette tests' "Did not pass:": "  Output levels: FAIL",
// two spaces, the step's name and a colon, a space and its word - 30 at the
// longest, "Input pulse rates" and "NO ANSWER". Where it does not fit
// (fitsOnLine()), the word goes under the name, after four spaces.
const uint8_t CASSETTE_STEP_NAME = 17;  // "Input pulse rates"
const uint8_t CASSETTE_STEP_WORD = 9;   // "NO ANSWER"
inline uint16_t notPassedLine(uint8_t nameLength, uint8_t wordLength) {
  return (uint16_t)(2 + nameLength + 2 + wordLength);
}

// The cassette tests' counts, "Passed 10, failed 1, no answer 0": 32 at
// most, as the counts of the eleven steps take four digits together at
// most. Where they do not fit, "no answer" and its count go under the rest
// (valueBreak()), never "no" at the end of one line and "answer" on the
// next: the rest, "no answer 11", is 12 at most, and what goes before it,
// "Passed 10, failed 1, ", 21.
const uint8_t CASSETTE_COUNTS_LEAD = 21;
const uint8_t CASSETTE_COUNTS_REST = 12;

// The VRAM suite's introduction, "Video RAM 3C00-3FFF (1KB), 19 passes":
// the range and a space, 20, and the size and the passes, 16 at most, which
// go under the range where the two do not fit (valueBreak()).
const uint8_t VRAM_INTRO_LEAD = 20;
const uint8_t VRAM_INTRO_REST = 16;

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
// line has room for both. The name alone fits beside its label on every
// panel but the two OLEDs: on their 21 columns the library's names since
// 2.x, "SSD1306 128x64 SPI", go under it (valueBreak()).
const uint8_t ABOUT_DISPLAY_LABEL = 9;  // "Display: "
inline bool displaySizeFits(uint8_t columns, uint8_t nameLength, uint8_t sizeLength) {
  return (uint16_t)ABOUT_DISPLAY_LABEL + nameLength + 2 + sizeLength + 1 <= columns;
}

// About's line of the board and the DRAM, "Board: Rev G   DRAM: 16KB", from
// the lengths of the two values: whether it fits. Where it does not - on 21
// columns, and "Board: Unknown   DRAM: not set", 30, on 26 - DRAM goes on a
// line of its own.
inline bool boardAndDramFit(uint8_t columns, uint8_t boardLength, uint8_t dramLength) {
  return fitsOnLine(columns, (uint16_t)(7 + boardLength + 9 + dramLength));
}

// About's memory: "Free, heap to stack:", "Least free since start:", "Used,
// at most:", "Usage, at most:" and their values, indented one; the longest,
// " Least free since start: 8191 bytes", is 35. Where it does not fit, all
// four take their short form, " Least free: 8191B" (18 at most), so that
// none breaks inside a word or a number: on 21 and 26 columns.
const uint8_t ABOUT_MEMORY_LINE = 35;
inline bool aboutMemoryShort(uint8_t columns) {
  return !fitsOnLine(columns, ABOUT_MEMORY_LINE);
}

// Diagnosis's counts of the parts in each state, "Suspect 4  Undecided 0":
// three lines on 39 columns and more, eight on the 21 of a 128x64 panel,
// where they pushed what the ledger concludes - a swap's verdict, the
// suspects, what failed, NEXT - onto later pages. Up to LEDGER_COUNTS_LAST
// columns the counts come after those (ledgerCountsLast()), and a state no
// part is in is left out, but Suspect: "Suspect 0" is the first thing looked
// for (ledgerCountShown()). The PARTS page lists every state there is.
const uint8_t LEDGER_COUNTS_LAST = 26;
inline bool ledgerCountsLast(uint8_t columns) {
  return columns <= LEDGER_COUNTS_LAST;
}
inline bool ledgerCountShown(uint8_t columns, uint8_t count, bool suspect) {
  return count != 0 || suspect || !ledgerCountsLast(columns);
}

}  // namespace ConsoleFit

#endif  // CONSOLE_FIT_H
