#ifndef TEXT_BUILDER_H
#define TEXT_BUILDER_H

// Text put together in a buffer, and the digits every writer of a number
// writes: hex in upper case (docs/conventions.md, 2.2), and decimal.
//
// No Arduino dependency: test/test_text_builder.

#include <stdint.h>

#include "./FlashData.h"

// A nibble, 0 to 15, as an upper-case hex digit.
inline char hexDigit(uint8_t nibble) {
  return (char)(nibble < 10 ? '0' + nibble : 'A' + (nibble - 10));
}

// `value` in `digits` hex digits, with leading zeros, written from `out` on
// and not ended: two for a byte, four for an address. Returns where the text
// goes on. Not inlined: one copy for every writer of hex.
__attribute__((noinline)) inline char* putHex(char* out, uint16_t value, uint8_t digits) {
  for (uint8_t shift = (uint8_t)(4 * digits); shift != 0;) {
    shift = (uint8_t)(shift - 4);
    *out++ = hexDigit((uint8_t)((value >> shift) & 0x0F));
  }
  return out;
}

// The decimal digits of `value`, the lowest first, into `digits`: one to
// DECIMAL_DIGITS of them. Returns how many.
const uint8_t DECIMAL_DIGITS = 5;  // 65535

inline uint8_t decimalDigits(uint16_t value, char digits[DECIMAL_DIGITS]) {
  uint8_t count = 0;
  do {
    digits[count++] = (char)('0' + value % 10);
    value = (uint16_t)(value / 10);
  } while (value != 0);
  return count;
}

// Text put together piece by piece in a buffer that is never overrun and
// always ended.
struct TextBuilder {
  char* out;
  uint8_t size;
  uint8_t used;

  TextBuilder(char* buffer, uint8_t bufferSize) : out(buffer), size(bufferSize), used(0) {
    out[0] = '\0';
  }
  void add(char c) {
    if (used + 1 < size) {
      out[used++] = c;
      out[used] = '\0';
    }
  }
  void add(const char* text) {
    for (; *text != '\0'; text++) {
      add(*text);
    }
  }
  void addFlash(const char* text) {
    for (char c = (char)pgm_read_byte(text); c != '\0'; c = (char)pgm_read_byte(++text)) {
      add(c);
    }
  }
  void number(uint16_t value) {
    char digits[DECIMAL_DIGITS];
    for (uint8_t count = decimalDigits(value, digits); count != 0;) {
      add(digits[--count]);
    }
  }
  void hex4(uint16_t value) {
    char digits[4];
    putHex(digits, value, 4);
    for (uint8_t i = 0; i < sizeof(digits); i++) {
      add(digits[i]);
    }
  }
};

#endif  // TEXT_BUILDER_H
