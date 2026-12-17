#ifndef DRAM_SIZES_H
#define DRAM_SIZES_H

// The DRAM size the DRAM menu steps back to with LEFT. RIGHT and SELECT step
// forward (MemoryMap::nextDramSizeKB); LEFT goes the same cycle the other
// way. Kept out of memory_map.h, which the fault tables are computed from.
//
// No Arduino dependency: test/test_memory_map runs it.

#include <stdint.h>

#include "./memory_map.h"

namespace MemoryMap {

// The size before `currentKB` in the cycle of nextDramSizeKB(): the standard
// size before it; from the smallest, the detected size that is not standard
// where there is one, the largest otherwise; from a size that is not
// standard - that detected size, or 0, not set - the largest.
inline uint16_t previousDramSizeKB(uint16_t currentKB, uint16_t detectedKB) {
  const int8_t index = standardDramSizeIndex(currentKB);
  if (index > 0) {
    return standardDramSizeKB((uint8_t)(index - 1));
  }
  const bool detectedIsOdd = detectedKB > 0 && standardDramSizeIndex(detectedKB) < 0;
  if (index == 0 && detectedIsOdd) {
    return detectedKB;
  }
  return standardDramSizeKB(STANDARD_DRAM_SIZE_COUNT - 1);
}

}  // namespace MemoryMap

#endif  // DRAM_SIZES_H
