#ifndef TEXT_BUILDER_H
#define TEXT_BUILDER_H

// Text put together in a buffer, and the hex digit every printer of hex
// writes (docs/conventions.md, 2.2: upper case).
//
// No Arduino dependency: test/test_text_builder.

#include <stdint.h>

#include "./FlashData.h"

// A nibble, 0 to 15, as an upper-case hex digit.
inline char hexDigit(uint8_t nibble) {
  return (char)(nibble < 10 ? '0' + nibble : 'A' + (nibble - 10));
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
    char digits[5];
    uint8_t count = 0;
    do {
      digits[count++] = (char)('0' + value % 10);
      value = (uint16_t)(value / 10);
    } while (value != 0);
    while (count != 0) {
      add(digits[--count]);
    }
  }
  void hex4(uint16_t value) {
    for (int8_t shift = 12; shift >= 0; shift = (int8_t)(shift - 4)) {
      add(hexDigit((uint8_t)((value >> shift) & 0xF)));
    }
  }
};

#endif  // TEXT_BUILDER_H
