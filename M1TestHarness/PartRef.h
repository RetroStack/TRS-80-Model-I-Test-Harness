#ifndef PART_REF_H
#define PART_REF_H

// A part's reference, "Z19", read as its letters and its number - the one
// reading that the board map's link (MapLink.h), the board map (BoardMap.h),
// the ledger's runs of parts (LedgerText.h) and the swap's partner
// (SwapCheck.h) share. FaultDictionary.h keeps its own for its constexpr
// tables, and partAt() writes every reference back as J, Q, R, SW, Y or Z
// and a number of 1 to 255 without a leading zero: what this reads.
//
// No Arduino dependency: test/test_part_ref.

#include <stdint.h>

namespace PartRef {

const uint8_t MAX_LETTERS = 3;
const uint8_t LETTERS_SIZE = MAX_LETTERS + 1;  // and their end

// The letters - 1 to MAX_LETTERS capitals - into `letters`, LETTERS_SIZE
// long, and the number after them, without a leading zero and at most
// 65535. False for anything else, and `number` is then as it was. Out of
// line: four callers share it.
__attribute__((noinline)) inline bool split(const char* ref, char* letters, uint16_t& number) {
  uint8_t count = 0;
  while (ref[count] >= 'A' && ref[count] <= 'Z') {
    if (count == MAX_LETTERS) {
      return false;
    }
    letters[count] = ref[count];
    count++;
  }
  letters[count] = '\0';
  const char* digits = ref + count;
  if (count == 0 || *digits == '\0' || (digits[0] == '0' && digits[1] != '\0')) {
    return false;
  }
  uint16_t value = 0;
  for (; *digits != '\0'; digits++) {
    const uint8_t digit = (uint8_t)(*digits - '0');
    if (digit > 9 || value > 6553 || (value == 6553 && digit > 5)) {
      return false;  // not a digit, or past 65535
    }
    value = (uint16_t)(value * 10 + digit);
  }
  number = value;
  return true;
}

}  // namespace PartRef

#endif  // PART_REF_H
