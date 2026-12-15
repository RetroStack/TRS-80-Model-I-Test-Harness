// The RAM test algorithms (M1TestHarness/RamTests.h), run against the memory
// model.
//
// Two kinds of test. Characterisation: on healthy memory every algorithm
// reports nothing, and does exactly the reads and writes its definition says.
// Fault injection: each kind of fault is found by the algorithm that exists
// to find it - and, where it matters, is shown to be missed by a simpler one,
// which is the reason the suite runs more than one algorithm.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "ModelIo.h"
#include "RamTests.h"
#include "memory_map.h"

using RamTests::Result;

void setUp() {}
void tearDown() {}

namespace {

const uint16_t DRAM = 0x4000;
const uint16_t SIXTEEN_KB = 0x4000;

const uint8_t PASS_COUNT = RamTests::PASS_COUNT;

// A pass of the suite as the firmware runs it.
template <typename Io>
Result runPass(uint8_t pass, Io& io, uint16_t start, uint16_t length) {
  return RamTests::runPass(io, pass, start, length);
}

// The nineteen passes written out by hand, in the order the suite has always
// run them. What RamTests::runPass() is checked against.
template <typename Io>
Result passByHand(uint8_t pass, Io& io, uint16_t start, uint16_t length) {
  switch (pass) {
    case 0:
      return RamTests::repeatedWrite(io, start, length, true);
    case 1:
      return RamTests::repeatedWrite(io, start, length, false);
    case 2:
      return RamTests::repeatedRead(io, start, length, true);
    case 3:
      return RamTests::repeatedRead(io, start, length, false);
    case 4:
      return RamTests::checkerboard(io, start, length, true);
    case 5:
      return RamTests::checkerboard(io, start, length, false);
    case 6:
      return RamTests::walkingBit(io, start, length, true);
    case 7:
      return RamTests::walkingBit(io, start, length, false);
    case 8:
      return RamTests::marchC(io, start, length);
    case 9:
      return RamTests::movingInversion(io, start, length, 0x00);
    case 10:
      return RamTests::movingInversion(io, start, length, 0x55);
    case 11:
      return RamTests::movingInversion(io, start, length, 0xAA);
    case 12:
      return RamTests::marchSS(io, start, length);
    case 13:
      return RamTests::marchLA(io, start, length);
    case 14:
      return RamTests::readDestructive(io, start, length, 0xAA, 5);
    case 15:
      return RamTests::readDestructive(io, start, length, 0x55, 5);
    case 16:
      return RamTests::addressUniqueness(io, start, length, 0x55);
    case 17:
      return RamTests::addressUniqueness(io, start, length, 0xAA);
    default:
      return RamTests::retention(io, start, length, 0xFF, 1000, 5);
  }
}

uint32_t errorsInOtherBits(const Result& result, uint8_t bit) {
  uint32_t others = 0;
  for (uint8_t b = 0; b < 8; b++) {
    if (b != bit) {
      others += result.bitErrors[b];
    }
  }
  return others;
}

void assertNoErrors(const Result& result, uint8_t pass) {
  char message[48];
  snprintf(message, sizeof(message), "pass %u reported errors on healthy memory", pass);
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, result.totalErrors, message);
  for (uint8_t b = 0; b < 8; b++) {
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, result.bitErrors[b], message);
  }
}

void assertOperations(const ModelIo& io, uint32_t reads, uint32_t writes, uint32_t steps) {
  TEST_ASSERT_EQUAL_UINT32(reads, io.reads);
  TEST_ASSERT_EQUAL_UINT32(writes, io.writes);
  TEST_ASSERT_EQUAL_UINT32(steps, io.steps);
}

}  // namespace

// ---------------------------------------------------------------------------
// The suite
// ---------------------------------------------------------------------------

void test_the_suite_has_nineteen_passes_of_twelve_algorithms() {
  TEST_ASSERT_EQUAL_UINT8(19, RamTests::PASS_COUNT);
  TEST_ASSERT_EQUAL_UINT8(12, RamTests::ALGORITHM_COUNT);

  // Every algorithm is in the suite, and the suite names no other.
  bool used[RamTests::ALGORITHM_COUNT] = {};
  for (uint8_t pass = 0; pass < RamTests::PASS_COUNT; pass++) {
    const uint8_t algorithm = (uint8_t)RamTests::passAt(pass).algorithm;
    TEST_ASSERT_LESS_THAN_UINT8(RamTests::ALGORITHM_COUNT, algorithm);
    used[algorithm] = true;
  }
  for (uint8_t algorithm = 0; algorithm < RamTests::ALGORITHM_COUNT; algorithm++) {
    TEST_ASSERT_TRUE(used[algorithm]);
  }
}

void test_the_suite_starts_with_the_fills_and_ends_with_retention() {
  using RamTests::Algorithm;
  TEST_ASSERT_TRUE(RamTests::passAt(0).algorithm == Algorithm::REPEATED_WRITE);
  TEST_ASSERT_EQUAL_UINT8(1, RamTests::passAt(0).argument);  // the normal pass first
  TEST_ASSERT_EQUAL_UINT8(0, RamTests::passAt(1).argument);  // then the inverted one
  TEST_ASSERT_TRUE(RamTests::passAt(8).algorithm == Algorithm::MARCH_C);
  TEST_ASSERT_TRUE(RamTests::passAt(11).algorithm == Algorithm::MOVING_INVERSION);
  TEST_ASSERT_EQUAL_HEX8(0xAA, RamTests::passAt(11).argument);
  TEST_ASSERT_TRUE(RamTests::passAt(18).algorithm == Algorithm::RETENTION);
  TEST_ASSERT_EQUAL_HEX8(0xFF, RamTests::passAt(18).argument);
}

// Each pass does what the pass written out by hand does: the same result,
// the same number of reads, writes, progress steps and waiting, on memory
// with a dead chip so that there is something to find.
void test_every_pass_of_the_suite_is_the_pass_written_out_by_hand() {
  for (uint8_t pass = 0; pass < RamTests::PASS_COUNT; pass++) {
    Model1Memory memoryA(16);
    Model1Memory memoryB(16);
    memoryA.stickBit(0x4000, 0x7FFF, 3, false);
    memoryB.stickBit(0x4000, 0x7FFF, 3, false);
    ModelIo ioA(memoryA);
    ModelIo ioB(memoryB);

    const Result suite = RamTests::runPass(ioA, pass, DRAM, 0x0400);
    const Result hand = passByHand(pass, ioB, DRAM, 0x0400);

    char message[32];
    snprintf(message, sizeof(message), "pass %u", pass);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(hand.totalErrors, suite.totalErrors, message);
    for (uint8_t b = 0; b < 8; b++) {
      TEST_ASSERT_EQUAL_UINT32_MESSAGE(hand.bitErrors[b], suite.bitErrors[b], message);
    }
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(ioB.reads, ioA.reads, message);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(ioB.writes, ioA.writes, message);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(ioB.steps, ioA.steps, message);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(ioB.pausedMs, ioA.pausedMs, message);
    for (uint16_t address = 0x4000; address < 0x4400; address++) {
      TEST_ASSERT_EQUAL_HEX8_MESSAGE(memoryB.readMemory(address), memoryA.readMemory(address),
                                     message);
    }
  }
}

// ---------------------------------------------------------------------------
// Characterisation
// ---------------------------------------------------------------------------

void test_tally_counts_one_error_per_byte_and_one_per_wrong_bit() {
  Model1Memory memory(16);
  ModelIo io(memory);
  Result result = {};
  RamTests::tally(io, result, 0x4000, 0x55, 0x00);
  TEST_ASSERT_EQUAL_UINT32(0, result.totalErrors);
  TEST_ASSERT_EQUAL_UINT32(0, io.faults);  // a correct byte is not reported
  RamTests::tally(io, result, 0x4001, 0xAA, 0x81);
  RamTests::tally(io, result, 0x4002, 0x55, 0x01);
  TEST_ASSERT_EQUAL_UINT32(2, result.totalErrors);
  TEST_ASSERT_EQUAL_UINT32(2, io.faults);
  TEST_ASSERT_EQUAL_HEX16(0x4001, io.firstFault);
  TEST_ASSERT_EQUAL_UINT32(2, result.bitErrors[0]);
  TEST_ASSERT_EQUAL_UINT32(1, result.bitErrors[7]);
  for (uint8_t b = 1; b < 7; b++) {
    TEST_ASSERT_EQUAL_UINT32(0, result.bitErrors[b]);
  }
  // The first wrong byte is kept, the second does not replace it.
  TEST_ASSERT_EQUAL_HEX16(0x4001, result.firstAddress);
  TEST_ASSERT_EQUAL_HEX8(0xAA, result.firstExpected);
  TEST_ASSERT_EQUAL_HEX8(0x81, result.firstDiff);
}

void test_healthy_16k_dram_passes_every_pass() {
  for (uint8_t pass = 0; pass < PASS_COUNT; pass++) {
    Model1Memory memory(16);
    ModelIo io(memory);
    assertNoErrors(runPass(pass, io, DRAM, SIXTEEN_KB), pass);
  }
}

void test_healthy_48k_dram_passes_up_to_the_last_address() {
  // 0x4000 + 0xC000 ends exactly at the top of memory: start + i must not
  // wrap, and the descending loops must reach the first byte.
  for (uint8_t pass = 0; pass < PASS_COUNT; pass++) {
    Model1Memory memory(48);
    ModelIo io(memory);
    assertNoErrors(runPass(pass, io, DRAM, 0xC000), pass);
  }
}

void test_healthy_video_ram_with_lower_case_mod_passes_every_pass() {
  for (uint8_t pass = 0; pass < PASS_COUNT; pass++) {
    Model1Memory memory(16, true);
    ModelIo io(memory);
    assertNoErrors(runPass(pass, io, Model1Memory::VIDEO_START, 0x0400), pass);
  }
}

void test_stock_video_ram_is_only_ever_reported_in_bit_6() {
  // Seven bits are stored; bit 6 is regenerated from bits 5 and 7. Nothing
  // else may be reported there.
  for (uint8_t pass = 0; pass < PASS_COUNT; pass++) {
    Model1Memory memory(16, false);
    ModelIo io(memory);
    const Result result = runPass(pass, io, Model1Memory::VIDEO_START, 0x0400);
    TEST_ASSERT_EQUAL_UINT32(0, errorsInOtherBits(result, 6));
  }
}

void test_each_algorithm_does_the_reads_and_writes_of_its_definition() {
  const uint32_t n = 300;  // not a multiple of 256
  struct Expected {
    uint32_t reads, writes, steps;
  };
  const Expected expected[PASS_COUNT] = {
      {n, 5 * n, 2},      {n, 5 * n, 2},                         // repeated write
      {5 * n, n, 2},      {5 * n, n, 2},                         // repeated read
      {n, n, 2},          {n, n, 2},                             // checkerboard
      {8 * n, 8 * n, 8},  {8 * n, 8 * n, 8},                     // walking ones, zeros
      {5 * n, 5 * n, 6},                                         // March C-
      {3 * n, 3 * n, 4},  {3 * n, 3 * n, 4}, {3 * n, 3 * n, 4},  // moving inversion
      {5 * n, 5 * n, 6},                                         // March SS
      {9 * n, 13 * n, 6},                                        // March LA
      {5 * n, n, 1},      {5 * n, n, 1},                         // read destructive, 5 reads
      {n, n, 2},          {n, n, 2},                             // address uniqueness
      {n, n, 7},                                                 // retention: fill, 5 waits, verify
  };
  for (uint8_t pass = 0; pass < PASS_COUNT; pass++) {
    Model1Memory memory(16);
    ModelIo io(memory);
    runPass(pass, io, DRAM, (uint16_t)n);
    assertOperations(io, expected[pass].reads, expected[pass].writes, expected[pass].steps);
  }
}

void test_retention_waits_the_requested_time() {
  Model1Memory memory(16);
  ModelIo io(memory);
  RamTests::retention(io, DRAM, 16, 0xFF, 1000, 5);
  TEST_ASSERT_EQUAL_UINT32(5000, io.pausedMs);
}

void test_a_range_of_one_byte_is_tested_once_per_element() {
  Model1Memory memory(16);
  ModelIo io(memory);
  const Result result = RamTests::marchC(io, 0x7FFF, 1);  // the last byte of 16 KB
  TEST_ASSERT_EQUAL_UINT32(0, result.totalErrors);
  assertOperations(io, 5, 5, 6);
}

void test_march_c_leaves_the_range_cleared_and_nothing_outside_it_touched() {
  Model1Memory memory(16);
  memory.writeMemory(0x40FF, 0x77);  // just below
  memory.writeMemory(0x4200, 0x99);  // just above
  ModelIo io(memory);
  RamTests::marchC(io, 0x4100, 0x0100);
  TEST_ASSERT_EQUAL_HEX8(0x00, memory.readMemory(0x4100));
  TEST_ASSERT_EQUAL_HEX8(0x00, memory.readMemory(0x41FF));
  TEST_ASSERT_EQUAL_HEX8(0x77, memory.readMemory(0x40FF));
  TEST_ASSERT_EQUAL_HEX8(0x99, memory.readMemory(0x4200));
}

void test_the_unique_value_differs_between_offsets_256_apart() {
  // The reason both halves of the offset are folded into the value.
  for (uint16_t low = 0; low < 256; low++) {
    TEST_ASSERT_NOT_EQUAL(RamTests::uniqueValue(low, 0x55),
                          RamTests::uniqueValue((uint16_t)(low + 0x0100), 0x55));
  }
  // Within one 256-byte block every value occurs exactly once.
  bool seen[256] = {};
  for (uint16_t offset = 0x0300; offset < 0x0400; offset++) {
    seen[RamTests::uniqueValue(offset, 0xAA)] = true;
  }
  for (uint16_t value = 0; value < 256; value++) {
    TEST_ASSERT_TRUE(seen[value]);
  }
}

namespace {

// Stock video RAM - seven chips, bit 6 made by a gate - with A6 lost on its
// way to them: the cells of 3C40-3C7F are those of 3C00-3C3F, and so on in
// every 128 bytes.
struct VideoRamWithoutA6 {
  uint8_t cells[0x0400];

  VideoRamWithoutA6() {
    memset(cells, 0, sizeof(cells));
  }
  uint8_t readMemory(uint16_t address) const {
    return cells[cellOf(address)];
  }
  void writeMemory(uint16_t address, uint8_t value) {
    cells[cellOf(address)] = (uint8_t)(value & 0xBF);  // no chip for bit 6
  }
  static uint16_t cellOf(uint16_t address) {
    return (uint16_t)((uint16_t)(address - Model1Memory::VIDEO_START) & 0x03BF);
  }
};

}  // namespace

void test_an_a6_alias_in_stock_video_ram_is_found_by_address_uniqueness() {
  // Two offsets one address line apart differ in the value bit of that line.
  // For A6 that was bit 6 alone, which stock video RAM does not store and the
  // test does not compare: the alias passed, and the run blamed "no two
  // values kept". Bit 6 is folded into bit 7 now.
  VideoRamWithoutA6 memory;
  BasicModelIo<VideoRamWithoutA6> io(memory, MemoryMap::videoRamStoredBits(false),
                                     Model1Memory::VIDEO_START);
  const Result result = RamTests::addressUniqueness(io, Model1Memory::VIDEO_START, 0x0400, 0x55);
  // Each offset with A6 low reads what its alias with A6 high wrote after it.
  TEST_ASSERT_EQUAL_UINT32(0x0200, result.totalErrors);
  TEST_ASSERT_EQUAL_UINT32(0x0200, result.bitErrors[7]);
  TEST_ASSERT_EQUAL_UINT32(0, result.bitErrors[6]);
}

void test_every_address_line_changes_a_tested_bit_of_the_unique_value() {
  // Video RAM: ten lines, bit 6 not tested on a stock board.
  const uint8_t stock = MemoryMap::videoRamStoredBits(false);
  for (uint16_t offset = 0; offset < 0x0400; offset++) {
    for (uint8_t line = 0; line < 10; line++) {
      const uint16_t other = (uint16_t)(offset ^ (1U << line));
      TEST_ASSERT_NOT_EQUAL(
          0, (RamTests::uniqueValue(offset, 0x55) ^ RamTests::uniqueValue(other, 0x55)) & stock);
    }
  }
  // DRAM: sixteen lines, every bit tested.
  for (uint32_t offset = 0; offset < 0xC000; offset += 7) {
    for (uint8_t line = 0; line < 16; line++) {
      const uint16_t other = (uint16_t)(offset ^ (1U << line));
      TEST_ASSERT_NOT_EQUAL(RamTests::uniqueValue((uint16_t)offset, 0xAA),
                            RamTests::uniqueValue(other, 0xAA));
    }
  }
}

void test_every_256_byte_block_holds_every_unique_value_once() {
  // The fold is a bijection: no two offsets of a block share a value, which
  // the test of a block of 256 cells needs.
  const uint8_t patterns[] = {0x55, 0xAA};
  for (uint8_t p = 0; p < 2; p++) {
    for (uint16_t block = 0; block < 256; block++) {
      bool seen[256] = {};
      for (uint16_t low = 0; low < 256; low++) {
        const uint8_t value = RamTests::uniqueValue((uint16_t)((block << 8) | low), patterns[p]);
        TEST_ASSERT_FALSE(seen[value]);
        seen[value] = true;
      }
    }
  }
}

// ---------------------------------------------------------------------------
// Bits that are not memory
// ---------------------------------------------------------------------------

void test_stock_video_ram_passes_every_pass_when_bit_6_is_not_under_test() {
  // The reproducer for the false failure: a healthy stock machine.
  const uint8_t tested = MemoryMap::videoRamStoredBits(false);
  for (uint8_t pass = 0; pass < PASS_COUNT; pass++) {
    Model1Memory memory(16, false);
    ModelIo io(memory, tested);
    assertNoErrors(runPass(pass, io, Model1Memory::VIDEO_START, 0x0400), pass);
  }
}

void test_a_fault_in_another_bit_is_still_found_with_bit_6_excluded() {
  const uint8_t tested = MemoryMap::videoRamStoredBits(false);
  Model1Memory memory(16, false);
  memory.stickBit(Model1Memory::VIDEO_START, 0x3FFF, 2, true);
  ModelIo io(memory, tested);
  const Result result = RamTests::marchC(io, Model1Memory::VIDEO_START, 0x0400);
  TEST_ASSERT_EQUAL_UINT32(3 * 0x0400UL, result.bitErrors[2]);
  TEST_ASSERT_EQUAL_UINT32(0, errorsInOtherBits(result, 2));
}

void test_an_untested_bit_does_not_end_the_read_destructive_test_early() {
  // That test leaves a byte at its first wrong read. Written 00, stock video
  // RAM reads 40 every time: if the untested bit counted as "wrong" there,
  // every byte would be read once instead of five times and a real fault at
  // the second to fifth read would be missed.
  const uint8_t tested = MemoryMap::videoRamStoredBits(false);
  Model1Memory memory(16, false);
  ModelIo io(memory, tested);
  const Result result = RamTests::readDestructive(io, Model1Memory::VIDEO_START, 0x0400, 0x00, 5);
  TEST_ASSERT_EQUAL_UINT32(0, result.totalErrors);
  TEST_ASSERT_EQUAL_UINT32(5 * 0x0400UL, io.reads);
}

// ---------------------------------------------------------------------------
// Which bank a fault is in
// ---------------------------------------------------------------------------

void test_bank_of_an_address() {
  // DRAM: three banks of 16 KB from 0x4000.
  TEST_ASSERT_EQUAL_UINT8(0, RamTests::bankOf(DRAM, 0x4000));
  TEST_ASSERT_EQUAL_UINT8(0, RamTests::bankOf(DRAM, 0x7FFF));
  TEST_ASSERT_EQUAL_UINT8(1, RamTests::bankOf(DRAM, 0x8000));
  TEST_ASSERT_EQUAL_UINT8(1, RamTests::bankOf(DRAM, 0xBFFF));
  TEST_ASSERT_EQUAL_UINT8(2, RamTests::bankOf(DRAM, 0xC000));
  TEST_ASSERT_EQUAL_UINT8(2, RamTests::bankOf(DRAM, 0xFFFF));
  // Video RAM is one bank.
  TEST_ASSERT_EQUAL_UINT8(0, RamTests::bankOf(0x3C00, 0x3C00));
  TEST_ASSERT_EQUAL_UINT8(0, RamTests::bankOf(0x3C00, 0x3FFF));
  // A range of more than three banks stays inside the table.
  TEST_ASSERT_EQUAL_UINT8(2, RamTests::bankOf(0x3800, 0xFFFF));
}

void test_bank_count_of_a_range() {
  TEST_ASSERT_EQUAL_UINT8(1, RamTests::bankCount(1));
  TEST_ASSERT_EQUAL_UINT8(1, RamTests::bankCount(0x0400));  // video RAM
  TEST_ASSERT_EQUAL_UINT8(1, RamTests::bankCount(0x4000));  // 16 KB
  TEST_ASSERT_EQUAL_UINT8(2, RamTests::bankCount(0x4001));
  TEST_ASSERT_EQUAL_UINT8(2, RamTests::bankCount(0x8000));  // 32 KB
  TEST_ASSERT_EQUAL_UINT8(3, RamTests::bankCount(0xC000));  // 48 KB
  TEST_ASSERT_EQUAL_UINT8(3, RamTests::bankCount(0xFFFF));
}

void test_a_bank_tested_in_part_ends_where_the_range_ends() {
  // Detection measures in 4 KB steps: 28 KB tests 8000-AFFF of the second
  // bank, and its header must not claim B000-BFFF as tested.
  TEST_ASSERT_EQUAL_HEX16(0x7FFF, RamTests::bankLast(DRAM, 0x7000, 0));
  TEST_ASSERT_EQUAL_HEX16(0xAFFF, RamTests::bankLast(DRAM, 0x7000, 1));
  // 20 KB and 44 KB: one 4 KB step into a bank, one short of its end.
  TEST_ASSERT_EQUAL_HEX16(0x8FFF, RamTests::bankLast(DRAM, 0x5000, 1));
  TEST_ASSERT_EQUAL_HEX16(0xEFFF, RamTests::bankLast(DRAM, 0xB000, 2));
  // Whole banks keep their 16 KB, the last one ending at FFFF (C000 + 4000
  // is 0 in 16 bits).
  TEST_ASSERT_EQUAL_HEX16(0x7FFF, RamTests::bankLast(DRAM, 0xC000, 0));
  TEST_ASSERT_EQUAL_HEX16(0xBFFF, RamTests::bankLast(DRAM, 0xC000, 1));
  TEST_ASSERT_EQUAL_HEX16(0xFFFF, RamTests::bankLast(DRAM, 0xC000, 2));
}

void test_a_dead_chip_in_the_expansion_interface_is_counted_in_its_own_bank() {
  // The reproducer: 48 KB, with bit 3 of the second bank dead. That chip is
  // in the Expansion Interface, not on the main board.
  Model1Memory memory(48);
  memory.stickBit(0x8000, 0xBFFF, 3, false);
  ModelIo io(memory);
  const Result result = RamTests::marchC(io, DRAM, 0xC000);

  TEST_ASSERT_EQUAL_UINT32(2UL * 0x4000, result.bitErrors[3]);
  TEST_ASSERT_EQUAL_UINT32(2UL * 0x4000, io.banks.bitErrors[1][3]);
  for (uint8_t b = 0; b < 8; b++) {
    TEST_ASSERT_EQUAL_UINT32(0, io.banks.bitErrors[0][b]);  // the main board is healthy
    TEST_ASSERT_EQUAL_UINT32(0, io.banks.bitErrors[2][b]);
  }
  TEST_ASSERT_EQUAL_HEX16(0x8000, io.firstFault);
}

void test_bank_totals_add_up_to_the_per_bit_totals() {
  // A different dead bit in each bank.
  Model1Memory memory(48);
  memory.stickBit(0x4000, 0x7FFF, 0, true);
  memory.stickBit(0x8000, 0xBFFF, 5, true);
  memory.stickBit(0xC000, 0xFFFF, 7, false);
  for (uint8_t pass = 0; pass < PASS_COUNT; pass++) {
    ModelIo io(memory);
    const Result result = runPass(pass, io, DRAM, 0xC000);
    for (uint8_t b = 0; b < 8; b++) {
      TEST_ASSERT_EQUAL_UINT32(result.bitErrors[b], io.banks.bitTotal(b));
    }
    TEST_ASSERT_EQUAL_UINT32(result.totalErrors, io.faults);
    // Each bank only ever reports its own dead bit.
    TEST_ASSERT_EQUAL_UINT32(io.banks.bitTotal(0), io.banks.bitErrors[0][0]);
    TEST_ASSERT_EQUAL_UINT32(io.banks.bitTotal(5), io.banks.bitErrors[1][5]);
    TEST_ASSERT_EQUAL_UINT32(io.banks.bitTotal(7), io.banks.bitErrors[2][7]);
  }
}

// ---------------------------------------------------------------------------
// Fault injection
// ---------------------------------------------------------------------------

void test_a_dead_chip_is_reported_in_its_bit_and_in_no_other() {
  // One 4116 holds one bit of the whole bank: bit 3 of all 16,384 bytes,
  // stuck at 0 and then stuck at 1. The expected counts follow from how often
  // each algorithm reads that bit expecting the level it cannot have.
  const uint32_t n = SIXTEEN_KB;
  struct Case {
    uint8_t pass;
    bool level;
    uint32_t errors;
  };
  const Case cases[] = {
      {6, false, 1 * n},  // walking ones: bit 3 is 1 in one of the eight patterns
      {6, true, 7 * n},   //               and 0 in the other seven
      {7, false, 7 * n},  // walking zeros: the other way round
      {7, true, 1 * n},  {8, false, 2 * n},  // March C-: two "read 1" elements
      {8, true, 3 * n},                      //           three "read 0" elements
  };
  for (uint8_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    Model1Memory memory(16);
    memory.stickBit(DRAM, 0x7FFF, 3, cases[i].level);
    ModelIo io(memory);
    const Result result = runPass(cases[i].pass, io, DRAM, SIXTEEN_KB);
    TEST_ASSERT_EQUAL_UINT32(cases[i].errors, result.bitErrors[3]);
    TEST_ASSERT_EQUAL_UINT32(cases[i].errors, result.totalErrors);
    TEST_ASSERT_EQUAL_UINT32(0, errorsInOtherBits(result, 3));
  }
}

void test_march_c_counts_a_single_stuck_cell_exactly() {
  // Bit 5 of one cell stuck at 1: wrong at each of the three "read 0"
  // elements, right at the two "read 1" elements.
  Model1Memory memory(16);
  memory.stickBit(0x5123, 0x5123, 5, true);
  ModelIo io(memory);
  const Result result = RamTests::marchC(io, DRAM, SIXTEEN_KB);
  TEST_ASSERT_EQUAL_UINT32(3, result.totalErrors);
  TEST_ASSERT_EQUAL_UINT32(3, result.bitErrors[5]);
  TEST_ASSERT_EQUAL_UINT32(0, errorsInOtherBits(result, 5));
}

void test_patterns_alone_miss_what_only_one_level_exposes() {
  // 0x55 has bit 3 clear: a cell whose bit 3 is stuck at 0 passes the 0x55
  // pass and fails the 0xAA pass. This is why each pattern test runs twice.
  Model1Memory memory(16);
  memory.stickBit(DRAM, 0x7FFF, 3, false);
  ModelIo normalIo(memory);
  TEST_ASSERT_EQUAL_UINT32(0, RamTests::repeatedWrite(normalIo, DRAM, 256, true).totalErrors);
  ModelIo invertedIo(memory);
  TEST_ASSERT_EQUAL_UINT32(256, RamTests::repeatedWrite(invertedIo, DRAM, 256, false).totalErrors);
}

void test_an_undecoded_address_line_is_found_by_address_uniqueness() {
  // A8 and up not decoded: 16 KB of addresses answered by 256 bytes.
  Model1Memory memory(16);
  memory.repeatDramEvery(0x0100);

  // A pattern that is the same in every cell cannot see it.
  ModelIo walkingIo(memory);
  TEST_ASSERT_EQUAL_UINT32(0, RamTests::walkingBit(walkingIo, DRAM, SIXTEEN_KB, true).totalErrors);

  // Every cell ends up holding the value of its last alias, the one in the
  // top 256 bytes of the range. Only those 256 offsets read back correctly.
  ModelIo uniqueIo(memory);
  const Result unique = RamTests::addressUniqueness(uniqueIo, DRAM, SIXTEEN_KB, 0x55);
  TEST_ASSERT_EQUAL_UINT32(SIXTEEN_KB - 256UL, unique.totalErrors);

  // The marches see it too: the second visit to a cell finds it already
  // changed.
  ModelIo marchIo(memory);
  TEST_ASSERT_TRUE(RamTests::marchC(marchIo, DRAM, SIXTEEN_KB).totalErrors > 0);
}

void test_a_coupling_fault_with_the_victim_below_is_found_by_march_c() {
  // A 0-to-1 write to bit 2 of 0x4200 also sets bit 2 of 0x4100, which lies
  // below it. Only a descending "read 0, write 1" visits the aggressor first
  // and then finds the victim already set.
  Model1Memory forMarch(16);
  forMarch.couple(0x4200, 0x4100, 2);
  ModelIo marchIo(forMarch);
  const Result march = RamTests::marchC(marchIo, DRAM, SIXTEEN_KB);
  TEST_ASSERT_EQUAL_UINT32(1, march.totalErrors);
  TEST_ASSERT_EQUAL_UINT32(1, march.bitErrors[2]);

  // Ascending pattern tests write the victim before the aggressor and never
  // notice.
  Model1Memory forWalking(16);
  forWalking.couple(0x4200, 0x4100, 2);
  ModelIo walkingIo(forWalking);
  TEST_ASSERT_EQUAL_UINT32(0, RamTests::walkingBit(walkingIo, DRAM, SIXTEEN_KB, true).totalErrors);
}

void test_a_read_disturb_fault_is_found_by_the_repeated_read_tests_only() {
  // Bit 7 of one cell flips at the third read after a write.
  Model1Memory forDestructive(16);
  forDestructive.disturbOnRead(0x6000, 7, 3);
  ModelIo destructiveIo(forDestructive);
  const Result destructive = RamTests::readDestructive(destructiveIo, DRAM, SIXTEEN_KB, 0xAA, 5);
  // Found once: the cell is left at its first wrong read.
  TEST_ASSERT_EQUAL_UINT32(1, destructive.totalErrors);
  TEST_ASSERT_EQUAL_UINT32(1, destructive.bitErrors[7]);
  // Two reads fewer than five were needed for that cell.
  TEST_ASSERT_EQUAL_UINT32(5UL * SIXTEEN_KB - 2, destructiveIo.reads);

  Model1Memory forRepeated(16);
  forRepeated.disturbOnRead(0x6000, 7, 3);
  ModelIo repeatedIo(forRepeated);
  const Result repeated = RamTests::repeatedRead(repeatedIo, DRAM, SIXTEEN_KB, true);
  // Three of the five reads are wrong; the cell still counts once.
  TEST_ASSERT_EQUAL_UINT32(1, repeated.totalErrors);

  // March C- never reads a cell twice without writing it in between.
  Model1Memory forMarch(16);
  forMarch.disturbOnRead(0x6000, 7, 3);
  ModelIo marchIo(forMarch);
  TEST_ASSERT_EQUAL_UINT32(0, RamTests::marchC(marchIo, DRAM, SIXTEEN_KB).totalErrors);
}

void test_memory_that_is_not_there_passes_fills_and_fails_everything_else() {
  // 16 KB fitted, the 256 bytes after it tested. Nothing answers there, so
  // every read returns the last byte the harness wrote.
  //
  // Filling the range with one value and reading it back therefore reports
  // nothing at all - on memory that does not exist.
  Model1Memory memory(16);
  ModelIo fillIo(memory);
  TEST_ASSERT_EQUAL_UINT32(0, RamTests::repeatedWrite(fillIo, 0x8000, 0x0100, true).totalErrors);
  TEST_ASSERT_EQUAL_UINT32(0, RamTests::walkingBit(fillIo, 0x8000, 0x0100, true).totalErrors);
  TEST_ASSERT_EQUAL_UINT32(0,
                           RamTests::retention(fillIo, 0x8000, 0x0100, 0xFF, 1000, 5).totalErrors);

  // Anything that expects neighbouring bytes to differ, or reads a byte after
  // writing a different one, does report it.
  ModelIo checkerIo(memory);
  // The last byte written was 0xAA (256 is even), so every 0x55 byte is wrong.
  TEST_ASSERT_EQUAL_UINT32(128,
                           RamTests::checkerboard(checkerIo, 0x8000, 0x0100, true).totalErrors);
  ModelIo uniqueIo(memory);
  // Only the last offset reads back the value written to it.
  TEST_ASSERT_EQUAL_UINT32(255,
                           RamTests::addressUniqueness(uniqueIo, 0x8000, 0x0100, 0x55).totalErrors);
  ModelIo marchIo(memory);
  TEST_ASSERT_TRUE(RamTests::marchC(marchIo, 0x8000, 0x0100).totalErrors > 0);
}

// One algorithm alone that fills with one value passes where no chip
// answers. The check of two values after it finds every bit that no chip
// drives, once in its bank; on memory that is there it finds nothing.
void test_the_check_of_two_values_finds_memory_that_is_not_there() {
  Model1Memory memory(16);
  memory.removeVideoRam();
  ModelIo video(memory, 0xBF, 0x3C00);  // a stock board: bit 6 is made, not stored
  TEST_ASSERT_EQUAL_UINT32(0, RamTests::repeatedWrite(video, 0x3C00, 0x0400, true).totalErrors);
  TEST_ASSERT_EQUAL_UINT8(1, RamTests::checkTwoValues(video, 0x3C00, 0x0400));
  TEST_ASSERT_EQUAL_UINT32(1, video.banks.bitErrors[0][3]);
  TEST_ASSERT_EQUAL_UINT32(0, video.banks.bitErrors[0][6]);

  // 16 KB fitted, 32 KB tested: the second bank is not there.
  ModelIo dram(memory);
  TEST_ASSERT_EQUAL_UINT8(1, RamTests::checkTwoValues(dram, DRAM, 0x8000));
  for (uint8_t bit = 0; bit < 8; bit++) {
    TEST_ASSERT_EQUAL_UINT32(0, dram.banks.bitErrors[0][bit]);
    TEST_ASSERT_EQUAL_UINT32(1, dram.banks.bitErrors[1][bit]);
  }

  // A bank of 4 KB is asked with the address lines it has.
  Model1Memory small(4);
  ModelIo four(small);
  TEST_ASSERT_EQUAL_UINT8(0, RamTests::checkTwoValues(four, DRAM, 0x1000));
}

// ---------------------------------------------------------------------------
// The first fault of a pass
// ---------------------------------------------------------------------------

void test_a_pass_without_errors_has_no_first_fault() {
  Model1Memory memory(16);
  ModelIo io(memory);
  const Result result = RamTests::marchC(io, DRAM, SIXTEEN_KB);
  TEST_ASSERT_EQUAL_UINT32(0, result.totalErrors);
  TEST_ASSERT_EQUAL_HEX8(0, result.firstDiff);
}

void test_the_first_fault_is_where_and_what_the_first_wrong_read_was() {
  // Bit 3 of one cell stuck at 0. March C- reads 00 everywhere first, which
  // the cell gets right, and then FF - where it reads F7.
  Model1Memory memory(16);
  memory.stickBit(0x4A31, 0x4A31, 3, false);
  ModelIo io(memory);
  const Result result = RamTests::marchC(io, DRAM, SIXTEEN_KB);

  TEST_ASSERT_GREATER_THAN_UINT32(0, result.totalErrors);
  TEST_ASSERT_EQUAL_HEX16(0x4A31, result.firstAddress);
  TEST_ASSERT_EQUAL_HEX8(0xFF, result.firstExpected);
  TEST_ASSERT_EQUAL_HEX8(0x08, result.firstDiff);
}

void test_later_faults_do_not_replace_the_first() {
  // A dead chip: every address is wrong, in ascending order of the first
  // read. The first fault is the first address, not the last.
  Model1Memory memory(16);
  memory.stickBit(0x4000, 0x7FFF, 5, true);
  ModelIo io(memory);
  const Result result = RamTests::checkerboard(io, DRAM, SIXTEEN_KB, true);

  TEST_ASSERT_GREATER_THAN_UINT32(1, result.totalErrors);
  TEST_ASSERT_EQUAL_HEX16(io.firstFault, result.firstAddress);
  TEST_ASSERT_EQUAL_HEX8(0x20, result.firstDiff);
  // The cell was expected to hold a value with bit 5 clear.
  TEST_ASSERT_EQUAL_HEX8(0, result.firstExpected & 0x20);
}

void test_the_first_fault_of_every_pass_names_a_wrong_bit_that_is_under_test() {
  // Stock video RAM: bit 6 is not memory. With it excluded a fault in bit 2
  // is the first fault; bit 6 never shows up in it. A bit stuck at 1 escapes
  // the passes that never write it 0 to that cell, so not every pass finds
  // it; how many do is counted, so that a pass that stops finding it shows.
  uint8_t finding = 0;
  for (uint8_t pass = 0; pass < PASS_COUNT; pass++) {
    Model1Memory memory(16, false);
    memory.stickBit(0x3C10, 0x3C10, 2, true);
    ModelIo io(memory, 0xBF, Model1Memory::VIDEO_START);
    const Result result = runPass(pass, io, Model1Memory::VIDEO_START, 0x0400);
    if (result.totalErrors != 0) {
      finding++;
      char message[32];
      snprintf(message, sizeof(message), "pass %u", pass);
      TEST_ASSERT_EQUAL_HEX16_MESSAGE(0x3C10, result.firstAddress, message);
      TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x04, result.firstDiff, message);
    }
  }
  TEST_ASSERT_EQUAL_UINT8(13, finding);  // of the 19
}

// ---------------------------------------------------------------------------
// Stopping a pass
// ---------------------------------------------------------------------------

void test_a_pass_that_is_stopped_at_its_first_step_touches_nothing() {
  for (uint8_t pass = 0; pass < PASS_COUNT; pass++) {
    Model1Memory memory(16);
    ModelIo io(memory);
    io.stopAtStep = 1;
    const Result result = runPass(pass, io, DRAM, 0x0400);

    char message[32];
    snprintf(message, sizeof(message), "pass %u", pass);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, io.steps, message);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, io.reads, message);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, io.writes, message);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, io.pausedMs, message);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, result.totalErrors, message);
  }
}

// Stopped at step n, a pass has done what the whole pass does before its
// step n and nothing after: it ends at that step, and the later the stop,
// the more it has read and written - up to the whole pass.
void test_a_pass_stops_at_the_step_it_is_told_to() {
  for (uint8_t pass = 0; pass < PASS_COUNT; pass++) {
    Model1Memory wholeMemory(16);
    ModelIo whole(wholeMemory);
    runPass(pass, whole, DRAM, 0x0400);

    uint32_t reads = 0;
    uint32_t writes = 0;
    for (uint32_t stop = 1; stop <= whole.steps; stop++) {
      Model1Memory memory(16);
      ModelIo io(memory);
      io.stopAtStep = stop;
      runPass(pass, io, DRAM, 0x0400);

      char message[40];
      snprintf(message, sizeof(message), "pass %u stopped at step %u", pass, (unsigned)stop);
      TEST_ASSERT_EQUAL_UINT32_MESSAGE(stop, io.steps, message);
      TEST_ASSERT_GREATER_OR_EQUAL_UINT32_MESSAGE(reads, io.reads, message);
      TEST_ASSERT_GREATER_OR_EQUAL_UINT32_MESSAGE(writes, io.writes, message);
      TEST_ASSERT_LESS_OR_EQUAL_UINT32_MESSAGE(whole.reads, io.reads, message);
      TEST_ASSERT_LESS_OR_EQUAL_UINT32_MESSAGE(whole.writes, io.writes, message);
      reads = io.reads;
      writes = io.writes;
    }
    // Stopping at the last step still leaves out what follows it.
    TEST_ASSERT_TRUE(reads < whole.reads || writes < whole.writes);
  }
}

void test_what_a_stopped_pass_found_so_far_is_kept() {
  // A dead chip and March C-: its second step already reads every cell wrong
  // (it reads the 00 the first step wrote, and the bit is stuck at 1).
  Model1Memory memory(16);
  memory.stickBit(0x4000, 0x7FFF, 1, true);
  ModelIo io(memory);
  io.stopAtStep = 3;
  const Result result = RamTests::marchC(io, DRAM, 0x0400);

  TEST_ASSERT_EQUAL_UINT32(0x0400, result.totalErrors);
  TEST_ASSERT_EQUAL_UINT32(0x0400, result.bitErrors[1]);
  TEST_ASSERT_EQUAL_HEX16(0x4000, result.firstAddress);
}

// ---------------------------------------------------------------------------
// Sets of passes: the whole suite, or the passes of one algorithm
// ---------------------------------------------------------------------------

void test_the_whole_suite_is_all_nineteen_passes() {
  TEST_ASSERT_EQUAL_UINT8(19, RamTests::passCount(RamTests::ALL_PASSES));
  for (uint8_t pass = 0; pass < RamTests::PASS_COUNT; pass++) {
    TEST_ASSERT_TRUE(RamTests::hasPass(RamTests::ALL_PASSES, pass));
  }
  TEST_ASSERT_FALSE(RamTests::hasPass(RamTests::ALL_PASSES, RamTests::PASS_COUNT));
  TEST_ASSERT_EQUAL_UINT8(0, RamTests::passCount(0));
}

void test_every_algorithm_has_its_passes_and_no_pass_has_two_algorithms() {
  RamTests::PassSet seen = 0;
  for (uint8_t a = 0; a < RamTests::ALGORITHM_COUNT; a++) {
    const RamTests::PassSet passes = RamTests::passesOf((RamTests::Algorithm)a);
    char message[48];
    snprintf(message, sizeof(message), "algorithm %u without a pass", a);
    TEST_ASSERT_TRUE_MESSAGE(passes != 0, message);
    snprintf(message, sizeof(message), "algorithm %u has a pass of another", a);
    TEST_ASSERT_TRUE_MESSAGE((passes & seen) == 0, message);
    seen |= passes;
    // Every pass in the set runs that algorithm.
    for (uint8_t pass = 0; pass < RamTests::PASS_COUNT; pass++) {
      if (RamTests::hasPass(passes, pass)) {
        snprintf(message, sizeof(message), "algorithm %u, pass %u", a, pass);
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(a, (uint8_t)RamTests::passAt(pass).algorithm, message);
      }
    }
  }
  TEST_ASSERT_TRUE(seen == RamTests::ALL_PASSES);
}

void test_the_passes_of_single_algorithms() {
  // Run once normal and once inverted.
  TEST_ASSERT_EQUAL_UINT8(
      2, RamTests::passCount(RamTests::passesOf(RamTests::Algorithm::CHECKERBOARD)));
  // No pattern: one pass.
  TEST_ASSERT_EQUAL_UINT8(1, RamTests::passCount(RamTests::passesOf(RamTests::Algorithm::MARCH_C)));
  TEST_ASSERT_EQUAL_UINT8(
      1, RamTests::passCount(RamTests::passesOf(RamTests::Algorithm::WALKING_ONES)));
}

void test_running_the_passes_of_one_algorithm_finds_what_the_suite_finds_with_it() {
  // A stuck bit in perfect RAM: the passes of March C- on their own report
  // the same errors as those passes do inside the whole suite.
  const RamTests::PassSet passes = RamTests::passesOf(RamTests::Algorithm::MARCH_C);
  uint32_t alone = 0;
  uint32_t inSuite = 0;
  for (uint8_t pass = 0; pass < RamTests::PASS_COUNT; pass++) {
    Model1Memory memory(16);
    memory.stickBit(0x4123, 0x4123, 3, false);
    ModelIo io(memory);
    const uint32_t errors = RamTests::runPass(io, pass, 0x4000, 0x0400).totalErrors;
    if (RamTests::hasPass(passes, pass)) {
      alone += errors;
    }
    if ((uint8_t)RamTests::passAt(pass).algorithm == (uint8_t)RamTests::Algorithm::MARCH_C) {
      inSuite += errors;
    }
  }
  TEST_ASSERT_TRUE(alone > 0);
  TEST_ASSERT_EQUAL_UINT32(inSuite, alone);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_suite_has_nineteen_passes_of_twelve_algorithms);
  RUN_TEST(test_the_suite_starts_with_the_fills_and_ends_with_retention);
  RUN_TEST(test_every_pass_of_the_suite_is_the_pass_written_out_by_hand);
  RUN_TEST(test_tally_counts_one_error_per_byte_and_one_per_wrong_bit);
  RUN_TEST(test_healthy_16k_dram_passes_every_pass);
  RUN_TEST(test_healthy_48k_dram_passes_up_to_the_last_address);
  RUN_TEST(test_healthy_video_ram_with_lower_case_mod_passes_every_pass);
  RUN_TEST(test_stock_video_ram_is_only_ever_reported_in_bit_6);
  RUN_TEST(test_each_algorithm_does_the_reads_and_writes_of_its_definition);
  RUN_TEST(test_retention_waits_the_requested_time);
  RUN_TEST(test_a_range_of_one_byte_is_tested_once_per_element);
  RUN_TEST(test_march_c_leaves_the_range_cleared_and_nothing_outside_it_touched);
  RUN_TEST(test_the_unique_value_differs_between_offsets_256_apart);
  RUN_TEST(test_an_a6_alias_in_stock_video_ram_is_found_by_address_uniqueness);
  RUN_TEST(test_every_address_line_changes_a_tested_bit_of_the_unique_value);
  RUN_TEST(test_every_256_byte_block_holds_every_unique_value_once);
  RUN_TEST(test_stock_video_ram_passes_every_pass_when_bit_6_is_not_under_test);
  RUN_TEST(test_a_fault_in_another_bit_is_still_found_with_bit_6_excluded);
  RUN_TEST(test_an_untested_bit_does_not_end_the_read_destructive_test_early);
  RUN_TEST(test_bank_of_an_address);
  RUN_TEST(test_bank_count_of_a_range);
  RUN_TEST(test_a_bank_tested_in_part_ends_where_the_range_ends);
  RUN_TEST(test_a_dead_chip_in_the_expansion_interface_is_counted_in_its_own_bank);
  RUN_TEST(test_bank_totals_add_up_to_the_per_bit_totals);
  RUN_TEST(test_a_dead_chip_is_reported_in_its_bit_and_in_no_other);
  RUN_TEST(test_march_c_counts_a_single_stuck_cell_exactly);
  RUN_TEST(test_patterns_alone_miss_what_only_one_level_exposes);
  RUN_TEST(test_an_undecoded_address_line_is_found_by_address_uniqueness);
  RUN_TEST(test_a_coupling_fault_with_the_victim_below_is_found_by_march_c);
  RUN_TEST(test_a_read_disturb_fault_is_found_by_the_repeated_read_tests_only);
  RUN_TEST(test_memory_that_is_not_there_passes_fills_and_fails_everything_else);
  RUN_TEST(test_the_check_of_two_values_finds_memory_that_is_not_there);
  RUN_TEST(test_a_pass_without_errors_has_no_first_fault);
  RUN_TEST(test_the_first_fault_is_where_and_what_the_first_wrong_read_was);
  RUN_TEST(test_later_faults_do_not_replace_the_first);
  RUN_TEST(test_the_first_fault_of_every_pass_names_a_wrong_bit_that_is_under_test);
  RUN_TEST(test_a_pass_that_is_stopped_at_its_first_step_touches_nothing);
  RUN_TEST(test_a_pass_stops_at_the_step_it_is_told_to);
  RUN_TEST(test_what_a_stopped_pass_found_so_far_is_kept);
  RUN_TEST(test_the_whole_suite_is_all_nineteen_passes);
  RUN_TEST(test_every_algorithm_has_its_passes_and_no_pass_has_two_algorithms);
  RUN_TEST(test_the_passes_of_single_algorithms);
  RUN_TEST(test_running_the_passes_of_one_algorithm_finds_what_the_suite_finds_with_it);
  return UNITY_END();
}
