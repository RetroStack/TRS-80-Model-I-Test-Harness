#ifndef BITS_H
#define BITS_H

// Counting the bits that are set.
//
// No Arduino dependency: test/test_text_builder runs it with TextBuilder.

#include <stdint.h>

// How many bits of `value` are 1. A loop, and not __builtin_popcount, which
// avr-gcc makes a call into its library.
inline uint8_t bitCount(uint16_t value) {
  uint8_t count = 0;
  for (; value != 0; value = (uint16_t)(value >> 1)) {
    count = (uint8_t)(count + (value & 1));
  }
  return count;
}

#endif  // BITS_H
