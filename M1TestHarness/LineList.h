#ifndef LINE_LIST_H
#define LINE_LIST_H

// The names of the bus lines, and the text of a list of them: "A1, A2, A12".
//
// Every line carries its own name. A list that printed the prefix once and
// then bare numbers ("A1 2") could not be told from a single line ("A12").
// The list is cut into pieces that fit a display line, between names, never
// inside one.
//
// No Arduino dependency: the host tests in test/test_line_list run this.

#include <stdint.h>

#include "./ControlLine.h"
#include "./FlashData.h"
#include "./FlashList.h"

namespace LineList {

// Writes the name of line `index` to `out`, terminated, and returns its
// length. A name is at most MAX_NAME_LENGTH characters.
typedef uint8_t (*Namer)(uint8_t index, char* out);

const uint8_t MAX_NAME_LENGTH = 8;  // "INT_ACK*"

// The names of the data and address lines: a letter and the line's number.
inline uint8_t numberedName(char prefix, uint8_t index, char* out) {
  uint8_t length = 0;
  out[length++] = prefix;
  if (index >= 10) {
    out[length++] = (char)('0' + index / 10);
  }
  out[length++] = (char)('0' + index % 10);
  out[length] = '\0';
  return length;
}

inline uint8_t dataLineName(uint8_t index, char* out) {
  return numberedName('D', index, out);
}

inline uint8_t addressLineName(uint8_t index, char* out) {
  return numberedName('A', index, out);
}

// The names of the twelve control lines, in ControlLine's order, for every
// text that names one - a menu row, a result, a log line, the ledger: "RAS*",
// "MUX", "CAS*", "RD*", "WR*", "IN*", "OUT*", "SYS_RES*", "INT_ACK*", "INT*",
// "TEST*", "WAIT*". The asterisk marks a line whose active level is LOW; MUX
// is the one that is active HIGH. A list in flash (FlashList.h), there once
// however many files include this.
inline const char* controlLineNames() {
  static constexpr char NAMES[] PROGMEM =
      "RAS*\0"
      "MUX\0"
      "CAS*\0"
      "RD*\0"
      "WR*\0"
      "IN*\0"
      "OUT*\0"
      "SYS_RES*\0"
      "INT_ACK*\0"
      "INT*\0"
      "TEST*\0"
      "WAIT*\0";
  static_assert(FlashList::entries(NAMES) == ControlLines::COUNT, "a name for every control line");
  static_assert(FlashList::longest(NAMES) <= MAX_NAME_LENGTH, "a name fits MAX_NAME_LENGTH");
  return NAMES;
}

// The name of control line `line` (ControlLine's order), as a Namer: at most
// MAX_NAME_LENGTH characters, however long the name in flash.
inline uint8_t controlLineName(uint8_t line, char* out) {
  const char* name = FlashList::nth(controlLineNames(), line);
  uint8_t length = 0;
  for (char c = (char)pgm_read_byte(name); c != '\0' && length < MAX_NAME_LENGTH;
       c = (char)pgm_read_byte(++name)) {
    out[length++] = c;
  }
  out[length] = '\0';
  return length;
}

// The line a finding of one stuck line names, "D3 is stuck LOW": of a bus's
// lines found stuck HIGH and stuck LOW, the lowest stuck HIGH, or else the
// lowest stuck LOW. Writes its name to `out` (MAX_NAME_LENGTH + 1) and
// returns whether it is stuck HIGH. A bus with none names its line 0, LOW:
// the caller asks only where there is one.
inline bool nameFirstStuck(Namer namer, uint16_t stuckHigh, uint16_t stuckLow, char* out) {
  const bool high = stuckHigh != 0;
  const uint16_t mask = high ? stuckHigh : stuckLow;
  uint8_t line = 0;
  while (line < 15 && (mask & (uint16_t)(1U << line)) == 0) {
    line++;
  }
  namer(line, out);
  return high;
}

// Writes one display line of the list to `out` (terminated; `out` must hold
// maxChars + 1 characters): the names of the lines whose bit is set in
// `mask`, from bit `from` upwards, separated by ", ", as many as fit in
// maxChars. When more names follow, the piece ends with a comma.
//
// Returns the bit to continue from in the next piece, or `width` when the
// list is complete. Always makes progress: a name that would not fit even an
// empty piece is written anyway.
inline uint8_t format(Namer namer, uint16_t mask, uint8_t width, uint8_t from, uint8_t maxChars,
                      char* out) {
  uint8_t used = 0;
  out[0] = '\0';
  uint8_t bit = from;
  while (bit < width) {
    if ((mask & (uint16_t)(1U << bit)) == 0) {
      bit++;
      continue;
    }
    char name[MAX_NAME_LENGTH + 1];
    const uint8_t length = namer(bit, name);
    // Is another name due after this one? Then this one needs its comma.
    bool last = true;
    for (uint8_t later = (uint8_t)(bit + 1); later < width; later++) {
      if (mask & (uint16_t)(1U << later)) {
        last = false;
        break;
      }
    }
    const uint8_t needed = (uint8_t)((used > 0 ? 1 : 0) + length + (last ? 0 : 1));
    if (used > 0 && (uint16_t)used + needed > maxChars) {
      return bit;  // this name starts the next piece
    }
    if (used > 0) {
      out[used++] = ' ';
    }
    for (uint8_t i = 0; i < length; i++) {
      out[used++] = name[i];
    }
    if (!last) {
      out[used++] = ',';
    }
    out[used] = '\0';
    bit++;
  }
  return width;
}

}  // namespace LineList

#endif  // LINE_LIST_H
