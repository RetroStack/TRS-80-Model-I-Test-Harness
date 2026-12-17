#ifndef BOARDSIM_MEMORY_CHIPS_H
#define BOARDSIM_MEMORY_CHIPS_H

// What the RAM chips of the Model I do, seen from their pins: the 2102 of
// the US boards' video RAM, the 2114 of the Japanese boards' and the 4116 of
// the main memory. BoardSim.h reads their pins and puts their output on its
// net; nothing here knows about nets.
//
// Each has a step(): given what the pins see now, it updates the chip and
// returns what the data output does. The simulator calls it whenever one of
// the chip's inputs has changed and the gates around it have settled.
//
// No Arduino dependency. C++11.

#include <stddef.h>
#include <stdint.h>

#include "BoardDef.h"

namespace BoardSim {

inline uint8_t memoryBit(const uint8_t* bits, uint16_t index) {
  return (uint8_t)((bits[index >> 3] >> (index & 7)) & 1);
}

inline void setMemoryBit(uint8_t* bits, uint16_t index, uint8_t value) {
  if (value) {
    bits[index >> 3] = (uint8_t)(bits[index >> 3] | (1 << (index & 7)));
  } else {
    bits[index >> 3] = (uint8_t)(bits[index >> 3] & ~(1 << (index & 7)));
  }
}

// Memory comes up with a pattern, not with zeros: a test that reads back a
// 0 it never wrote must not pass by accident.
inline void scrambleMemory(uint8_t* bits, size_t size, uint32_t seed) {
  uint32_t x = seed * 2654435761UL + 0x9E3779B9UL;
  for (size_t i = 0; i < size; i++) {
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    bits[i] = (uint8_t)x;
  }
}

// A 2102: 1024 cells of one bit. While it is enabled and told to write, the
// addressed cell follows the data input. It puts the addressed cell out
// whenever it is enabled.
struct StaticRam2102 {
  uint8_t bits[128];

  void powerUp(uint32_t seed) {
    scrambleMemory(bits, sizeof(bits), seed);
  }

  Level step(uint16_t address, bool enabled, bool writing, uint8_t dataIn) {
    if (enabled && writing) {
      setMemoryBit(bits, address, dataIn);
    }
    return enabled ? (Level)memoryBit(bits, address) : LZ;
  }
};

// A 2114: 1024 cells of four bits, on four pins that go both ways. While it
// is enabled and told to write, the addressed cell follows the pins and the
// chip drives none of them; enabled and not writing, it puts the cell out.
// Cell n is bits 4n to 4n+3.
struct StaticRam2114 {
  uint8_t bits[512];

  void powerUp(uint32_t seed) {
    scrambleMemory(bits, sizeof(bits), seed);
  }

  // dataIn: what the four pins read, d0 in bit 0. Returns the cell to put out,
  // or -1 for none.
  int step(uint16_t address, bool enabled, bool writing, uint8_t dataIn) {
    if (!enabled) {
      return -1;
    }
    if (writing) {
      for (uint8_t i = 0; i < 4; i++) {
        setMemoryBit(bits, (uint16_t)(address * 4 + i), (uint8_t)((dataIn >> i) & 1));
      }
      return -1;
    }
    uint8_t cell = 0;
    for (uint8_t i = 0; i < 4; i++) {
      cell = (uint8_t)(cell | (memoryBit(bits, (uint16_t)(address * 4 + i)) << i));
    }
    return cell;
  }
};

// A 4116: 16384 cells of one bit, addressed in two halves. RAS* falling takes
// the row from the seven address pins, CAS* falling the column. With the
// write line low at that moment, or falling later in the cycle, the cell is
// written; otherwise the cell is put out until CAS* rises. RAS* alone is a
// refresh and changes nothing; CAS* without RAS* is nothing at all.
//
// The levels are the pins': 0 is low. Refresh is not modelled: a cell keeps
// its bit however long it is left alone.
struct DynamicRam4116 {
  uint8_t bits[2048];
  uint8_t row;
  uint8_t column;
  uint8_t lastRas;
  uint8_t lastCas;
  uint8_t lastWrite;
  bool reading;

  void powerUp(uint32_t seed) {
    scrambleMemory(bits, sizeof(bits), seed);
    row = 0;
    column = 0;
    lastRas = 1;
    lastCas = 1;
    lastWrite = 1;
    reading = false;
  }

  // Whether a step with these strobes takes a row or a column from the
  // address pins. At any other moment the chip does not look at them.
  bool takesAddress(uint8_t ras, uint8_t cas) const {
    return ras == 0 && (lastRas == 1 || (lastCas == 1 && cas == 0));
  }

  Level step(uint8_t address, uint8_t write, uint8_t ras, uint8_t cas, uint8_t dataIn) {
    if (lastRas == 1 && ras == 0) {
      row = address;
    }
    const bool casFell = lastCas == 1 && cas == 0;
    if (ras == 0 && casFell) {
      column = address;
      reading = write == 1;
    }
    const uint16_t cell = (uint16_t)((row << 7) | column);
    const bool writeFell = lastWrite == 1 && write == 0;
    if (ras == 0 && cas == 0 && write == 0 && (casFell || writeFell)) {
      setMemoryBit(bits, cell, dataIn);
    }
    if (cas == 1) {
      reading = false;
    }
    lastRas = ras;
    lastCas = cas;
    lastWrite = write;
    return reading ? (Level)memoryBit(bits, cell) : LZ;
  }
};

}  // namespace BoardSim

#endif  // BOARDSIM_MEMORY_CHIPS_H
