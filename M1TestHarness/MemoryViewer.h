#ifndef MEMORY_VIEWER_H
#define MEMORY_VIEWER_H

// The arithmetic and the text of the memory viewer: which region it shows,
// how a page is laid out, when it may page, and what a line looks like.
//
// The screen that uses this is screens/common/MemoryViewerConsole. Kept apart
// from it, and free of any Arduino dependency, so that the host tests in
// test/test_memory_viewer run it as it is.

#include <stdint.h>

#include "./DisplayBasics.h"
#include "./TextBuilder.h"
#include "./memory_map.h"

namespace MemoryViewer {

// What the viewer shows.
// EI_RAM: the Expansion Interface's memory, 8000-FFFF, with a Model I on the
// cable or without one; DRAM starts at 4000, where an interface alone has
// nothing.
enum class Region : uint8_t { ROM, VIDEO_RAM, DRAM, EI_RAM };

const uint16_t EI_RAM_START = 0x8000;  // EiChecks::bankStart(0): MemoryViewerConsole.cpp asserts it

// The first address of a region. (Comparisons, no switch: a switch that maps
// four values becomes a table in RAM on the Mega.)
inline uint16_t regionStart(Region region) {
  if (region == Region::ROM) {
    return MemoryMap::ROM_START;
  }
  if (region == Region::VIDEO_RAM) {
    return MemoryMap::VIDEO_RAM_START;
  }
  if (region == Region::EI_RAM) {
    return EI_RAM_START;
  }
  return MemoryMap::DRAM_START;
}

// One past the last address of a region. 32 bits: 48 KB of DRAM end at
// 0x10000. DRAM ends where the configured size says. ROM includes socket D,
// which only some machines populate: its bytes decide which ROM set is
// identified, so they have to be visible.
inline uint32_t regionEnd(Region region, uint16_t dramSizeKB) {
  switch (region) {
    case Region::ROM:
      return MemoryMap::ROM_END;
    case Region::VIDEO_RAM:
      return MemoryMap::VIDEO_RAM_END;
    case Region::EI_RAM:
      return MemoryMap::ADDRESS_SPACE;  // both banks, whether memory answers there or not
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

const uint8_t CHAR_WIDTH_PX = DisplayBasics::FONT_WIDTH;
const uint8_t LINE_HEIGHT_PX = DisplayBasics::FONT_HEIGHT;
const uint8_t MAX_BYTES_PER_LINE = 32;

// How a page is laid out on a display.
struct Layout {
  uint8_t bytesPerLine;   // 4, 8, 16 or 32
  bool showText;          // the character column beside the hex
  bool compactPosition;   // the short form of the position line
  uint16_t linesPerPage;  // lines of dump below the position line
};

// The characters a dump line takes: "XXXX: " and three per byte for the hex
// column, whose last space is not printed when nothing follows it; with the
// character column, that space and one character per byte.
inline uint16_t lineChars(uint8_t bytesPerLine, bool showText) {
  return (uint16_t)(showText ? 7 + 4 * bytesPerLine : 5 + 3 * bytesPerLine);
}

// The layout for a content area of the given size, in pixels.
//
// A line holds the most bytes - 32, 16, 8 or 4 - that fit the width with the
// character column. A panel too narrow even for 4 gets 4 bytes of hex alone.
//
// The page is one position line and as many dump lines as fit while the
// console's cursor stays above the line at which it would stop and ask for a
// button: (height - 16) / 8 of them, and at least one.
inline Layout layoutFor(uint16_t contentWidth, uint16_t contentHeight) {
  const uint16_t maxChars = contentWidth / CHAR_WIDTH_PX;
  Layout layout;
  layout.bytesPerLine = 4;
  layout.showText = false;
  for (uint8_t bytes = MAX_BYTES_PER_LINE; bytes >= 4; bytes /= 2) {
    if (lineChars(bytes, true) <= maxChars) {
      layout.bytesPerLine = bytes;
      layout.showText = true;
      break;
    }
  }
  // "DRAM 4000-420F of FFFF" is 22 characters.
  layout.compactPosition = maxChars < 22;
  layout.linesPerPage = contentHeight > 3 * LINE_HEIGHT_PX
                            ? (uint16_t)((contentHeight - 2 * LINE_HEIGHT_PX) / LINE_HEIGHT_PX)
                            : 1;
  return layout;
}

// ---------------------------------------------------------------------------
// Paging
// ---------------------------------------------------------------------------

// Whether a whole page lies between the start of the region and `current`.
inline bool canPageUp(uint16_t current, uint16_t start, uint16_t pageSize) {
  return current >= (uint16_t)(start + pageSize);
}

// Whether there is a further page: one that starts inside the region. A page
// that would start at the end holds nothing, and at the top of memory its
// 16-bit address would be 0.
inline bool canPageDown(uint16_t current, uint32_t end, uint16_t pageSize) {
  return (uint32_t)current + pageSize < end;
}

// SELECT and LEFT jump a KB: to the next 1 KB boundary after `current`, and
// to the one before it, inside the region [start, end) - past its last KB to
// its first, before its first to its last, round the region. Every region
// starts on a 1 KB boundary (dumpPieceStarts()). A region with nothing in it,
// DRAM of no size, stays at its start.
const uint16_t JUMP_BYTES = 1024;
inline uint16_t jumpForward(uint16_t current, uint16_t start, uint32_t end) {
  const uint32_t next = ((uint32_t)current | (JUMP_BYTES - 1u)) + 1u;
  return next < end ? (uint16_t)next : start;
}
inline uint16_t jumpBack(uint16_t current, uint16_t start, uint32_t end) {
  if (end <= start) {
    return start;
  }
  const uint32_t from = current > start ? current : end;
  return (uint16_t)((from - 1u) & ~(uint32_t)(JUMP_BYTES - 1u));
}

// How many lines of the page that starts at `current` begin inside the region.
inline uint16_t linesOnPage(uint16_t current, uint32_t end, uint8_t bytesPerLine,
                            uint16_t linesPerPage) {
  if (current >= end) {
    return 0;
  }
  const uint32_t lines = (end - current + bytesPerLine - 1) / bytesPerLine;
  return lines < linesPerPage ? (uint16_t)lines : linesPerPage;
}

// ---------------------------------------------------------------------------
// The text of one line. Each function writes a terminated string to `out`.
// ---------------------------------------------------------------------------

// The four sizes: host tests only. The viewer formats each into one buffer
// of HEX_TEXT_SIZE (MemoryViewerConsole.cpp asserts that the others fit).
const uint8_t ADDRESS_TEXT_SIZE = 7;                       // "XXXX: " and the terminator
const uint8_t HEX_TEXT_SIZE = MAX_BYTES_PER_LINE * 3 + 1;  // "XX " per byte
const uint8_t ASCII_TEXT_SIZE = MAX_BYTES_PER_LINE + 2;    // a space, one character per byte
const uint8_t POSITION_TEXT_SIZE = 18;                     // "XXXX-XXXX of XXXX"

// "4000: " - four hex digits, then a colon and a space.
inline void formatAddress(uint16_t address, char* out) {
  out = putHex(out, address, 4);
  *out++ = ':';
  *out++ = ' ';
  *out = '\0';
}

// Where the page is: "4000-420F of FFFF" - first and last address shown, and
// the last address of the region. The compact form for narrow panels is
// "4000-420F/FFFF". The last address shown is never past the region's.
inline void formatPosition(uint16_t current, uint32_t end, uint16_t pageSize, bool compact,
                           char* out) {
  const uint32_t pageEnd = (uint32_t)current + pageSize;
  const uint16_t last = (uint16_t)((pageEnd < end ? pageEnd : end) - 1);
  out = putHex(out, current, 4);
  *out++ = '-';
  out = putHex(out, last, 4);
  if (compact) {
    *out++ = '/';
  } else {
    *out++ = ' ';
    *out++ = 'o';
    *out++ = 'f';
    *out++ = ' ';
  }
  out = putHex(out, (uint16_t)(end - 1), 4);
  *out = '\0';
}

// "3E 0A -- " - two hex digits and a space per byte; "-- " for an address
// outside the region. `bytes[i]` is the byte at lineAddress + i and is only
// looked at for addresses inside the region.
inline void formatHex(uint16_t lineAddress, uint8_t count, uint16_t start, uint32_t end,
                      const uint8_t* bytes, char* out) {
  for (uint8_t i = 0; i < count; i++) {
    if (inRegion((uint16_t)(lineAddress + i), start, end)) {
      out = putHex(out, bytes[i], 2);
    } else {
      *out++ = '-';
      *out++ = '-';
    }
    *out++ = ' ';
  }
  *out = '\0';
}

// " HELLO..." - a space, then one character per byte: the character itself
// for 0x20-0x7E, a dot for everything else, a space for an address outside
// the region. The console draws 0x20-0x7E only: 0x7F would be drawn as
// nothing, and the column would come out short.
inline void formatAscii(uint16_t lineAddress, uint8_t count, uint16_t start, uint32_t end,
                        const uint8_t* bytes, char* out) {
  *out++ = ' ';
  for (uint8_t i = 0; i < count; i++) {
    if (!inRegion((uint16_t)(lineAddress + i), start, end)) {
      *out++ = ' ';
    } else if (bytes[i] >= 0x20 && bytes[i] <= 0x7E) {
      *out++ = (char)bytes[i];
    } else {
      *out++ = '.';
    }
  }
  *out = '\0';
}

// The line of the 128x64 panels. Their 21 columns are two short of four
// bytes with the character column after "4000: " (lineChars(4, true), 23),
// and layoutFor() gives them the hex alone. Without the colon and its space
// the characters fit as well, exactly: "4000 52 45 41 44 READ". Video RAM's
// "READY" and the ROM's strings can be read so. The viewer builds it into
// the images for those panels only (MemoryViewerConsole.cpp).
const uint8_t COMPACT_BYTES = 4;
const uint8_t COMPACT_LINE_CHARS = 4 + 1 + 3 * COMPACT_BYTES + COMPACT_BYTES;
inline bool compactLineFits(uint16_t contentWidth, const Layout& layout) {
  return !layout.showText && layout.bytesPerLine == COMPACT_BYTES &&
         contentWidth / CHAR_WIDTH_PX >= COMPACT_LINE_CHARS;
}

// That line: the address and a space, the hex as formatHex() writes it, and
// the characters as formatAscii() writes them, whose leading space is the
// last of the hex. `out` holds COMPACT_LINE_CHARS and the terminator.
inline void formatCompactLine(uint16_t lineAddress, uint16_t start, uint32_t end,
                              const uint8_t* bytes, char* out) {
  out = putHex(out, lineAddress, 4);
  *out++ = ' ';
  formatHex(lineAddress, COMPACT_BYTES, start, end, bytes, out);
  formatAscii(lineAddress, COMPACT_BYTES, start, end, bytes, out + 3 * COMPACT_BYTES - 1);
}

// ---------------------------------------------------------------------------
// The dump to the serial port. Sixteen bytes to the line whatever the display
// shows, and no character column: a captured dump is for a program to read.
// ---------------------------------------------------------------------------

const uint8_t DUMP_BYTES_PER_LINE = 16;
const uint8_t DUMP_LINE_SIZE = 6 + 3 * DUMP_BYTES_PER_LINE;  // "XXXX: ", "XX " per byte, the end

// How many bytes the line that starts at `address` holds: sixteen, or what is
// left of the region that ends before `end`.
inline uint8_t dumpLineBytes(uint16_t address, uint32_t end) {
  if (address >= end) {
    return 0;
  }
  const uint32_t left = end - address;
  return left < DUMP_BYTES_PER_LINE ? (uint8_t)left : DUMP_BYTES_PER_LINE;
}

// The viewer sends its region with its progress bar moved on before each
// 1 KB (dumpMemoryToSerial(), MemoryDump.h): 48 KB take a quarter of a
// minute with the bus held. Every region starts on a 1 KB boundary, so a
// line of sixteen begins each piece.
const uint16_t DUMP_PIECE_BYTES = 1024;
inline bool dumpPieceStarts(uint32_t address) {
  return address % DUMP_PIECE_BYTES == 0;
}
// How much of [start, end) lies before `from`, in percent: 0 at the start.
// Counted in 256 bytes, in 16 bits: a region is 1 KB to 64 KB long.
inline uint8_t dumpPercent(uint16_t start, uint32_t from, uint32_t end) {
  return (uint8_t)((uint16_t)((from - start) >> 8) * 100u / (uint16_t)((end - start) >> 8));
}

// "0000: F3 AF C3 74" - the address, then `count` bytes with a space between
// them and none at the end. `out` holds DUMP_LINE_SIZE characters.
inline void formatDumpLine(uint16_t address, uint8_t count, const uint8_t* bytes, char* out) {
  out = putHex(out, address, 4);
  *out++ = ':';
  for (uint8_t i = 0; i < count && i < DUMP_BYTES_PER_LINE; i++) {
    *out++ = ' ';
    out = putHex(out, bytes[i], 2);
  }
  *out = '\0';
}

}  // namespace MemoryViewer

#endif  // MEMORY_VIEWER_H
