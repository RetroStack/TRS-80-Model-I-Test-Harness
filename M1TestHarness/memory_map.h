#ifndef MEMORY_MAP_H
#define MEMORY_MAP_H

// The Model I's memory map, as far as the harness needs it, and the rules
// that follow from it.
//
// No Arduino dependency: the host tests in test/test_memory_map run this as
// it is.

#include <stdint.h>

namespace MemoryMap {

// The Expansion Interface's memory-mapped I/O block: drive select, printer
// latch, and the floppy controller with its command register at 0x37EC
// (repeated at 0x37FC). A write anywhere in it acts on hardware, and the
// write strobe is pure address decode: with WR* low, the address alone is
// enough. See docs/constraints.md, section 14.
const uint16_t EI_IO_FIRST = 0x37E0;
const uint16_t EI_IO_LAST = 0x37FF;

// Size of the address space, which does not fit 16 bits.
const uint32_t ADDRESS_SPACE = 0x10000UL;

// The bits of a video RAM byte that the machine stores. A stock US board has
// seven video RAM chips: bits 0-5 and bit 7. Bit 6 has no chip and reads back
// as NOR(bit 5, bit 7), so it cannot be tested as memory. The lower-case
// modification adds the eighth chip.
const uint8_t VIDEO_LOWER_CASE_BIT = 0x40;

inline uint8_t videoRamStoredBits(bool hasLowerCaseMod) {
  return hasLowerCaseMod ? 0xFF : (uint8_t)~VIDEO_LOWER_CASE_BIT;
}

enum class RangeCheck : uint8_t {
  Ok,
  Empty,        // length 0
  PastEnd,      // runs past 0xFFFF
  TouchesEiIo,  // overlaps EI_IO_FIRST..EI_IO_LAST
};

// Whether a memory test may write the `length` bytes starting at `start`.
//
// The length is 32 bits wide so that the caller can compute it without
// wrapping (48 KB fits 16 bits, 64 KB does not) and so that the end of the
// range is computed without wrapping here. When the answer is Ok, the length
// fits 16 bits.
inline RangeCheck checkTestRange(uint16_t start, uint32_t length) {
  if (length == 0) {
    return RangeCheck::Empty;
  }
  if (length > ADDRESS_SPACE - start) {
    return RangeCheck::PastEnd;
  }
  const uint32_t last = (uint32_t)start + length - 1;
  if (start <= EI_IO_LAST && last >= EI_IO_FIRST) {
    return RangeCheck::TouchesEiIo;
  }
  return RangeCheck::Ok;
}

}  // namespace MemoryMap

#endif  // MEMORY_MAP_H
