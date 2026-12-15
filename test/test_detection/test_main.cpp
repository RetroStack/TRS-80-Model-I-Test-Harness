// The hardware detection probes (M1TestHarness/Detection.h), run against the
// memory model.
//
// What detection reports is shown to the operator as fact and decides what
// the memory tests do next, so the probes must not be fooled by the ways a
// machine can be wrong: memory that repeats, memory that is not there, and a
// bus that returns the last byte written when nothing answers.
#include <stdint.h>
#include <unity.h>

#include "Detection.h"
#include "ModelIo.h"
#include "boardsim/ModelIMachine.h"
#include "boardsim/ProbeRun.h"

using Detection::LowerCase;

void setUp() {}
void tearDown() {}

// ---------------------------------------------------------------------------
// DRAM size
// ---------------------------------------------------------------------------

void test_dram_size_of_the_standard_configurations() {
  const uint16_t sizes[] = {4, 16, 32, 48};
  for (uint8_t i = 0; i < 4; i++) {
    Model1Memory memory(sizes[i]);
    ModelIo io(memory);
    TEST_ASSERT_EQUAL_UINT16(sizes[i], Detection::dramSize(io).sizeKB);
  }
}

void test_no_dram_answering_is_zero_not_a_default() {
  Model1Memory memory(0);
  ModelIo io(memory);
  TEST_ASSERT_EQUAL_UINT16(0, Detection::dramSize(io).sizeKB);
}

void test_memory_that_repeats_is_counted_once() {
  // A 4 KB machine whose upper address lines are not decoded: the same 4 KB
  // answer at every 4 KB step. Probing each block on its own finds "working
  // memory" in all of them.
  Model1Memory fourK(16);
  fourK.repeatDramEvery(0x1000);
  ModelIo fourKIo(fourK);
  TEST_ASSERT_EQUAL_UINT16(4, Detection::dramSize(fourKIo).sizeKB);

  // 16 KB answering throughout the 48 KB space.
  Model1Memory sixteenK(48);
  sixteenK.repeatDramEvery(0x4000);
  ModelIo sixteenKIo(sixteenK);
  TEST_ASSERT_EQUAL_UINT16(16, Detection::dramSize(sixteenKIo).sizeKB);
}

void test_a_block_that_does_not_hold_data_ends_the_scan() {
  // 16 KB fitted, but bit 2 of everything from 0x6000 up is dead.
  Model1Memory memory(16);
  memory.stickBit(0x6000, 0x7FFF, 2, false);
  ModelIo io(memory);
  const Detection::DramSize result = Detection::dramSize(io);
  TEST_ASSERT_EQUAL_UINT16(8, result.sizeKB);
  // The evidence for the log: where the scan ended and what came back.
  TEST_ASSERT_EQUAL_HEX16(0x6000, result.endAddress);
  TEST_ASSERT_TRUE(result.readFirst != result.wroteFirst ||
                   result.readSecond != result.wroteSecond);
}

void test_a_complete_scan_reports_no_end_address() {
  Model1Memory memory(48);
  ModelIo io(memory);
  TEST_ASSERT_EQUAL_HEX16(0x0000, Detection::dramSize(io).endAddress);
}

void test_the_dram_probe_leaves_memory_as_it_found_it() {
  Model1Memory memory(48);
  for (uint32_t address = 0x4000; address <= 0xFFFF; address += 0x1000) {
    memory.writeMemory((uint16_t)address, (uint8_t)(address >> 8));
    memory.writeMemory((uint16_t)(address + 1), (uint8_t)~(address >> 8));
  }
  ModelIo io(memory);
  Detection::dramSize(io);
  for (uint32_t address = 0x4000; address <= 0xFFFF; address += 0x1000) {
    TEST_ASSERT_EQUAL_HEX8((uint8_t)(address >> 8), memory.readMemory((uint16_t)address));
    TEST_ASSERT_EQUAL_HEX8((uint8_t)~(address >> 8), memory.readMemory((uint16_t)(address + 1)));
  }
}

// ---------------------------------------------------------------------------
// Lower-case modification
// ---------------------------------------------------------------------------

void test_a_stock_board_is_recognised() {
  Model1Memory memory(16, false);
  ModelIo io(memory);
  const Detection::LowerCaseProbe probe = Detection::lowerCaseMod(io);
  TEST_ASSERT_TRUE(LowerCase::STOCK == probe.verdict);
  // The readings behind the verdict, for the log: 00 reads 40, 60 reads 20.
  TEST_ASSERT_EQUAL_HEX8(0x40, probe.readAfter00);
  TEST_ASSERT_EQUAL_HEX8(0x20, probe.readAfter60);
}

void test_a_board_with_the_modification_is_recognised() {
  Model1Memory memory(16, true);
  ModelIo io(memory);
  const Detection::LowerCaseProbe probe = Detection::lowerCaseMod(io);
  TEST_ASSERT_TRUE(LowerCase::FITTED == probe.verdict);
  TEST_ASSERT_EQUAL_HEX8(0x00, probe.readAfter00);
  TEST_ASSERT_EQUAL_HEX8(0x60, probe.readAfter60);
}

void test_no_video_ram_answering_is_inconclusive_not_fitted() {
  // Nothing answers, so a read returns the last byte written. A probe that
  // writes a value and reads the same address back sees its own value and
  // concludes that the bit is stored.
  Model1Memory memory(16, false);
  memory.removeVideoRam();
  ModelIo io(memory);
  TEST_ASSERT_TRUE(LowerCase::INCONCLUSIVE == Detection::lowerCaseMod(io).verdict);
}

void test_a_dead_bit_6_chip_is_inconclusive() {
  // The modification is fitted but its chip is stuck: neither pattern fits.
  for (uint8_t level = 0; level < 2; level++) {
    Model1Memory memory(16, true);
    memory.stickBit(0x3C00, 0x3FFF, 6, level != 0);
    ModelIo io(memory);
    TEST_ASSERT_TRUE(LowerCase::INCONCLUSIVE == Detection::lowerCaseMod(io).verdict);
  }
}

void test_a_fault_in_an_unrelated_bit_does_not_change_the_verdict() {
  Model1Memory stock(16, false);
  stock.stickBit(0x3C00, 0x3FFF, 0, true);
  ModelIo stockIo(stock);
  TEST_ASSERT_TRUE(LowerCase::STOCK == Detection::lowerCaseMod(stockIo).verdict);

  Model1Memory fitted(16, true);
  fitted.stickBit(0x3C00, 0x3FFF, 3, true);
  ModelIo fittedIo(fitted);
  TEST_ASSERT_TRUE(LowerCase::FITTED == Detection::lowerCaseMod(fittedIo).verdict);
}

void test_the_lower_case_probe_leaves_the_screen_as_it_found_it() {
  Model1Memory memory(16, true);
  memory.writeMemory(0x3C00, 0x41);
  memory.writeMemory(0x3C01, 0x42);
  ModelIo io(memory);
  Detection::lowerCaseMod(io);
  TEST_ASSERT_EQUAL_HEX8(0x41, memory.readMemory(0x3C00));
  TEST_ASSERT_EQUAL_HEX8(0x42, memory.readMemory(0x3C01));
}

// ---------------------------------------------------------------------------
// ROM checksums of a bus that reads one value
// ---------------------------------------------------------------------------

namespace {

// The sum of `count` bytes that are all `value`, as the library computes a
// ROM checksum: modulo 65536.
uint16_t sumOf(uint8_t value, uint16_t count) {
  return (uint16_t)((uint32_t)value * count);
}

}  // namespace

void test_a_rom_area_that_reads_one_value_is_recognised() {
  // Nothing drives the bus and it reads FF, or 00: not a ROM.
  TEST_ASSERT_TRUE(Detection::romChecksumsOfOneValue(0xF000, 0xF000, 0xF000, 0xFC00));
  TEST_ASSERT_TRUE(Detection::romChecksumsOfOneValue(0x0000, 0x0000, 0x0000, 0x0000));

  // Any value: an open bus can hold the last byte that was on it.
  for (uint16_t value = 0; value < 256; value++) {
    const uint16_t fourK = sumOf((uint8_t)value, 4096);
    const uint16_t oneK = sumOf((uint8_t)value, 1024);
    TEST_ASSERT_TRUE(Detection::romChecksumsOfOneValue(fourK, fourK, fourK, oneK));
  }
}

void test_the_checksums_of_real_roms_are_not_taken_for_one_value() {
  // Level II 1.0, and the same with nothing in the fourth socket's range
  // answering.
  TEST_ASSERT_FALSE(Detection::romChecksumsOfOneValue(0xAE5D, 0xDA84, 0x4002, 0xFC00));
  TEST_ASSERT_FALSE(Detection::romChecksumsOfOneValue(0xAE5D, 0xDA84, 0x4002, 0x0000));
  // Three equal sums that no single value produces.
  TEST_ASSERT_FALSE(Detection::romChecksumsOfOneValue(0x1234, 0x1234, 0x1234, 0xFC00));
  // The 4 KB sums of FF with the 1 KB sum of another value.
  TEST_ASSERT_FALSE(Detection::romChecksumsOfOneValue(0xF000, 0xF000, 0xF000, 0x0400));
  // One socket differs: a ROM is answering there.
  TEST_ASSERT_FALSE(Detection::romChecksumsOfOneValue(0xF000, 0xF000, 0xE000, 0xFC00));
}

// ---------------------------------------------------------------------------
// ROM Detection's write check
// ---------------------------------------------------------------------------

namespace {

// The three ROM areas as the write check meets them, each one of three
// kinds. A ROM drives its byte at a read and ignores a write; memory in the
// ROM's place keeps what is written. In an empty socket nothing drives the
// lines: a read returns their charge, the last level put on them - a byte
// written, or one the harness's pins pull them to - as with library 2.2.1
// on a US board (docs/constraints.md, section 20).
struct RomAreaBus {
  enum Kind : uint8_t { EMPTY, ROM, RAM };

  RomAreaBus(Kind a, Kind b, Kind c) : lines(0x00) {
    kinds[0] = a;
    kinds[1] = b;
    kinds[2] = c;
    for (uint8_t area = 0; area < 3; area++) {
      cells[area] = (uint8_t)(0x31 + 0x42 * area);
    }
  }
  uint8_t read(uint16_t address) {
    const uint8_t area = (uint8_t)(address / Detection::ROM_AREA_BYTES);
    if (kinds[area] != EMPTY) {
      lines = cells[area];
    }
    return lines;
  }
  void write(uint16_t address, uint8_t value) {
    lines = value;
    const uint8_t area = (uint8_t)(address / Detection::ROM_AREA_BYTES);
    if (kinds[area] == RAM) {
      cells[area] = value;
    }
  }
  void pull(uint8_t value) {
    lines = value;
  }

  Kind kinds[3];
  uint8_t cells[3];
  uint8_t lines;
};

}  // namespace

void test_a_rom_ignores_the_writes() {
  RomAreaBus bus(RomAreaBus::ROM, RomAreaBus::ROM, RomAreaBus::ROM);
  TEST_ASSERT_EQUAL_HEX8(0x00, Detection::romWritesKept(bus));
  TEST_ASSERT_EQUAL_HEX8(0x31, bus.cells[0]);
}

void test_memory_in_the_roms_place_keeps_them_and_gets_its_bytes_back() {
  RomAreaBus bus(RomAreaBus::RAM, RomAreaBus::RAM, RomAreaBus::RAM);
  TEST_ASSERT_EQUAL_HEX8(0x07, Detection::romWritesKept(bus));
  for (uint8_t area = 0; area < 3; area++) {
    TEST_ASSERT_EQUAL_HEX8((uint8_t)(0x31 + 0x42 * area), bus.cells[area]);
  }
}

// A 4K Level I machine: ROM A, and nothing in B and C. The byte just
// written is what an empty socket's lines hold, and read back it is not
// what was read before: "kept, memory answers" for every press, until 1.8.0.
void test_an_empty_socket_does_not_keep_them() {
  RomAreaBus bus(RomAreaBus::ROM, RomAreaBus::EMPTY, RomAreaBus::EMPTY);
  TEST_ASSERT_EQUAL_HEX8(0x00, Detection::romWritesKept(bus));
}

// Each area for itself: the ROM, an empty socket, and memory.
void test_each_area_is_answered_for_itself() {
  RomAreaBus bus(RomAreaBus::ROM, RomAreaBus::EMPTY, RomAreaBus::RAM);
  TEST_ASSERT_EQUAL_HEX8(0x04, Detection::romWritesKept(bus));
  RomAreaBus other(RomAreaBus::RAM, RomAreaBus::EMPTY, RomAreaBus::ROM);
  TEST_ASSERT_EQUAL_HEX8(0x01, Detection::romWritesKept(other));
}

// What the scan's evidence says about why it ended.

namespace {

Detection::DramSize endedAt(uint16_t address, uint16_t sizeKB, uint8_t readFirst,
                            uint8_t readSecond) {
  const uint8_t block = (uint8_t)((address - 0x4000) / Detection::DRAM_BLOCK_BYTES);
  Detection::DramSize size = {sizeKB, address,   Detection::dramSignature(block),
                              0,      readFirst, readSecond};
  size.wroteSecond = (uint8_t)~Detection::dramSignature(block);
  return size;
}

}  // namespace

void test_a_bus_that_echoes_is_silence_not_a_fault() {
  // Nothing answers: both reads return the last byte written, whatever it was.
  TEST_ASSERT_EQUAL_HEX8(0x00, Detection::dramFaultyBits(endedAt(0x4000, 0, 0x5F, 0x5F)));
  TEST_ASSERT_EQUAL_HEX8(0x00, Detection::dramFaultyBits(endedAt(0x4000, 0, 0xFF, 0xFF)));
  TEST_ASSERT_EQUAL_HEX8(0x00, Detection::dramFaultyBits(endedAt(0x4000, 0, 0x00, 0x00)));
  // The same above the last block of a healthy machine.
  TEST_ASSERT_EQUAL_HEX8(0x00, Detection::dramFaultyBits(endedAt(0x8000, 16, 0x5F, 0x5F)));
}

void test_memory_with_a_bad_bit_is_a_fault_not_silence() {
  // Wrote A0 and 5F. Bit 3 stuck low: A0 and 57. Stuck high: A8 and 5F.
  TEST_ASSERT_EQUAL_HEX8(0x08, Detection::dramFaultyBits(endedAt(0x4000, 0, 0xA0, 0x57)));
  TEST_ASSERT_EQUAL_HEX8(0x08, Detection::dramFaultyBits(endedAt(0x4000, 0, 0xA8, 0x5F)));
  // Two chips, bits 0 and 7.
  TEST_ASSERT_EQUAL_HEX8(0x81, Detection::dramFaultyBits(endedAt(0x4000, 0, 0x20, 0x5E)));
  // In a later block: the second bank, in an Expansion Interface. Wrote A4 and 5B.
  TEST_ASSERT_EQUAL_HEX8(0x08, Detection::dramFaultyBits(endedAt(0x8000, 16, 0xA4, 0x53)));
}

void test_too_many_wrong_bits_are_not_called_a_fault() {
  // More than three: that is no longer a chip or two, and noise on a bus
  // that nothing drives looks the same.
  TEST_ASSERT_EQUAL_HEX8(0x00, Detection::dramFaultyBits(endedAt(0x4000, 0, 0xAF, 0x5F)));
  TEST_ASSERT_EQUAL_HEX8(0x00, Detection::dramFaultyBits(endedAt(0x4000, 0, 0x12, 0x34)));
}

void test_a_scan_that_ran_to_the_end_has_no_fault_to_name() {
  const Detection::DramSize whole = {48, 0, 0, 0, 0, 0};
  TEST_ASSERT_EQUAL_HEX8(0x00, Detection::dramFaultyBits(whole));
}

// The size the DRAM tests use while the operator has not chosen one.

void test_the_size_that_answered_is_taken_as_measured() {
  const Detection::DramSize whole = {48, 0, 0, 0, 0, 0};
  const Detection::ConfiguredDram configured = Detection::configuredDram(whole);
  TEST_ASSERT_EQUAL_UINT16(48, configured.sizeKB);
  TEST_ASSERT_FALSE(configured.assumed);
}

void test_with_nothing_answering_the_standard_16k_is_assumed() {
  const Detection::ConfiguredDram configured =
      Detection::configuredDram(endedAt(0x4000, 0, 0x5F, 0x5F));
  TEST_ASSERT_EQUAL_UINT16(16, configured.sizeKB);
  TEST_ASSERT_TRUE(configured.assumed);
}

// A scan that ended at memory with a bit wrong stopped below a faulty chip.
// The bank it ended in is memory all the same, and the tests are there to
// find that chip: they test it too, and the size says it was not measured.
void test_the_bank_a_faulty_chip_ended_the_scan_in_is_tested_too() {
  // Bank 1 of an Expansion Interface, bit 3: 16K answered.
  const Detection::DramSize second = endedAt(0x8000, 16, 0xA4, 0x53);
  TEST_ASSERT_EQUAL_UINT16(32, Detection::dramPresentKB(second));
  const Detection::ConfiguredDram configured = Detection::configuredDram(second);
  TEST_ASSERT_EQUAL_UINT16(32, configured.sizeKB);
  TEST_ASSERT_TRUE(configured.assumed);
  // Bank 0, a chip stuck: nothing counted, the first bank tested.
  const Detection::DramSize first = endedAt(0x4000, 0, 0xA0, 0x57);
  TEST_ASSERT_EQUAL_UINT16(16, Detection::dramPresentKB(first));
  TEST_ASSERT_EQUAL_UINT16(16, Detection::configuredDram(first).sizeKB);
  // Past the end of a healthy bank, nothing answers: nothing is added.
  TEST_ASSERT_EQUAL_UINT16(16, Detection::dramPresentKB(endedAt(0x8000, 16, 0x5F, 0x5F)));
  TEST_ASSERT_EQUAL_UINT16(48, Detection::dramPresentKB({48, 0, 0, 0, 0, 0}));
}

// Memory that repeats a block below it ended the scan there: an address
// line that does not reach the chips. With A13 lost on its way to the 4116s
// - the multiplexer, or the strap it goes through - 6000-7FFF are the cells
// of 4000-5FFF, and 6000 reads back exactly the pair written to 4000. The
// two block numbers differ in a bit, but no data bit is wrong: the scan
// names the block it repeats, no bits, and the bank still counts whole, so
// that the DRAM tests reach the fault.
void test_memory_that_repeats_a_lower_block_is_not_a_wrong_bit() {
  Model1Memory memory(16);
  memory.repeatDramEvery(0x2000);  // A13 lost
  ModelIo io(memory);
  const Detection::DramSize size = Detection::dramSize(io);
  TEST_ASSERT_EQUAL_UINT16(8, size.sizeKB);
  TEST_ASSERT_EQUAL_HEX16(0x6000, size.endAddress);
  TEST_ASSERT_EQUAL_HEX16(0x4000, Detection::dramRepeatOf(size));
  TEST_ASSERT_EQUAL_HEX8(0x00, Detection::dramFaultyBits(size));
  TEST_ASSERT_EQUAL_UINT16(16, Detection::dramPresentKB(size));
  const Detection::ConfiguredDram configured = Detection::configuredDram(size);
  TEST_ASSERT_EQUAL_UINT16(16, configured.sizeKB);
  TEST_ASSERT_TRUE(configured.assumed);

  // Every 4K the same cells: 5000 repeats 4000.
  Model1Memory fourK(16);
  fourK.repeatDramEvery(0x1000);
  ModelIo fourKIo(fourK);
  const Detection::DramSize four = Detection::dramSize(fourKIo);
  TEST_ASSERT_EQUAL_HEX16(0x4000, Detection::dramRepeatOf(four));
  TEST_ASSERT_EQUAL_HEX8(0x00, Detection::dramFaultyBits(four));
  TEST_ASSERT_EQUAL_UINT16(16, Detection::dramPresentKB(four));
  // The block below the end, whichever it is: 7000 with the pair of 5000.
  TEST_ASSERT_EQUAL_HEX16(0x5000, Detection::dramRepeatOf(endedAt(0x7000, 12, 0xA1, 0x5E)));
}

// A wrong bit, nothing answering, the pair of the block itself or of one
// above it, and a scan that ran to its end are not memory that repeats.
void test_only_the_exact_pair_of_a_block_below_is_a_repeat() {
  TEST_ASSERT_EQUAL_HEX16(0, Detection::dramRepeatOf(endedAt(0x4000, 0, 0xA0, 0x57)));
  TEST_ASSERT_EQUAL_HEX16(0, Detection::dramRepeatOf(endedAt(0x8000, 16, 0xA4, 0x53)));
  TEST_ASSERT_EQUAL_HEX16(0, Detection::dramRepeatOf(endedAt(0x8000, 16, 0x5F, 0x5F)));
  TEST_ASSERT_EQUAL_HEX16(0, Detection::dramRepeatOf(endedAt(0x6000, 8, 0xA0, 0x57)));
  TEST_ASSERT_EQUAL_HEX16(0, Detection::dramRepeatOf(endedAt(0x6000, 8, 0xA3, 0x5C)));
  TEST_ASSERT_EQUAL_HEX16(0, Detection::dramRepeatOf({48, 0, 0, 0, 0, 0}));
  // The bad-bit cases keep their bits.
  TEST_ASSERT_EQUAL_HEX8(0x08, Detection::dramFaultyBits(endedAt(0x6000, 8, 0xA2, 0x55)));
}

// ---------------------------------------------------------------------------
// The unused region and its edges
// ---------------------------------------------------------------------------

namespace {

// A bus where nothing answers but one address that changes from read to
// read; it counts the reads of the interface's latches.
struct FlickerIo {
  uint16_t flickers;
  uint8_t pulled;
  uint8_t toggle;
  uint16_t latchReads;
  uint16_t lowest;
  void pull(uint8_t value) {
    pulled = value;
  }
  uint8_t read(uint16_t address) {
    if (address >= 0x37E0 && address <= 0x37FF) {
      latchReads++;
    }
    if (address >= 0x3000 && address < lowest) {
      lowest = address;
    }
    if (address == flickers) {
      toggle ^= 0x10;
      return (uint8_t)(pulled ^ toggle);
    }
    return pulled;
  }
};

}  // namespace

void test_a_healthy_board_has_a_quiet_gap_and_its_edges() {
  BoardSim::RevGMachine machine;
  BoardSim::ProbeBus io(machine.bus);
  Detection::Region region;
  Detection::readRegion(io, false, region);
  TEST_ASSERT_EQUAL_HEX16(0x3000, region.first);
  TEST_ASSERT_EQUAL_UINT8(0, region.changing);
  TEST_ASSERT_EQUAL_HEX8(0xFF, region.romEnd);
  TEST_ASSERT_EQUAL_HEX8(0x00, region.gapFirst);
  TEST_ASSERT_EQUAL_HEX8(0x00, region.gapLast);
  TEST_ASSERT_EQUAL_HEX8(0xFF, region.videoFirst);
  TEST_ASSERT_EQUAL_HEX8(0xFF, region.videoLast);
  TEST_ASSERT_TRUE(Detection::edgesAsExpected(region));
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

void test_an_address_that_changes_between_reads_is_counted() {
  FlickerIo io = {0x3086, 0, 0, 0, 0xFFFF};  // the second of the sixteen
  Detection::Region region;
  Detection::readRegion(io, false, region);
  TEST_ASSERT_EQUAL_UINT8(1, region.changing);
  TEST_ASSERT_EQUAL_HEX16(0x3086, region.changedAt);
  TEST_ASSERT_FALSE(Detection::edgesAsExpected(region));  // no ROM, no video RAM
}

// 37E0-37FF is never read; on a Japanese board the gap begins at 3400.
void test_the_region_never_reads_the_interface_and_moves_on_japanese_boards() {
  FlickerIo io = {0, 0, 0, 0, 0xFFFF};
  Detection::Region region;
  Detection::readRegion(io, false, region);
  TEST_ASSERT_EQUAL_UINT16(0, io.latchReads);
  FlickerIo japanese = {0, 0, 0, 0, 0xFFFF};
  Detection::readRegion(japanese, true, region);
  TEST_ASSERT_EQUAL_HEX16(0x3400, region.first);
  TEST_ASSERT_EQUAL_UINT16(0, japanese.latchReads);
  TEST_ASSERT_EQUAL_HEX16(0x33FF, japanese.lowest);  // the ROM's last byte, socket D's
}

// A Japanese board's 4.7k data pull-up pack holds every undriven line high,
// against the pull-ups too: the gap reads as driven, and its edges would be
// called odd on every such board. There they are not judged; a US board's,
// or one not set, are as before.
void test_the_edges_are_not_judged_on_a_japanese_board() {
  Detection::Region stock = {0x3000, 0, 0, 0xFF, 0x00, 0x00, 0xFF, 0xFF};
  TEST_ASSERT_TRUE(Detection::edgesOf(stock, false) == Detection::Edges::AS_EXPECTED);
  Detection::Region pack = {0x3400, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  TEST_ASSERT_TRUE(Detection::edgesOf(pack, false) == Detection::Edges::ODD);
  TEST_ASSERT_TRUE(Detection::edgesOf(pack, true) == Detection::Edges::NOT_JUDGED);
  TEST_ASSERT_TRUE(Detection::edgesOf(stock, true) == Detection::Edges::NOT_JUDGED);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_dram_size_of_the_standard_configurations);
  RUN_TEST(test_no_dram_answering_is_zero_not_a_default);
  RUN_TEST(test_memory_that_repeats_is_counted_once);
  RUN_TEST(test_a_block_that_does_not_hold_data_ends_the_scan);
  RUN_TEST(test_a_complete_scan_reports_no_end_address);
  RUN_TEST(test_the_dram_probe_leaves_memory_as_it_found_it);
  RUN_TEST(test_a_bus_that_echoes_is_silence_not_a_fault);
  RUN_TEST(test_memory_with_a_bad_bit_is_a_fault_not_silence);
  RUN_TEST(test_too_many_wrong_bits_are_not_called_a_fault);
  RUN_TEST(test_a_scan_that_ran_to_the_end_has_no_fault_to_name);
  RUN_TEST(test_the_size_that_answered_is_taken_as_measured);
  RUN_TEST(test_with_nothing_answering_the_standard_16k_is_assumed);
  RUN_TEST(test_the_bank_a_faulty_chip_ended_the_scan_in_is_tested_too);
  RUN_TEST(test_memory_that_repeats_a_lower_block_is_not_a_wrong_bit);
  RUN_TEST(test_only_the_exact_pair_of_a_block_below_is_a_repeat);
  RUN_TEST(test_a_stock_board_is_recognised);
  RUN_TEST(test_a_board_with_the_modification_is_recognised);
  RUN_TEST(test_no_video_ram_answering_is_inconclusive_not_fitted);
  RUN_TEST(test_a_dead_bit_6_chip_is_inconclusive);
  RUN_TEST(test_a_fault_in_an_unrelated_bit_does_not_change_the_verdict);
  RUN_TEST(test_the_lower_case_probe_leaves_the_screen_as_it_found_it);
  RUN_TEST(test_a_rom_area_that_reads_one_value_is_recognised);
  RUN_TEST(test_the_checksums_of_real_roms_are_not_taken_for_one_value);
  RUN_TEST(test_a_rom_ignores_the_writes);
  RUN_TEST(test_memory_in_the_roms_place_keeps_them_and_gets_its_bytes_back);
  RUN_TEST(test_an_empty_socket_does_not_keep_them);
  RUN_TEST(test_each_area_is_answered_for_itself);
  RUN_TEST(test_a_healthy_board_has_a_quiet_gap_and_its_edges);
  RUN_TEST(test_an_address_that_changes_between_reads_is_counted);
  RUN_TEST(test_the_region_never_reads_the_interface_and_moves_on_japanese_boards);
  RUN_TEST(test_the_edges_are_not_judged_on_a_japanese_board);
  return UNITY_END();
}
