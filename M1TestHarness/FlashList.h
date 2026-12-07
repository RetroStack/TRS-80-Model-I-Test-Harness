#ifndef FLASH_LIST_H
#define FLASH_LIST_H

// Texts that follow each other in flash, each ended by its 0: a list of
// names without the padding of a table of rows of one width. Written a
// literal an entry - "March C-\0" "Moving Inversion\0" - so that no \0 can
// run into a digit after it and become another character.
//
// The rows of a table were checked by the compiler: a name too long, or one
// too many, did not compile. Beside a list, static_asserts on entries() and
// longest() do the same.
//
// No Arduino dependency.

#include <stddef.h>
#include <stdint.h>

#include "./FlashData.h"

namespace FlashList {

// The text number `n` of a list. Not inlined: one copy for every list.
__attribute__((noinline)) inline const char* nth(const char* texts, uint8_t n) {
  while (n != 0) {
    while (pgm_read_byte(texts++) != '\0') {}
    n--;
  }
  return texts;
}

// How many texts a constexpr list holds: the 0s before the one the compiler
// ends it with.
template <size_t N>
constexpr uint8_t entries(const char (&list)[N], size_t at = 0) {
  return at + 1 >= N ? 0 : (uint8_t)((list[at] == '\0' ? 1 : 0) + entries(list, at + 1));
}

// The length of the longest text of a constexpr list.
template <size_t N>
constexpr uint8_t longest(const char (&list)[N], size_t at = 0, uint8_t length = 0,
                          uint8_t most = 0) {
  return at + 1 >= N        ? most
         : list[at] == '\0' ? longest(list, at + 1, 0, length > most ? length : most)
                            : longest(list, at + 1, (uint8_t)(length + 1), most);
}

}  // namespace FlashList

#endif  // FLASH_LIST_H
