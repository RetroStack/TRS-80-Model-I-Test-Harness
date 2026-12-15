#ifndef RAM_TESTS_H
#define RAM_TESTS_H

// The RAM test algorithms.
//
// Each algorithm is a function template over an "Io" type that gives it
// what it needs:
//
//   uint8_t read(uint16_t address);
//   void write(uint16_t address, uint8_t value);
//   uint8_t testedBits();     // the bits that are memory; see difference()
//   void fault(uint16_t address, uint8_t diff);  // a byte was wrong, here
//   bool step();              // a phase begins (the console prints a dot);
//                             // false: stop here, see below
//   void pause(uint32_t ms);  // wait, for the retention test
//
// On the target Io reads and writes the Model I through the library. In the
// host tests it is a model of the Model I's memory, with or without faults.
// The dispatch is static (a template parameter, not a virtual call), so on
// the target the per-byte code is the same as if the library calls were
// written out here, and its timing under the refresh interrupt does not
// change.
//
// A pass can be stopped where one of its phases begins: step() returns false
// and the algorithm returns at once, with what it has found until then. That
// is as often as it can be asked without a test in the loops that read and
// write, whose timing matters. What a stopped pass leaves in memory is
// whatever its last phase wrote.
//
// No Arduino dependency (FlashData.h stands in for flash access on the
// host). All loop arithmetic uses explicitly sized types: on
// the AVR `int` is 16 bits and on the host 32, and the same source has to do
// the same thing on both.
//
// The caller validates the range first (MemoryMap::checkTestRange): `length`
// is at least 1 and `start + length` does not pass the top of memory.

#include <stdint.h>

#include "./FlashData.h"
#include "./Probes.h"

namespace RamTests {

// Errors found by one algorithm. An error is one compared byte that differed;
// bitErrors[n] counts the compared bytes in which bit n differed.
//
// The first error is kept as it was found: a count says how much is wrong,
// an address says where to look. One stuck cell, a whole chip and a fault on
// an address line give counts that look alike and first errors that do not.
struct Result {
  uint32_t totalErrors;
  uint32_t bitErrors[8];

  // Valid when totalErrors is not 0.
  uint16_t firstAddress;  // where the first wrong byte was read
  uint8_t firstExpected;  // what it should have been
  uint8_t firstDiff;      // a 1 for every bit that was wrong, in the bits under test
};

// Memory is fitted in banks of 16 KB, each with its own eight chips: the main
// board holds the first, the Expansion Interface the second and third. An
// error only names a chip together with the bank it was found in.
const uint16_t BANK_BYTES = Probes::DRAM_BANK_BYTES;
const uint8_t MAX_BANKS = Probes::DRAM_BANKS;

// The bank an address belongs to, counted from the start of the test range.
// A range longer than MAX_BANKS banks keeps counting in the last one.
inline uint8_t bankOf(uint16_t start, uint16_t address) {
  const uint8_t bank = (uint8_t)((uint16_t)(address - start) / BANK_BYTES);
  return bank < MAX_BANKS ? bank : (uint8_t)(MAX_BANKS - 1);
}

// How many banks a range of `length` bytes touches.
inline uint8_t bankCount(uint16_t length) {
  const uint8_t banks = (uint8_t)(((uint32_t)length + BANK_BYTES - 1) / BANK_BYTES);
  return banks < MAX_BANKS ? banks : MAX_BANKS;
}

// The last address of `bank` that a range of `length` bytes from `start`
// reaches, for the summary's bank headers: the bank's own end, or the
// range's where the range ends inside the bank (Detection measures in 4 KB
// steps, so 28 KB tests only 8000-AFFF of the second bank). In 32 bits: a
// bank from C000 ends at FFFF, and C000 + 4000 is 0 in 16.
inline uint16_t bankLast(uint16_t start, uint16_t length, uint8_t bank) {
  const uint32_t bankEnd = (uint32_t)start + (uint32_t)bank * BANK_BYTES + BANK_BYTES - 1;
  const uint32_t rangeEnd = (uint32_t)start + length - 1;
  return (uint16_t)(bankEnd < rangeEnd ? bankEnd : rangeEnd);
}

// The address lines of a bank of `bytes`: the largest power of two in it.
inline uint8_t addressLinesOf(uint32_t bytes) {
  uint8_t lines = 0;
  while ((2UL << lines) <= bytes) {
    lines++;
  }
  return lines;
}

// After one algorithm alone that found nothing: whether every tested bit of
// each bank of the range keeps two values. Six of the algorithms fill with
// one value and read it back, and a bit that no chip drives echoes the last
// write (docs/constraints.md, section 20): they pass where a chip is
// missing. Probes::cellFaults writes two values to a cell on every address
// line and puts the cells back. A bit that keeps no two values is reported
// to io.fault() once, in its bank. Returns how many banks had one.
template <typename Io>
uint8_t checkTwoValues(Io& io, uint16_t start, uint16_t length) {
  uint8_t found = 0;
  const uint8_t banks = bankCount(length);
  for (uint8_t bank = 0; bank < banks; bank++) {
    const uint32_t offset = (uint32_t)bank * BANK_BYTES;
    const uint32_t left = (uint32_t)length - offset;
    const uint16_t base = (uint16_t)(start + offset);
    const uint8_t wrong =
        (uint8_t)(Probes::cellFaults(io, base,
                                     addressLinesOf(left < BANK_BYTES ? left : BANK_BYTES)) &
                  io.testedBits());
    if (wrong != 0) {
      io.fault(base, wrong);
      found++;
    }
  }
  return found;
}

// One compared byte in per-bit counts: counts[n] goes up where `diff` has
// bit n. Only for a byte that was wrong.
inline void countBits(uint32_t counts[8], uint8_t diff) {
  for (uint8_t b = 0; b < 8; b++) {
    if (diff & (uint8_t)(1 << b)) {
      counts[b]++;
    }
  }
}

// Wrong bits per bank, over a whole run: bitErrors[bank][bit].
struct BankTotals {
  uint32_t bitErrors[MAX_BANKS][8];

  void clear() {
    for (uint8_t bank = 0; bank < MAX_BANKS; bank++) {
      for (uint8_t b = 0; b < 8; b++) {
        bitErrors[bank][b] = 0;
      }
    }
  }

  // One compared byte in `bank` with a 1 in `diff` for every wrong bit.
  void add(uint8_t bank, uint8_t diff) {
    countBits(bitErrors[bank], diff);
  }

  // Errors in one bit over all banks. Host tests only.
  uint32_t bitTotal(uint8_t bit) const {
    uint32_t total = 0;
    for (uint8_t bank = 0; bank < MAX_BANKS; bank++) {
      total += bitErrors[bank][bit];
    }
    return total;
  }
};

// Counts one compared byte. `diff` has a 1 for every bit that was wrong, and
// `expected` is what the byte was compared with. A wrong byte is also
// reported to the Io with its address, because the address decides which
// chip the bit is in.
template <typename Io>
void tally(Io& io, Result& result, uint16_t address, uint8_t expected, uint8_t diff) {
  if (diff != 0) {
    if (result.totalErrors == 0) {
      result.firstAddress = address;
      result.firstExpected = expected;
      result.firstDiff = diff;
    }
    result.totalErrors++;
    countBits(result.bitErrors, diff);
    io.fault(address, diff);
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

// Reads one byte, compares it with `expected` and counts the outcome.
template <typename Io>
void check(Io& io, Result& result, uint16_t address, uint8_t expected) {
  tally(io, result, address, expected, difference(io, address, expected));
}

// ---------------------------------------------------------------------------
// Building blocks. Addresses ascend unless the name says otherwise.
// ---------------------------------------------------------------------------

// Write `value` to every byte.
template <typename Io>
__attribute__((noinline)) void fill(Io& io, uint16_t start, uint16_t length, uint8_t value) {
  for (uint16_t i = 0; i < length; i++) {
    io.write((uint16_t)(start + i), value);
  }
}

// Read every byte and compare it with `expected`.
template <typename Io>
__attribute__((noinline)) void verify(Io& io, uint16_t start, uint16_t length, uint8_t expected,
                                      Result& result) {
  for (uint16_t i = 0; i < length; i++) {
    check(io, result, (uint16_t)(start + i), expected);
  }
}

// March element (r expected, w next), ascending.
template <typename Io>
__attribute__((noinline)) void marchUp(Io& io, uint16_t start, uint16_t length, uint8_t expected,
                                       uint8_t next, Result& result) {
  for (uint16_t i = 0; i < length; i++) {
    const uint16_t address = (uint16_t)(start + i);
    check(io, result, address, expected);
    io.write(address, next);
  }
}

// March element (r expected, w next), descending: from the last byte to the
// first. The counter runs from length down to 1 so that it never has to go
// below zero.
template <typename Io>
__attribute__((noinline)) void marchDown(Io& io, uint16_t start, uint16_t length, uint8_t expected,
                                         uint8_t next, Result& result) {
  for (uint16_t n = length; n > 0; n--) {
    const uint16_t address = (uint16_t)(start + (uint16_t)(n - 1));
    check(io, result, address, expected);
    io.write(address, next);
  }
}

// One cell of a March LA element: (r from, w to, w from, w to, r to).
template <typename Io>
void marchLaCell(Io& io, uint16_t address, uint8_t from, uint8_t to, Result& result) {
  check(io, result, address, from);
  io.write(address, to);
  io.write(address, from);
  io.write(address, to);
  check(io, result, address, to);
}

// The value the address-uniqueness test stores at an offset. Both halves of
// the offset are folded in: with the low byte alone the pattern would repeat
// every 256 bytes, and a fault on an address line above A7 would store the
// same value at both of the addresses it joins.
//
// Two offsets one address line apart then differ in the value bit of that
// line - for A6 in bit 6, which stock video RAM does not store and the test
// does not compare: an A6 alias there would pass. So bit 6 of the low byte
// is also folded into bit 7, and an A6 difference changes both. The fold is
// its own inverse, so each block of 256 offsets still holds all 256 values
// (a rotate, lo ^ (lo << 1 | lo >> 7), would give each value twice).
inline uint8_t uniqueValue(uint16_t offset, uint8_t pattern) {
  uint8_t lo = (uint8_t)offset;
  lo = (uint8_t)(lo ^ ((lo << 1) & 0x80));
  return (uint8_t)(lo ^ (uint8_t)(offset >> 8) ^ pattern);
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

  if (!io.step()) {
    return result;
  }
  for (uint16_t i = 0; i < length; i++) {
    for (uint8_t j = 0; j < 5; j++) {
      io.write((uint16_t)(start + i), pattern);
    }
  }
  if (!io.step()) {
    return result;
  }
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

  if (!io.step()) {
    return result;
  }
  fill(io, start, length, pattern);
  if (!io.step()) {
    return result;
  }
  for (uint16_t i = 0; i < length; i++) {
    uint8_t diff = 0;
    for (uint8_t j = 0; j < 5; j++) {
      diff |= difference(io, (uint16_t)(start + i), pattern);
    }
    tally(io, result, (uint16_t)(start + i), pattern, diff);
  }
  return result;
}

// Alternate 0x55 and 0xAA from byte to byte. normal: the first byte is 0x55.
template <typename Io>
Result checkerboard(Io& io, uint16_t start, uint16_t length, bool normal) {
  Result result = {};

  if (!io.step()) {
    return result;
  }
  bool toggle = normal;
  for (uint16_t i = 0; i < length; i++) {
    io.write((uint16_t)(start + i), toggle ? 0x55 : 0xAA);
    toggle = !toggle;
  }
  if (!io.step()) {
    return result;
  }
  toggle = normal;
  for (uint16_t i = 0; i < length; i++) {
    check(io, result, (uint16_t)(start + i), (toggle ? 0x55 : 0xAA));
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
    if (!io.step()) {
      return result;
    }
    fill(io, start, length, pattern);
    verify(io, start, length, pattern, result);
  }
  return result;
}

// The marches that are made of whole-range elements only, as data: one byte
// an element, what it does and, for the value it reads and the one it
// writes, whether each is the pattern or its inverse. march() runs them, a
// phase an element; the loops that read and write are the building blocks
// above, the same for every march.
const uint8_t MARCH_FILL = 0;    // w
const uint8_t MARCH_UP = 1;      // UP(r, w)
const uint8_t MARCH_DOWN = 2;    // DOWN(r, w)
const uint8_t MARCH_VERIFY = 3;  // r
const uint8_t MARCH_READ_INVERSE = 4;
const uint8_t MARCH_WRITE_INVERSE = 8;

template <typename Io>
Result march(Io& io, uint16_t start, uint16_t length, const uint8_t* elements, uint8_t count,
             uint8_t pattern) {
  Result result = {};
  for (uint8_t i = 0; i < count; i++) {
    if (!io.step()) {
      return result;
    }
    const uint8_t element = pgm_read_byte(&elements[i]);
    const uint8_t read = (element & MARCH_READ_INVERSE) != 0 ? (uint8_t)~pattern : pattern;
    const uint8_t write = (element & MARCH_WRITE_INVERSE) != 0 ? (uint8_t)~pattern : pattern;
    const uint8_t what = (uint8_t)(element & 3);
    if (what == MARCH_FILL) {
      fill(io, start, length, write);
    } else if (what == MARCH_UP) {
      marchUp(io, start, length, read, write, result);
    } else if (what == MARCH_DOWN) {
      marchDown(io, start, length, read, write, result);
    } else {
      verify(io, start, length, read, result);
    }
  }
  return result;
}

// March C-: {w0; UP(r0,w1); UP(r1,w0); DOWN(r0,w1); DOWN(r1,w0); r0}.
// The first descending element finds an idempotent coupling fault whose
// victim sits at a lower address than its aggressor, which no other element
// covers.
const uint8_t MARCH_C_ELEMENTS[] PROGMEM = {
    MARCH_FILL,
    MARCH_UP | MARCH_WRITE_INVERSE,
    MARCH_UP | MARCH_READ_INVERSE,
    MARCH_DOWN | MARCH_WRITE_INVERSE,
    MARCH_DOWN | MARCH_READ_INVERSE,
    MARCH_VERIFY,
};

template <typename Io>
Result marchC(Io& io, uint16_t start, uint16_t length) {
  return march(io, start, length, MARCH_C_ELEMENTS, sizeof(MARCH_C_ELEMENTS), 0x00);
}

// Moving inversion: {w p; UP(r p, w ~p); UP(r ~p, w p); r p}.
const uint8_t MOVING_INVERSION_ELEMENTS[] PROGMEM = {
    MARCH_FILL,
    MARCH_UP | MARCH_WRITE_INVERSE,
    MARCH_UP | MARCH_READ_INVERSE,
    MARCH_VERIFY,
};

template <typename Io>
Result movingInversion(Io& io, uint16_t start, uint16_t length, uint8_t pattern) {
  return march(io, start, length, MOVING_INVERSION_ELEMENTS, sizeof(MOVING_INVERSION_ELEMENTS),
               pattern);
}

// The march the suite labels "March SS":
// {w0; UP(r0,w1); DOWN(r1,w0); DOWN(r0,w1); UP(r1,w0); r0}.
// Ten operations per cell. It is not the March SS of the literature, which
// has 22: the name is the one the suite has always shown for this pass.
const uint8_t MARCH_SS_ELEMENTS[] PROGMEM = {
    MARCH_FILL,
    MARCH_UP | MARCH_WRITE_INVERSE,
    MARCH_DOWN | MARCH_READ_INVERSE,
    MARCH_DOWN | MARCH_WRITE_INVERSE,
    MARCH_UP | MARCH_READ_INVERSE,
    MARCH_VERIFY,
};

template <typename Io>
Result marchSS(Io& io, uint16_t start, uint16_t length) {
  return march(io, start, length, MARCH_SS_ELEMENTS, sizeof(MARCH_SS_ELEMENTS), 0x00);
}

// March LA:
//   {w0; UP(r0,w1,w0,w1,r1); UP(r1,w0,w1,w0,r0);
//        DOWN(r0,w1,w0,w1,r1); DOWN(r1,w0,w1,w0,r0); r0}
// The three writes between the two reads are what set it apart from March
// C-: they find linked faults that one write per cell cannot.
template <typename Io>
Result marchLA(Io& io, uint16_t start, uint16_t length) {
  Result result = {};
  if (!io.step()) {
    return result;
  }
  fill(io, start, length, 0x00);
  if (!io.step()) {
    return result;
  }
  for (uint16_t i = 0; i < length; i++) {
    marchLaCell(io, (uint16_t)(start + i), 0x00, 0xFF, result);
  }
  if (!io.step()) {
    return result;
  }
  for (uint16_t i = 0; i < length; i++) {
    marchLaCell(io, (uint16_t)(start + i), 0xFF, 0x00, result);
  }
  if (!io.step()) {
    return result;
  }
  for (uint16_t n = length; n > 0; n--) {
    marchLaCell(io, (uint16_t)(start + (uint16_t)(n - 1)), 0x00, 0xFF, result);
  }
  if (!io.step()) {
    return result;
  }
  for (uint16_t n = length; n > 0; n--) {
    marchLaCell(io, (uint16_t)(start + (uint16_t)(n - 1)), 0xFF, 0x00, result);
  }
  if (!io.step()) {
    return result;
  }
  verify(io, start, length, 0x00, result);
  return result;
}

// Read-destructive faults: write everything once, then read each byte up to
// numReads times without writing it again. A byte is left at its first wrong
// read, so it counts at most once.
template <typename Io>
Result readDestructive(Io& io, uint16_t start, uint16_t length, uint8_t pattern, uint8_t numReads) {
  Result result = {};
  if (!io.step()) {
    return result;
  }
  fill(io, start, length, pattern);
  for (uint16_t i = 0; i < length; i++) {
    for (uint8_t r = 0; r < numReads; r++) {
      const uint8_t diff = difference(io, (uint16_t)(start + i), pattern);
      tally(io, result, (uint16_t)(start + i), pattern, diff);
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
  if (!io.step()) {
    return result;
  }
  for (uint16_t i = 0; i < length; i++) {
    io.write((uint16_t)(start + i), uniqueValue(i, pattern));
  }
  if (!io.step()) {
    return result;
  }
  for (uint16_t i = 0; i < length; i++) {
    check(io, result, (uint16_t)(start + i), uniqueValue(i, pattern));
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
  if (!io.step()) {
    return result;
  }
  fill(io, start, length, pattern);
  for (uint8_t i = 0; i < repeatDelay; i++) {
    if (!io.step()) {
      return result;
    }
    io.pause(delayMs);
  }
  if (!io.step()) {
    return result;
  }
  verify(io, start, length, pattern, result);
  return result;
}

// ---------------------------------------------------------------------------
// The suite: which algorithms run, with what, in which order
// ---------------------------------------------------------------------------

enum class Algorithm : uint8_t {
  REPEATED_WRITE,
  REPEATED_READ,
  CHECKERBOARD,
  WALKING_ONES,
  WALKING_ZEROS,
  MARCH_C,
  MOVING_INVERSION,
  MARCH_SS,
  MARCH_LA,
  READ_DESTRUCTIVE,
  ADDRESS_UNIQUENESS,
  RETENTION,
};
const uint8_t ALGORITHM_COUNT = 12;
static_assert((uint8_t)Algorithm::RETENTION + 1 == ALGORITHM_COUNT, "a count of every algorithm");

// One pass of the suite: an algorithm and what it is run with. `argument` is
// the pattern, for the algorithms that take one. For the first three it says
// which of their two passes this is: 1 the normal one, 0 the inverted one.
// The others have none.
struct Pass {
  Algorithm algorithm;
  uint8_t argument;
};

const uint8_t READ_DESTRUCTIVE_READS = 5;  // reads of each byte per check
const uint16_t RETENTION_DELAY_MS = 1000;  // one wait of the retention pass
const uint8_t RETENTION_DELAYS = 5;        // and how many of them

// The suite, in the order it runs: algorithm, argument.
//
// All three moving-inversion patterns are fixed. A run has to be repeatable:
// a pattern that differed from run to run would find a fault once and not
// the next time.
const uint8_t PASS_COUNT = 19;
const uint8_t PASSES[PASS_COUNT][2] PROGMEM = {
    {(uint8_t)Algorithm::REPEATED_WRITE, 1},
    {(uint8_t)Algorithm::REPEATED_WRITE, 0},
    {(uint8_t)Algorithm::REPEATED_READ, 1},
    {(uint8_t)Algorithm::REPEATED_READ, 0},
    {(uint8_t)Algorithm::CHECKERBOARD, 1},
    {(uint8_t)Algorithm::CHECKERBOARD, 0},
    {(uint8_t)Algorithm::WALKING_ONES, 0},
    {(uint8_t)Algorithm::WALKING_ZEROS, 0},
    {(uint8_t)Algorithm::MARCH_C, 0},
    {(uint8_t)Algorithm::MOVING_INVERSION, 0x00},
    {(uint8_t)Algorithm::MOVING_INVERSION, 0x55},
    {(uint8_t)Algorithm::MOVING_INVERSION, 0xAA},
    {(uint8_t)Algorithm::MARCH_SS, 0},
    {(uint8_t)Algorithm::MARCH_LA, 0},
    {(uint8_t)Algorithm::READ_DESTRUCTIVE, 0xAA},
    {(uint8_t)Algorithm::READ_DESTRUCTIVE, 0x55},
    {(uint8_t)Algorithm::ADDRESS_UNIQUENESS, 0x55},
    {(uint8_t)Algorithm::ADDRESS_UNIQUENESS, 0xAA},
    {(uint8_t)Algorithm::RETENTION, 0xFF},
};

// Pass `index` of the suite, 0 to PASS_COUNT - 1.
inline Pass passAt(uint8_t index) {
  Pass pass;
  pass.algorithm = (Algorithm)pgm_read_byte(&PASSES[index][0]);
  pass.argument = pgm_read_byte(&PASSES[index][1]);
  return pass;
}

// A set of passes: bit n is pass n of the suite. The whole suite, or the
// passes of one algorithm.
typedef uint32_t PassSet;
const PassSet ALL_PASSES = ((PassSet)1 << PASS_COUNT) - 1;

inline bool hasPass(PassSet set, uint8_t pass) {
  return pass < PASS_COUNT && (set & ((PassSet)1 << pass)) != 0;
}

inline uint8_t passCount(PassSet set) {
  uint8_t count = 0;
  for (uint8_t pass = 0; pass < PASS_COUNT; pass++) {
    count = (uint8_t)(count + (hasPass(set, pass) ? 1 : 0));
  }
  return count;
}

// The passes of the suite that run one algorithm: both of "Checkerboard",
// the three patterns of "Moving Inversion", the one "March C-".
inline PassSet passesOf(Algorithm algorithm) {
  PassSet set = 0;
  for (uint8_t pass = 0; pass < PASS_COUNT; pass++) {
    if (passAt(pass).algorithm == algorithm) {
      set |= (PassSet)1 << pass;
    }
  }
  return set;
}

// Runs pass `index` of the suite on a range.
template <typename Io>
Result runPass(Io& io, uint8_t index, uint16_t start, uint16_t length) {
  const Pass pass = passAt(index);
  switch (pass.algorithm) {
    case Algorithm::REPEATED_WRITE:
      return repeatedWrite(io, start, length, pass.argument != 0);
    case Algorithm::REPEATED_READ:
      return repeatedRead(io, start, length, pass.argument != 0);
    case Algorithm::CHECKERBOARD:
      return checkerboard(io, start, length, pass.argument != 0);
    case Algorithm::WALKING_ONES:
      return walkingBit(io, start, length, true);
    case Algorithm::WALKING_ZEROS:
      return walkingBit(io, start, length, false);
    case Algorithm::MARCH_C:
      return marchC(io, start, length);
    case Algorithm::MOVING_INVERSION:
      return movingInversion(io, start, length, pass.argument);
    case Algorithm::MARCH_SS:
      return marchSS(io, start, length);
    case Algorithm::MARCH_LA:
      return marchLA(io, start, length);
    case Algorithm::READ_DESTRUCTIVE:
      return readDestructive(io, start, length, pass.argument, READ_DESTRUCTIVE_READS);
    case Algorithm::ADDRESS_UNIQUENESS:
      return addressUniqueness(io, start, length, pass.argument);
    case Algorithm::RETENTION:
      return retention(io, start, length, pass.argument, RETENTION_DELAY_MS, RETENTION_DELAYS);
  }
  return Result();
}

}  // namespace RamTests

#endif  // RAM_TESTS_H
