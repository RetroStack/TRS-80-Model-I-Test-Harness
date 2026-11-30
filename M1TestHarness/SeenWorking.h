#ifndef SEEN_WORKING_H
#define SEEN_WORKING_H

// Evidence that the machine ran its ROM: the one thing that can be said
// about the Z80, its clock and the buffers between it and the bus, which no
// test of the harness passes a signal through.
//
// Lines that move say nothing: a crashed CPU moves them too. Two things only
// the ROM does are looked for here.
//
//  - Its prompt in video RAM. Every Tandy BASIC ends its start with one:
//    "MEMORY SIZE?" (Level II 1.0 to 1.2), "MEM SIZE?" (1.3), and "READY"
//    with ">" on the line below (all of them, Level I included). To have
//    written that, the CPU fetched and executed some thousand instructions
//    from the ROM and stored to video RAM through its own buffers.
//  - Its keyboard scan on the bus, heard before the harness drives
//    anything. Waiting for a key, Level II reads the eight rows one at a
//    time - 3801, 3802, 3804 ... 3880 - and Level I all of them at 387F.
//    A read anywhere else in the keyboard's range is not the ROM's, and one
//    of those is enough for the listening to say nothing: a CPU that has
//    run off into the keyboard's range reads it address by address.
//
// Both can only be missing, never wrong against the machine: no prompt and
// no scan is no evidence, not a fault.
//
// No Arduino dependency: test/test_seen_working.

#include <stdint.h>

#include "./FlashData.h"
#include "./memory_map.h"

namespace SeenWorking {

// ---------------------------------------------------------------------------
// The prompt
// ---------------------------------------------------------------------------

const uint16_t SCREEN = MemoryMap::VIDEO_RAM_START;
const uint8_t SCREEN_LINES = 16;
const uint8_t LINE_BYTES = 64;

const char MEMORY_SIZE_TEXT[] PROGMEM = "MEMORY SIZE?";
const char MEM_SIZE_TEXT[] PROGMEM = "MEM SIZE?";
const char READY_TEXT[] PROGMEM = "READY";
const char PROMPT_TEXT[] PROGMEM = ">";

// Whether a byte of video RAM is this character as the ROM writes it. A
// letter reads as itself on a stock board, where bit 6 is made from bits 5
// and 7, and without bit 6 on a board that stores it: the ROM writes its
// letters with bit 6 clear. Everything else reads as itself.
inline bool isCharacter(uint8_t read, char character) {
  const uint8_t code = (uint8_t)character;
  return read == code || (code >= 0x40 && read == (uint8_t)(code - 0x40));
}

// Whether a text stands at an address. stride 2: the 32-column mode, where
// every other cell is used.
template <typename Bus>
bool textAt(Bus& bus, uint16_t address, const char* text, uint8_t stride) {
  for (char c = (char)pgm_read_byte(text); c != '\0'; c = (char)pgm_read_byte(++text)) {
    if (!isCharacter(bus.read(address), c)) {
      return false;
    }
    address = (uint16_t)(address + stride);
  }
  return true;
}

// Whether a prompt of the ROM is on the screen. `bus` reads memory while the
// harness holds the bus; nothing is written.
template <typename Bus>
bool promptOnScreen(Bus& bus) {
  for (uint8_t line = 0; line < SCREEN_LINES; line++) {
    const uint16_t start = (uint16_t)(SCREEN + line * LINE_BYTES);
    for (uint8_t stride = 1; stride <= 2; stride++) {
      if (textAt(bus, start, MEM_SIZE_TEXT, stride) ||
          textAt(bus, start, MEMORY_SIZE_TEXT, stride)) {
        return true;
      }
      if (line + 1 < SCREEN_LINES && textAt(bus, start, READY_TEXT, stride) &&
          textAt(bus, (uint16_t)(start + LINE_BYTES), PROMPT_TEXT, stride)) {
        return true;
      }
    }
  }
  return false;
}

// ---------------------------------------------------------------------------
// The keyboard scan
// ---------------------------------------------------------------------------

const uint16_t KEYBOARD_FIRST = MemoryMap::KEYBOARD_FIRST;
const uint16_t KEYBOARD_LAST = MemoryMap::KEYBOARD_LAST;

// How long to listen, and how many of the ROM's reads have to be caught.
// The reads are a small share of what the bus does - a percent or so of the
// samples at the prompt - so the listening is long and the bar is low; what
// keeps a crashed CPU out is that not one read may be anywhere else.
const uint16_t SCAN_SAMPLES = 20000;
const uint8_t SCAN_MIN_READS = 4;

struct Scan {
  uint16_t reads;   // reads of the keyboard at an address the ROM scans
  uint16_t strays;  // reads of the keyboard anywhere else in its range
};

// Whether the ROM reads the keyboard at this address: one row (the low byte
// has one bit set), all rows, or all but the shift row.
inline bool isScanAddress(uint16_t address) {
  const uint8_t rows = (uint8_t)address;
  return (address & 0xFF00) == KEYBOARD_FIRST &&
         (rows == 0xFF || rows == 0x7F || (rows != 0 && (rows & (rows - 1)) == 0));
}

// Listens. `io` reads the lines and drives nothing:
//   bool ras(), bool rd()   the level of RAS* and of RD*: true is high
//   uint16_t address()      the address lines
//
// A sample counts when RAS* and RD* are low before the address is read and
// still low after it: the address is then that of one read cycle. (A
// refresh cycle has RAS* low and RD* high, and is not one.)
template <typename Io>
Scan listenForKeyboardScan(Io& io, uint16_t samples) {
  Scan scan = {0, 0};
  for (uint16_t i = 0; i < samples; i++) {
    if (io.ras() || io.rd()) {
      continue;
    }
    const uint16_t address = io.address();
    if (io.ras() || io.rd()) {
      continue;
    }
    if (address < KEYBOARD_FIRST || address > KEYBOARD_LAST) {
      continue;
    }
    uint16_t& count = isScanAddress(address) ? scan.reads : scan.strays;
    count = (uint16_t)(count + (count != 0xFFFF ? 1 : 0));
  }
  return scan;
}

inline bool romScansKeyboard(const Scan& scan) {
  return scan.reads >= SCAN_MIN_READS && scan.strays == 0;
}

}  // namespace SeenWorking

#endif  // SEEN_WORKING_H
