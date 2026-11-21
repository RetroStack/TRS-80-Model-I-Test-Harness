#ifndef RAM_TESTS_H
#define RAM_TESTS_H

// The RAM test algorithms.
//
// Each algorithm is a function template over an "Io" type that gives it the
// four things it needs:
//
//   uint8_t read(uint16_t address);
//   void write(uint16_t address, uint8_t value);
//   uint8_t testedBits();     // the bits that are memory; see difference()
//   void step();              // a phase begins (the console prints a dot)
//   void pause(uint32_t ms);  // wait, for the retention test
//
// On the target Io reads and writes the Model I through the library. In the
// host tests it is a model of the Model I's memory, with or without faults.
// The dispatch is static (a template parameter, not a virtual call), so on
// the target the per-byte code is the same as if the library calls were
// written out here, and its timing under the refresh interrupt does not
// change.
//
// No Arduino dependency. All loop arithmetic uses explicitly sized types: on
// the AVR `int` is 16 bits and on the host 32, and the same source has to do
// the same thing on both.
//
// The caller validates the range first (MemoryMap::checkTestRange): `length`
// is at least 1 and `start + length` does not pass the top of memory.

#include <stdint.h>

namespace RamTests {

// Errors found by one algorithm. An error is one compared byte that differed;
// bitErrors[n] counts the compared bytes in which bit n differed.
struct Result {
  uint32_t totalErrors;
  uint32_t bitErrors[8];
};

// Counts one compared byte. `diff` has a 1 for every bit that was wrong.
inline void tally(Result& result, uint8_t diff) {
  if (diff != 0) {
    result.totalErrors++;
    for (uint8_t b = 0; b < 8; b++) {
      if (diff & (uint8_t)(1 << b)) {
        result.bitErrors[b]++;
      }
    }
  }
}

// Reads one byte and returns what is wrong with it: a 1 for every bit that
// differs from `expected`, in the bits under test.
//
// Every comparison in this file goes through here, and that is the point. Not
// every bit of a byte is memory: stock video RAM has no chip for bit 6, which
// reads back as a function of two other bits. Such a bit must not count as an
// error, and it must not count as a difference either - the read-destructive
// test leaves a byte at its first difference, so masking only the error count
// would still cut that test short.
template <typename Io>
uint8_t difference(Io& io, uint16_t address, uint8_t expected) {
  return (uint8_t)((io.read(address) ^ expected) & io.testedBits());
}

// ---------------------------------------------------------------------------
// Building blocks. Addresses ascend unless the name says otherwise.
// ---------------------------------------------------------------------------

// Write `value` to every byte.
template <typename Io>
void fill(Io& io, uint16_t start, uint16_t length, uint8_t value) {
  for (uint16_t i = 0; i < length; i++) {
    io.write((uint16_t)(start + i), value);
  }
}

// Read every byte and compare it with `expected`.
template <typename Io>
void verify(Io& io, uint16_t start, uint16_t length, uint8_t expected, Result& result) {
  for (uint16_t i = 0; i < length; i++) {
    tally(result, difference(io, (uint16_t)(start + i), expected));
  }
}

// March element (r expected, w next), ascending.
template <typename Io>
void marchUp(Io& io, uint16_t start, uint16_t length, uint8_t expected, uint8_t next,
             Result& result) {
  for (uint16_t i = 0; i < length; i++) {
    const uint16_t address = (uint16_t)(start + i);
    tally(result, difference(io, address, expected));
    io.write(address, next);
  }
}

// March element (r expected, w next), descending: from the last byte to the
// first. The counter runs from length down to 1 so that it never has to go
// below zero.
template <typename Io>
void marchDown(Io& io, uint16_t start, uint16_t length, uint8_t expected, uint8_t next,
               Result& result) {
  for (uint16_t n = length; n > 0; n--) {
    const uint16_t address = (uint16_t)(start + (uint16_t)(n - 1));
    tally(result, difference(io, address, expected));
    io.write(address, next);
  }
}

// One cell of a March LA element: (r from, w to, w from, w to, r to).
template <typename Io>
void marchLaCell(Io& io, uint16_t address, uint8_t from, uint8_t to, Result& result) {
  tally(result, difference(io, address, from));
  io.write(address, to);
  io.write(address, from);
  io.write(address, to);
  tally(result, difference(io, address, to));
}

// The value the address-uniqueness test stores at an offset. Both halves of
// the offset are folded in: with the low byte alone the pattern would repeat
// every 256 bytes, and a fault on an address line above A7 would store the
// same value at both of the addresses it joins.
inline uint8_t uniqueValue(uint16_t offset, uint8_t pattern) {
  return (uint8_t)(((uint8_t)(offset ^ (offset >> 8))) ^ pattern);
}

// ---------------------------------------------------------------------------
// The algorithms
// ---------------------------------------------------------------------------

// Write each byte five times in a row, then read everything back.
// normal: pattern 0x55, otherwise 0xAA.
template <typename Io>
Result repeatedWrite(Io& io, uint16_t start, uint16_t length, bool normal) {
  Result result = {};
  const uint8_t pattern = normal ? 0x55 : 0xAA;

  io.step();
  for (uint16_t i = 0; i < length; i++) {
    for (uint8_t j = 0; j < 5; j++) {
      io.write((uint16_t)(start + i), pattern);
    }
  }
  io.step();
  verify(io, start, length, pattern, result);
  return result;
}

// Write everything once, then read each byte five times in a row. A byte
// counts once however many of its five reads were wrong: the differences are
// OR-ed, so the count stays comparable with the other algorithms.
template <typename Io>
Result repeatedRead(Io& io, uint16_t start, uint16_t length, bool normal) {
  Result result = {};
  const uint8_t pattern = normal ? 0x55 : 0xAA;

  io.step();
  fill(io, start, length, pattern);
  io.step();
  for (uint16_t i = 0; i < length; i++) {
    uint8_t diff = 0;
    for (uint8_t j = 0; j < 5; j++) {
      diff |= difference(io, (uint16_t)(start + i), pattern);
    }
    tally(result, diff);
  }
  return result;
}

// Alternate 0x55 and 0xAA from byte to byte. normal: the first byte is 0x55.
template <typename Io>
Result checkerboard(Io& io, uint16_t start, uint16_t length, bool normal) {
  Result result = {};

  io.step();
  bool toggle = normal;
  for (uint16_t i = 0; i < length; i++) {
    io.write((uint16_t)(start + i), toggle ? 0x55 : 0xAA);
    toggle = !toggle;
  }
  io.step();
  toggle = normal;
  for (uint16_t i = 0; i < length; i++) {
    tally(result, difference(io, (uint16_t)(start + i), (toggle ? 0x55 : 0xAA)));
    toggle = !toggle;
  }
  return result;
}

// Eight passes, each with a single bit set (ones) or a single bit clear.
template <typename Io>
Result walkingBit(Io& io, uint16_t start, uint16_t length, bool ones) {
  Result result = {};
  for (uint8_t bit = 0; bit < 8; bit++) {
    const uint8_t one = (uint8_t)(1 << bit);
    const uint8_t pattern = ones ? one : (uint8_t)~one;
    io.step();
    fill(io, start, length, pattern);
    verify(io, start, length, pattern, result);
  }
  return result;
}

// March C-: {w0; UP(r0,w1); UP(r1,w0); DOWN(r0,w1); DOWN(r1,w0); r0}.
// The first descending element finds an idempotent coupling fault whose
// victim sits at a lower address than its aggressor, which no other element
// covers.
template <typename Io>
Result marchC(Io& io, uint16_t start, uint16_t length) {
  Result result = {};
  io.step();
  fill(io, start, length, 0x00);
  io.step();
  marchUp(io, start, length, 0x00, 0xFF, result);
  io.step();
  marchUp(io, start, length, 0xFF, 0x00, result);
  io.step();
  marchDown(io, start, length, 0x00, 0xFF, result);
  io.step();
  marchDown(io, start, length, 0xFF, 0x00, result);
  io.step();
  verify(io, start, length, 0x00, result);
  return result;
}

// Moving inversion: {w p; UP(r p, w ~p); UP(r ~p, w p); r p}.
template <typename Io>
Result movingInversion(Io& io, uint16_t start, uint16_t length, uint8_t pattern) {
  Result result = {};
  const uint8_t antipattern = (uint8_t)~pattern;
  io.step();
  fill(io, start, length, pattern);
  io.step();
  marchUp(io, start, length, pattern, antipattern, result);
  io.step();
  marchUp(io, start, length, antipattern, pattern, result);
  io.step();
  verify(io, start, length, pattern, result);
  return result;
}

// The march the suite labels "March SS":
// {w0; UP(r0,w1); DOWN(r1,w0); DOWN(r0,w1); UP(r1,w0); r0}.
template <typename Io>
Result marchSS(Io& io, uint16_t start, uint16_t length) {
  Result result = {};
  io.step();
  fill(io, start, length, 0x00);
  io.step();
  marchUp(io, start, length, 0x00, 0xFF, result);
  io.step();
  marchDown(io, start, length, 0xFF, 0x00, result);
  io.step();
  marchDown(io, start, length, 0x00, 0xFF, result);
  io.step();
  marchUp(io, start, length, 0xFF, 0x00, result);
  io.step();
  verify(io, start, length, 0x00, result);
  return result;
}

// March LA:
//   {w0; UP(r0,w1,w0,w1,r1); UP(r1,w0,w1,w0,r0);
//        DOWN(r0,w1,w0,w1,r1); DOWN(r1,w0,w1,w0,r0); r0}
// The three writes between the two reads are what set it apart from March
// C-: they find linked faults that one write per cell cannot.
template <typename Io>
Result marchLA(Io& io, uint16_t start, uint16_t length) {
  Result result = {};
  io.step();
  fill(io, start, length, 0x00);
  io.step();
  for (uint16_t i = 0; i < length; i++) {
    marchLaCell(io, (uint16_t)(start + i), 0x00, 0xFF, result);
  }
  io.step();
  for (uint16_t i = 0; i < length; i++) {
    marchLaCell(io, (uint16_t)(start + i), 0xFF, 0x00, result);
  }
  io.step();
  for (uint16_t n = length; n > 0; n--) {
    marchLaCell(io, (uint16_t)(start + (uint16_t)(n - 1)), 0x00, 0xFF, result);
  }
  io.step();
  for (uint16_t n = length; n > 0; n--) {
    marchLaCell(io, (uint16_t)(start + (uint16_t)(n - 1)), 0xFF, 0x00, result);
  }
  io.step();
  verify(io, start, length, 0x00, result);
  return result;
}

// Read-destructive faults: write everything once, then read each byte up to
// numReads times without writing it again. A byte is left at its first wrong
// read, so it counts at most once.
template <typename Io>
Result readDestructive(Io& io, uint16_t start, uint16_t length, uint8_t pattern,
                       uint8_t numReads) {
  Result result = {};
  io.step();
  fill(io, start, length, pattern);
  for (uint16_t i = 0; i < length; i++) {
    for (uint8_t r = 0; r < numReads; r++) {
      const uint8_t diff = difference(io, (uint16_t)(start + i), pattern);
      tally(result, diff);
      if (diff != 0) {
        break;
      }
    }
  }
  return result;
}

// Address uniqueness: every offset gets a value derived from the offset (see
// uniqueValue), so two addresses that select the same cell disagree.
template <typename Io>
Result addressUniqueness(Io& io, uint16_t start, uint16_t length, uint8_t pattern) {
  Result result = {};
  io.step();
  for (uint16_t i = 0; i < length; i++) {
    io.write((uint16_t)(start + i), uniqueValue(i, pattern));
  }
  io.step();
  for (uint16_t i = 0; i < length; i++) {
    tally(result, difference(io, (uint16_t)(start + i), uniqueValue(i, pattern)));
  }
  return result;
}

// Retention: write everything, wait repeatDelay times delayMs, read it back.
// DRAM refresh keeps running during the wait, so on a healthy machine this
// passes however long the wait is; it finds cells that leak faster than the
// refresh period.
template <typename Io>
Result retention(Io& io, uint16_t start, uint16_t length, uint8_t pattern, uint32_t delayMs,
                 uint8_t repeatDelay) {
  Result result = {};
  io.step();
  fill(io, start, length, pattern);
  for (uint8_t i = 0; i < repeatDelay; i++) {
    io.step();
    io.pause(delayMs);
  }
  io.step();
  verify(io, start, length, pattern, result);
  return result;
}

}  // namespace RamTests

#endif  // RAM_TESTS_H
