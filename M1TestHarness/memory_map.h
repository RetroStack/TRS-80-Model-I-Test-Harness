#ifndef MEMORY_MAP_H
#define MEMORY_MAP_H

// The Model I's memory map, as far as the harness needs it, and the rules
// that follow from it.
//
// No Arduino dependency (FlashData.h stands in for flash access on the
// host): the host tests in test/test_memory_map run this as it is.

#include <stdint.h>

#include "./FlashData.h"

namespace MemoryMap {

// The Expansion Interface's memory-mapped I/O block: drive select, printer
// latch, and the floppy controller with its command register at 0x37EC
// (repeated at 0x37FC). A write anywhere in it acts on hardware, and the
// write strobe is pure address decode: with WR* low, the address alone is
// enough. See docs/constraints.md, section 14.
const uint16_t EI_IO_FIRST = 0x37E0;
const uint16_t EI_IO_LAST = 0x37FF;

// Its registers (TRS80_M1_Info, schematics-model-1-ei-rev-d.md). Each answers
// at the addresses its group does not decode as well: EiChecks.h asks the
// status at 37F0, A4 set, and EiWriteList.h lists what may be written.
const uint16_t EI_DRIVE_SELECT = EI_IO_FIRST;         // written: drives; read: the interrupt status
const uint16_t EI_CASSETTE_SELECT = EI_IO_FIRST + 4;  // written: the cassette; nothing is read
const uint16_t EI_PRINTER = EI_IO_FIRST + 8;          // written: data; read: the status
const uint16_t EI_FDC_COMMAND = EI_IO_FIRST + 12;     // written: a command; read: the status
const uint16_t EI_FDC_TRACK = EI_IO_FIRST + 13;
const uint16_t EI_FDC_SECTOR = EI_IO_FIRST + 14;
const uint16_t EI_FDC_DATA = EI_IO_FIRST + 15;

// The keyboard: eight rows at 0x3801, 0x3802 ... 0x3880, and the same again
// three more times up to 0x3BFF. It is selected by the address and RAS*
// alone, so its buffers drive the data bus in a write cycle as well. Nothing
// may write here. See docs/constraints.md, section 24.
const uint16_t KEYBOARD_FIRST = 0x3800;
const uint16_t KEYBOARD_LAST = 0x3BFF;

// Size of the address space, which does not fit 16 bits.
const uint32_t ADDRESS_SPACE = 0x10000UL;

// ---------------------------------------------------------------------------
// Regions. An END is one past the last byte of its region.
// ---------------------------------------------------------------------------

// ROM sockets A to C: the 12 KB that Level II BASIC occupies. Socket D is a
// further 1 KB that only some machines populate (the Japanese ones); on the
// others nothing answers there. ROM_END is still well below the Expansion
// Interface's I/O block, where a read has side effects.
const uint8_t ROM_SOCKETS = 4;  // A, B, C and D
const uint16_t ROM_START = 0x0000;
const uint16_t ROM_ABC_END = 0x3000;
const uint16_t ROM_END = 0x3400;

// Video RAM: one byte for each of the 64 x 16 characters.
const uint16_t VIDEO_RAM_START = 0x3C00;
const uint16_t VIDEO_RAM_BYTES = 0x0400;
const uint16_t VIDEO_RAM_END = 0x4000;

// DRAM starts here. How far it goes depends on what is fitted.
const uint16_t DRAM_START = 0x4000;

// Bytes of DRAM for a size in KB. 32 bits wide: 64 KB is 0x10000.
__attribute__((noinline)) inline uint32_t dramBytes(uint16_t sizeKB) {
  return (uint32_t)sizeKB * 1024UL;
}

// One past the last DRAM address for a size in KB. 32 bits wide: with 48 KB
// it is 0x10000, which is 0 in 16 bits. The last address itself always fits:
// (uint16_t)(dramEnd(sizeKB) - 1).
__attribute__((noinline)) inline uint32_t dramEnd(uint16_t sizeKB) {
  return (uint32_t)DRAM_START + dramBytes(sizeKB);
}

// The sizes the DRAM menu steps through, in KB: the one at `index` of
// STANDARD_DRAM_SIZE_COUNT. Detection measures in 4 KB steps and can report
// a size that is not in this list. In flash, and in a function: one copy,
// whichever sources read it.
const uint8_t STANDARD_DRAM_SIZE_COUNT = 5;

inline uint16_t standardDramSizeKB(uint8_t index) {
  static const uint16_t SIZES_KB[STANDARD_DRAM_SIZE_COUNT] PROGMEM = {4, 8, 16, 32, 48};
  return pgm_read_word(&SIZES_KB[index]);
}

// Position of a size in the standard list, or -1 when it is not one.
inline int8_t standardDramSizeIndex(uint16_t sizeKB) {
  for (uint8_t i = 0; i < STANDARD_DRAM_SIZE_COUNT; i++) {
    if (standardDramSizeKB(i) == sizeKB) {
      return (int8_t)i;
    }
  }
  return -1;
}

// The size the DRAM menu moves to from `currentKB`: the next standard size,
// and from the largest back to the smallest. A machine can have a size that
// is not standard - `detectedKB`, as hardware detection found it, or 0. Such
// a size has its place in the cycle after the largest standard one, and from
// it the cycle starts over.
inline uint16_t nextDramSizeKB(uint16_t currentKB, uint16_t detectedKB) {
  const int8_t index = standardDramSizeIndex(currentKB);
  if (index < 0) {
    return standardDramSizeKB(0);
  }
  if (index + 1 < STANDARD_DRAM_SIZE_COUNT) {
    return standardDramSizeKB((uint8_t)(index + 1));
  }
  const bool detectedIsOdd = detectedKB > 0 && standardDramSizeIndex(detectedKB) < 0;
  return detectedIsOdd ? detectedKB : standardDramSizeKB(0);
}

// The bits of a video RAM byte that the machine stores. A stock US board has
// seven video RAM chips: bits 0-5 and bit 7. Bit 6 has no chip and reads back
// as NOR(bit 5, bit 7), so it cannot be tested as memory. The lower-case
// modification adds the eighth chip.
const uint8_t VIDEO_LOWER_CASE_BIT = 0x40;

inline uint8_t videoRamStoredBits(bool hasLowerCaseMod) {
  return hasLowerCaseMod ? 0xFF : (uint8_t)~VIDEO_LOWER_CASE_BIT;
}

enum class RangeCheck : uint8_t {
  OK,
  EMPTY,             // length 0
  PAST_END,          // runs past 0xFFFF
  TOUCHES_EI_IO,     // overlaps EI_IO_FIRST..EI_IO_LAST
  TOUCHES_KEYBOARD,  // overlaps KEYBOARD_FIRST..KEYBOARD_LAST
};

// Whether a memory test may write the `length` bytes starting at `start`.
//
// The length is 32 bits wide so that the caller can compute it without
// wrapping (48 KB fits 16 bits, 64 KB does not) and so that the end of the
// range is computed without wrapping here. When the answer is Ok, the length
// fits 16 bits.
inline RangeCheck checkTestRange(uint16_t start, uint32_t length) {
  if (length == 0) {
    return RangeCheck::EMPTY;
  }
  if (length > ADDRESS_SPACE - start) {
    return RangeCheck::PAST_END;
  }
  const uint32_t last = (uint32_t)start + length - 1;
  if (start <= EI_IO_LAST && last >= EI_IO_FIRST) {
    return RangeCheck::TOUCHES_EI_IO;
  }
  if (start <= KEYBOARD_LAST && last >= KEYBOARD_FIRST) {
    return RangeCheck::TOUCHES_KEYBOARD;
  }
  return RangeCheck::OK;
}

}  // namespace MemoryMap

#endif  // MEMORY_MAP_H
