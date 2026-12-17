#ifndef DETECTION_H
#define DETECTION_H

// Hardware detection probes: how much DRAM answers, and whether the
// lower-case modification is fitted.
//
// Function templates over an "Io" type (read, write, pause), like the RAM
// tests, with no Arduino dependency, so the host tests in test/test_detection
// run them against the memory model.
//
// Two properties of the bus shape both probes:
//
//  - Where nothing answers, a read returns the last byte the harness wrote
//    (the US data bus has no pull-ups, and an undriven line keeps the charge
//    of the last level driven onto it: docs/constraints.md, section 20). So
//    a probe never reads back the byte it has just written to the same
//    address: between the write and the read there is always a write of a
//    different value somewhere else.
//  - Memory can repeat. When address lines above the fitted size are not
//    decoded, the same cells answer at several addresses, and each of those
//    addresses looks like working memory if it is tested on its own.

#include <stdint.h>

#include "./Bits.h"
#include "./Probes.h"
#include "./memory_map.h"

namespace Detection {

// ---------------------------------------------------------------------------
// DRAM size
// ---------------------------------------------------------------------------

const uint16_t DRAM_BLOCK_BYTES = 0x1000;                      // the scan works in 4 KB steps
const uint8_t DRAM_BLOCKS = 12;                                // up to 48 KB
const uint16_t DRAM_BANK_KB = Probes::DRAM_BANK_BYTES / 1024;  // a bank of eight chips

struct DramSize {
  uint16_t sizeKB;  // 0 when not even the first block answered

  // Evidence, for the log. The block at which the scan ended: its address, the
  // two bytes written there and the two read back. endAddress is 0 when every
  // block answered.
  uint16_t endAddress;
  uint8_t wroteFirst;
  uint8_t wroteSecond;
  uint8_t readFirst;
  uint8_t readSecond;
};

// The two bytes written to the first two addresses of a block. They differ
// from block to block, so memory that repeats cannot hold the right pair for
// more than one of them, and they differ from each other, so a bus that
// returns one value for both reads cannot match the pair.
inline uint8_t dramSignature(uint8_t block) {
  return (uint8_t)(0xA0 | block);
}

// How much DRAM answers, in 4 KB steps from the start of DRAM.
//
// Every block gets its signature before any is verified, written from the
// top block down, so the lowest address is written last. If several blocks
// are the same cells, those cells end up holding the signature of the lowest
// of them, and the others fail when the blocks are verified from the bottom
// up. The scan ends at the first block that does not return its own
// signature; what the Model I held at the probe addresses is put back.
template <typename Io>
DramSize dramSize(Io& io) {
  uint8_t saved[DRAM_BLOCKS][2];
  for (uint8_t block = 0; block < DRAM_BLOCKS; block++) {
    const uint16_t address = (uint16_t)(MemoryMap::DRAM_START + block * DRAM_BLOCK_BYTES);
    saved[block][0] = io.read(address);
    saved[block][1] = io.read((uint16_t)(address + 1));
  }

  for (uint8_t n = DRAM_BLOCKS; n > 0; n--) {
    const uint8_t block = (uint8_t)(n - 1);
    const uint16_t address = (uint16_t)(MemoryMap::DRAM_START + block * DRAM_BLOCK_BYTES);
    io.write(address, dramSignature(block));
    io.write((uint16_t)(address + 1), (uint8_t)~dramSignature(block));
  }

  // A pause between writing and verifying, kept from the original probe. No
  // hardware reason for it is recorded.
  io.pause(5);

  DramSize result = {0, 0, 0, 0, 0, 0};
  for (uint8_t block = 0; block < DRAM_BLOCKS; block++) {
    const uint16_t address = (uint16_t)(MemoryMap::DRAM_START + block * DRAM_BLOCK_BYTES);
    const uint8_t first = io.read(address);
    const uint8_t second = io.read((uint16_t)(address + 1));
    if (first != dramSignature(block) || second != (uint8_t)~dramSignature(block)) {
      result.endAddress = address;
      result.wroteFirst = dramSignature(block);
      result.wroteSecond = (uint8_t)~dramSignature(block);
      result.readFirst = first;
      result.readSecond = second;
      break;
    }
    result.sizeKB = (uint16_t)((block + 1) * (DRAM_BLOCK_BYTES / 1024));
  }

  // Put the original contents back, top block first for the same reason as
  // above: where blocks are the same cells, the lowest address wins, and it
  // was read before anything was written.
  for (uint8_t n = DRAM_BLOCKS; n > 0; n--) {
    const uint8_t block = (uint8_t)(n - 1);
    const uint16_t address = (uint16_t)(MemoryMap::DRAM_START + block * DRAM_BLOCK_BYTES);
    io.write(address, saved[block][0]);
    io.write((uint16_t)(address + 1), saved[block][1]);
  }
  return result;
}

// What the block that ended the scan says about why it ended.
//
// Nothing answering and memory answering with a fault both end the scan, and
// they call for opposite things: look at the power and the cable, or replace
// a chip. The two bytes that came back tell them apart. A bus that nothing
// drives returns one value for both - the echo of the last byte written
// (docs/constraints.md, section 20). Memory returns the two bytes it was
// given, which differ in every bit, except in the bits that are at fault.
//
// Memory can also answer with the cells of a block below: an address line
// that does not reach the chips - A13 lost on its way to the 4116s makes
// 6000 the cells of 4000. Such a block reads back exactly the pair written
// to the lower one, which was written last (dramSize()). Returns that lower
// block's address, or 0. A stuck bit never gives such a pair: the two
// bytes of a pair differ in every bit, and a stuck bit reads the same in
// both.
inline uint16_t dramRepeatOf(const DramSize& size) {
  if (size.endAddress == 0) {
    return 0;
  }
  const uint8_t endBlock = (uint8_t)((size.endAddress - MemoryMap::DRAM_START) / DRAM_BLOCK_BYTES);
  for (uint8_t block = 0; block < endBlock; block++) {
    if (size.readFirst == dramSignature(block) &&
        size.readSecond == (uint8_t)~dramSignature(block)) {
      return (uint16_t)(MemoryMap::DRAM_START + block * DRAM_BLOCK_BYTES);
    }
  }
  return 0;
}

// Returns the bits that came back wrong where memory answered: at most
// DRAM_FAULT_BITS_MAX of them. 0 when nothing answered, when the scan ran to
// its end, when the memory there repeats a block below (dramRepeatOf()), or
// when so much is wrong that it cannot be told from noise.
const uint8_t DRAM_FAULT_BITS_MAX = 3;

// Not inlined: three callers.
__attribute__((noinline)) inline uint8_t dramFaultyBits(const DramSize& size) {
  if (size.endAddress == 0 || size.readFirst == size.readSecond || dramRepeatOf(size) != 0) {
    return 0;
  }
  const uint8_t wrong =
      (uint8_t)((size.wroteFirst ^ size.readFirst) | (size.wroteSecond ^ size.readSecond));
  return bitCount(wrong) <= DRAM_FAULT_BITS_MAX ? wrong : (uint8_t)0;
}

// The DRAM a scan says is there: what answered - and where the scan ended at
// memory with a bit or two wrong, or at memory that repeats a block below,
// the whole 16K bank it ended in. A faulty chip or address line is memory
// all the same, and the tests are there to find it.
inline uint16_t dramPresentKB(const DramSize& size) {
  if (dramFaultyBits(size) == 0 && dramRepeatOf(size) == 0) {
    return size.sizeKB;
  }
  const uint16_t bank =
      (uint16_t)((size.endAddress - MemoryMap::DRAM_START) / Probes::DRAM_BANK_BYTES);
  const uint16_t bankEndKB = (uint16_t)((bank + 1) * DRAM_BANK_KB);
  return bankEndKB > size.sizeKB ? bankEndKB : size.sizeKB;
}

// The size the DRAM tests and the viewer use after a scan, while the
// operator has not chosen one in the DRAM menu: what is there, and the
// standard 16 KB when nothing answered. `assumed`: it is not what the scan
// measured, and the screen says so.
struct ConfiguredDram {
  uint16_t sizeKB;
  bool assumed;
};
const uint16_t ASSUMED_DRAM_KB = 16;

inline ConfiguredDram configuredDram(const DramSize& size) {
  const uint16_t presentKB = dramPresentKB(size);
  if (presentKB == 0) {
    return {ASSUMED_DRAM_KB, true};
  }
  return {presentKB, presentKB != size.sizeKB};
}

// ---------------------------------------------------------------------------
// Lower-case modification
// ---------------------------------------------------------------------------

enum class LowerCase : uint8_t {
  STOCK,         // seven video RAM chips: bit 6 is generated, not stored
  FITTED,        // eight chips: bit 6 is stored
  INCONCLUSIVE,  // neither pattern: no video RAM answering, or a fault
};

struct LowerCaseProbe {
  LowerCase verdict;
  // Evidence, for the log: what the first video RAM byte returned after 00
  // and after 60 were written to it.
  uint8_t readAfter00;
  uint8_t readAfter60;
};

const uint16_t VIDEO_PROBE_ADDRESS = MemoryMap::VIDEO_RAM_START;

// Whether video RAM stores bit 6.
//
// A stock board has no chip for bit 6; a read returns NOR(bit 5, bit 7) in
// its place. The modification adds the chip. Two writes tell them apart:
//
//   written   stock reads   with the modification
//     00          40               00
//     60          20               60
//
// Only bits 5, 6 and 7 are compared, so a fault in another bit does not change
// the answer. Anything else is inconclusive, never a guess. After each write
// the neighbouring byte is written with FF, so that a socket with nothing in
// it returns FF both times (bits 5-7: E0 and E0) and matches neither row.
template <typename Io>
LowerCaseProbe lowerCaseMod(Io& io) {
  const uint16_t probe = VIDEO_PROBE_ADDRESS;
  const uint16_t neighbour = (uint16_t)(VIDEO_PROBE_ADDRESS + 1);
  const uint8_t savedProbe = io.read(probe);
  const uint8_t savedNeighbour = io.read(neighbour);

  LowerCaseProbe result;
  io.write(probe, 0x00);
  io.write(neighbour, 0xFF);
  io.pause(10);
  result.readAfter00 = io.read(probe);

  io.write(probe, 0x60);
  io.write(neighbour, 0xFF);
  io.pause(10);
  result.readAfter60 = io.read(probe);

  io.write(neighbour, savedNeighbour);
  io.write(probe, savedProbe);

  const uint8_t after00 = (uint8_t)(result.readAfter00 & 0xE0);
  const uint8_t after60 = (uint8_t)(result.readAfter60 & 0xE0);
  if (after00 == 0x40 && after60 == 0x20) {
    result.verdict = LowerCase::STOCK;
  } else if (after00 == 0x00 && after60 == 0x60) {
    result.verdict = LowerCase::FITTED;
  } else {
    result.verdict = LowerCase::INCONCLUSIVE;
  }
  return result;
}

// ---------------------------------------------------------------------------
// ROM checksums
// ---------------------------------------------------------------------------

// Whether four ROM checksums are those of an area that reads one and the same
// value at every address: a bus that nothing drives, not a ROM.
//
// A checksum is the sum of the bytes modulo 65536, over 4 KB for the sockets
// A, B and C and over 1 KB for D (the library's ROM class). 4096 times a
// value leaves only its low four bits, in the top four of the sum; 1024
// times a value leaves its low six bits, in the top six. One value
// everywhere therefore gives three equal sums with nothing in their low 12
// bits, and a fourth with nothing in its low 10 bits that agrees with them
// in the four bits they share. A set of ROMs does not do that by chance.
inline bool romChecksumsOfOneValue(uint16_t a, uint16_t b, uint16_t c, uint16_t d) {
  return a == b && b == c && (a & 0x0FFF) == 0 && (d & 0x03FF) == 0 &&
         ((d >> 10) & 0x0F) == (a >> 12);
}

// ---------------------------------------------------------------------------
// ROM Detection's write check - shown, not judged
// ---------------------------------------------------------------------------

// The areas it writes to: one byte at 0000, 1000 and 2000.
const uint8_t ROM_WRITE_AREAS = 3;
const uint16_t ROM_AREA_BYTES = 0x1000;

// Which of the areas keep a byte written to them - bit n for the area at
// n * 1000: memory that answers in the ROM's place. A ROM ignores the write.
// The byte written is the inverse of the one read, and where an area keeps
// it, what it held is put back. The io: read(address), write(address,
// value), pull(value).
//
// In an empty socket nothing drives the lines, and with library 2.2.1 they
// keep the byte just written as their charge (docs/constraints.md, section
// 20): read back, it differs from the one read before, and an empty socket
// - areas B and C of a 4K Level I machine - passed for memory. So the lines
// are given the byte read before, pulled to it, between the write and the
// read: whatever answers drives over it, and where nothing does, the write
// reads as ignored, which it was.
template <typename Io>
uint8_t romWritesKept(Io& io) {
  uint8_t kept = 0;
  for (uint8_t area = 0; area < ROM_WRITE_AREAS; area++) {
    const uint16_t address = (uint16_t)(area * ROM_AREA_BYTES);
    const uint8_t before = io.read(address);
    io.write(address, (uint8_t)~before);
    io.pull(before);
    if (io.read(address) != before) {
      kept = (uint8_t)(kept | (1 << area));
      io.write(address, before);
    }
  }
  return kept;
}

// ---------------------------------------------------------------------------
// The unused region and its edges - shown, not judged
// ---------------------------------------------------------------------------
//
// Between the ROM and the keyboard nothing answers: 3000-37DF on the US
// boards, 3400-37DF on the Japanese ones, whose ROM socket D is at 3000.
// 37E0-37FF is the Expansion Interface's and is never read here. Sixteen
// addresses across the gap, each read eight times with the pull-ups on: a
// line that changes between reads of one address is something that drives
// now and then - a select that half answers. And the edges: the last byte
// of the ROM and the first and last of video RAM drive all eight lines,
// the first and last byte of the gap none.
//
// Nothing here is judged or kept for the ledger: the quick probes ask the
// gap already (Probes.h, GAP_3000), and no fault the board models hold
// makes a read change over time. The io: read(address), pull(value).

const uint8_t REGION_SAMPLES = 16;
const uint8_t REGION_READS = 8;
const uint16_t REGION_LAST = MemoryMap::EI_IO_FIRST - 1;

struct Region {
  uint16_t first;      // where the gap begins: 3000, or 3400
  uint8_t changing;    // of the sixteen addresses, how many read differently
  uint16_t changedAt;  // the first of them; 0 when none did
  uint8_t romEnd;      // the lines driven at the byte before the gap
  uint8_t gapFirst;    // at its first byte
  uint8_t gapLast;     // at 37DF
  uint8_t videoFirst;  // at 3C00
  uint8_t videoLast;   // at 3FFF
};

template <typename Io>
void readRegion(Io& io, bool japanese, Region& region) {
  region.first = japanese ? MemoryMap::ROM_END : MemoryMap::ROM_ABC_END;
  region.changing = 0;
  region.changedAt = 0;
  const uint16_t step = (uint16_t)((REGION_LAST - region.first) / (REGION_SAMPLES - 1));
  for (uint8_t i = 0; i < REGION_SAMPLES; i++) {
    const uint16_t address = (uint16_t)(region.first + i * step);
    io.pull(0xFF);
    const uint8_t first = io.read(address);
    bool changed = false;
    for (uint8_t n = 1; n < REGION_READS; n++) {
      io.pull(0xFF);
      changed = changed || io.read(address) != first;
    }
    if (changed) {
      region.changedAt = region.changing == 0 ? address : region.changedAt;
      region.changing++;
    }
  }
  region.romEnd = Probes::drivenBits(io, (uint16_t)(region.first - 1));
  region.gapFirst = Probes::drivenBits(io, region.first);
  region.gapLast = Probes::drivenBits(io, REGION_LAST);
  region.videoFirst = Probes::drivenBits(io, MemoryMap::VIDEO_RAM_START);
  region.videoLast = Probes::drivenBits(io, (uint16_t)(MemoryMap::VIDEO_RAM_END - 1));
}

// Whether the edges are as a stock board has them.
inline bool edgesAsExpected(const Region& region) {
  return region.romEnd == 0xFF && region.gapFirst == 0x00 && region.gapLast == 0x00 &&
         region.videoFirst == 0xFF && region.videoLast == 0xFF;
}

// What the screen says of the edges: as a stock board has them, odd, or not
// judged at all - on a Japanese board, whose 4.7k data pull-up pack holds
// every line high that nothing drives, against the pull-ups too: there the
// gap reads as driven, as the ROM does (docs/constraints.md, section 20).
enum class Edges : uint8_t { AS_EXPECTED, ODD, NOT_JUDGED };
inline Edges edgesOf(const Region& region, bool japanese) {
  if (japanese) {
    return Edges::NOT_JUDGED;
  }
  return edgesAsExpected(region) ? Edges::AS_EXPECTED : Edges::ODD;
}

}  // namespace Detection

#endif  // DETECTION_H
