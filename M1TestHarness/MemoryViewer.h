#ifndef MEMORY_VIEWER_H
#define MEMORY_VIEWER_H

// The arithmetic and the text of the memory viewer: which region it shows,
// how a page is laid out, when it may page, and what a line looks like.
//
// The screen that uses this is screens/common/MemoryViewerConsole. Kept apart
// from it, and free of any Arduino dependency, so that the host tests in
// test/test_memory_viewer run it as it is.

#include <stdint.h>

#include "memory_map.h"

namespace MemoryViewer {

// What the viewer shows.
enum class Region : uint8_t { ROM, VIDEO_RAM, DRAM };

// The first address of a region.
inline uint16_t regionStart(Region region) {
  switch (region) {
    case Region::ROM:
      return MemoryMap::ROM_START;
    case Region::VIDEO_RAM:
      return MemoryMap::VIDEO_RAM_START;
    default:
      return MemoryMap::DRAM_START;
  }
}

// One past the last address of a region. 32 bits: 48 KB of DRAM end at
// 0x10000. DRAM ends where the configured size says.
inline uint32_t regionEnd(Region region, uint16_t dramSizeKB) {
  switch (region) {
    case Region::ROM:
      return MemoryMap::ROM_ABC_END;
    case Region::VIDEO_RAM:
      return MemoryMap::VIDEO_RAM_END;
    default:
      return MemoryMap::dramEnd(dramSizeKB);
  }
}

// Whether an address belongs to the region [start, end).
inline bool inRegion(uint16_t address, uint16_t start, uint32_t end) {
  return address >= start && address < end;
}

// ---------------------------------------------------------------------------
// Layout. The console prints in its size-1 font: 6 x 8 pixels per character.
// ---------------------------------------------------------------------------

const uint8_t CHAR_WIDTH_PX = 6;
const uint8_t LINE_HEIGHT_PX = 8;
const uint8_t MAX_BYTES_PER_LINE = 32;

// Lines of dump on one page. Two lines of height are left free, which keeps
// the last line's newline below the console's paging threshold. Never fewer
// than five.
inline uint16_t linesPerPage(uint16_t contentHeight) {
  const uint16_t usableHeight = (uint16_t)(contentHeight - 2 * LINE_HEIGHT_PX);
  const uint16_t lines = usableHeight / LINE_HEIGHT_PX;
  return lines < 5 ? 5 : lines;
}

// Bytes on one line. A line is "XXXX: " (6 characters), then three characters
// per byte of hex, one space, and one character per byte of text: 7 + 4 per
// byte. Between 8 and 32, and a multiple of 8.
inline uint16_t bytesPerLine(uint16_t contentWidth) {
  const uint16_t maxChars = contentWidth / CHAR_WIDTH_PX;
  uint16_t bytes = (maxChars > 7) ? (uint16_t)((maxChars - 7) / 4) : 8;
  if (bytes < 8) {
    bytes = 8;
  } else if (bytes > MAX_BYTES_PER_LINE) {
    bytes = MAX_BYTES_PER_LINE;
  }
  return (uint16_t)((bytes / 8) * 8);
}

// ---------------------------------------------------------------------------
// Paging
// ---------------------------------------------------------------------------

// Whether a whole page lies between the start of the region and `current`.
inline bool canPageUp(uint16_t current, uint16_t start, uint16_t pageSize) {
  return current >= (uint16_t)(start + pageSize);
}

// Whether the viewer may move one page further.
inline bool canPageDown(uint16_t current, uint32_t end, uint16_t pageSize) {
  return (uint32_t)current + pageSize <= end;
}

// ---------------------------------------------------------------------------
// The text of one line. Each function writes a terminated string to `out`.
// ---------------------------------------------------------------------------

const uint8_t ADDRESS_TEXT_SIZE = 7;                         // "XXXX: " and the terminator
const uint8_t HEX_TEXT_SIZE = MAX_BYTES_PER_LINE * 3 + 1;    // "XX " per byte
const uint8_t ASCII_TEXT_SIZE = MAX_BYTES_PER_LINE + 2;      // a space, one character per byte

inline char hexDigit(uint8_t nibble) {
  return (char)(nibble < 10 ? '0' + nibble : 'a' + (nibble - 10));
}

// "4000: " - four hex digits, lower case, then a colon and a space.
inline void formatAddress(uint16_t address, char* out) {
  out[0] = hexDigit((uint8_t)(address >> 12));
  out[1] = hexDigit((uint8_t)((address >> 8) & 0x0F));
  out[2] = hexDigit((uint8_t)((address >> 4) & 0x0F));
  out[3] = hexDigit((uint8_t)(address & 0x0F));
  out[4] = ':';
  out[5] = ' ';
  out[6] = '\0';
}

// "3e 0a -- " - two hex digits and a space per byte; "-- " for an address
// outside the region. `bytes[i]` is the byte at lineAddress + i and is only
// looked at for addresses inside the region.
inline void formatHex(uint16_t lineAddress, uint8_t count, uint16_t start, uint32_t end,
                      const uint8_t* bytes, char* out) {
  for (uint8_t i = 0; i < count; i++) {
    if (inRegion((uint16_t)(lineAddress + i), start, end)) {
      *out++ = hexDigit((uint8_t)(bytes[i] >> 4));
      *out++ = hexDigit((uint8_t)(bytes[i] & 0x0F));
    } else {
      *out++ = '-';
      *out++ = '-';
    }
    *out++ = ' ';
  }
  *out = '\0';
}

// " HELLO..." - a space, then one character per byte: the character itself
// for 0x20-0x7F, a dot for everything else, a space for an address outside
// the region.
inline void formatAscii(uint16_t lineAddress, uint8_t count, uint16_t start, uint32_t end,
                        const uint8_t* bytes, char* out) {
  *out++ = ' ';
  for (uint8_t i = 0; i < count; i++) {
    if (!inRegion((uint16_t)(lineAddress + i), start, end)) {
      *out++ = ' ';
    } else if (bytes[i] >= 0x20 && bytes[i] <= 0x7F) {
      *out++ = (char)bytes[i];
    } else {
      *out++ = '.';
    }
  }
  *out = '\0';
}

}  // namespace MemoryViewer

#endif  // MEMORY_VIEWER_H
