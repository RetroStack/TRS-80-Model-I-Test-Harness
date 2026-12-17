// The Expansion Interface's write path in both orders, 37E8 read a hundred
// times more, and the overlap marker (EiWritePath.h), on fake banks: memory
// that keeps the library's writes (RAS* first), the early ones (WR* first),
// both or neither; reads that answer or not; a bus whose lines keep the
// charge of what was last on them.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "EiWritePath.h"

using EiWritePath::Kept;

void setUp() {}
void tearDown() {}

namespace {

// A bus with memory where `memoryAt()` says, each cell a byte. A write keeps
// its byte where memory is and takes that order (`keepsRasFirst`,
// `keepsWrFirst`); a read of memory drives the cell's byte, but for
// `floatsHigh`, the bits of a chip out of its socket, which its buffer
// drives as 1. `emptySockets`: the buffer drives FF where memory would be,
// as Z29/Z31 do for a bank without chips. Elsewhere nothing drives a read:
// it returns what the lines hold, the last byte put on them.
struct FakeBus {
  uint8_t cells[0x10000];
  bool memoryLow;   // 4000-7FFF: the Model I's
  bool memoryHigh;  // 8000-FFFF: the interface's
  bool keepsRasFirst;
  bool keepsWrFirst;
  bool emptySockets;
  bool claimsModelI;  // the interface answers at 4000-7FFF as well
  uint8_t floatsHigh;
  uint8_t bus;
  uint16_t writes[16];
  bool wrFirst[16];
  uint8_t writeCount;

  FakeBus()
      : memoryLow(false),
        memoryHigh(true),
        keepsRasFirst(true),
        keepsWrFirst(true),
        emptySockets(false),
        claimsModelI(false),
        floatsHigh(0),
        bus(0x00),
        writeCount(0) {
    for (uint32_t i = 0; i < sizeof(cells); i++) {
      cells[i] = (uint8_t)(i * 37 + 11);
    }
  }

  bool memoryAt(uint16_t address) const {
    return address >= 0x8000 ? memoryHigh : (address >= 0x4000 && memoryLow);
  }
  // The interface's cell for an address it claims at 4000-7FFF: the same
  // fourteen lines, in its first bank.
  static uint16_t interfaceCell(uint16_t address) {
    return (uint16_t)(0x8000 | (address & 0x3FFF));
  }

  void note(uint16_t address, bool first) {
    if (writeCount < 16) {
      writes[writeCount] = address;
      wrFirst[writeCount] = first;
    }
    writeCount++;
  }
  void store(uint16_t address, uint8_t value, bool keeps) {
    bus = value;
    if (!keeps) {
      return;
    }
    if (memoryAt(address)) {
      cells[address] = value;
    }
    if (claimsModelI && address >= 0x4000 && address < 0x8000) {
      cells[interfaceCell(address)] = value;
    }
  }
  void write(uint16_t address, uint8_t value) {
    note(address, false);
    store(address, value, address < 0x8000 || keepsRasFirst);
  }
  void writeWrFirst(uint16_t address, uint8_t value) {
    note(address, true);
    store(address, value, keepsWrFirst);
  }
  void pull(uint8_t value) {
    bus = value;
  }
  uint8_t read(uint16_t address) {
    if (address >= 0x8000 && emptySockets) {
      bus = 0xFF;
    } else if (memoryAt(address)) {
      bus = (uint8_t)(cells[address] | (address >= 0x8000 ? floatsHigh : 0));
      if (claimsModelI && address < 0x8000) {
        bus = (uint8_t)(bus & cells[interfaceCell(address)]);  // both drive: 0 wins
      }
    }
    return bus;
  }
};

EiWritePath::Bank checkBank(FakeBus& bus, uint8_t bank) {
  EiWritePath::Bank result;
  EiWritePath::check(bus, bank, result);
  return result;
}

}  // namespace

// Five bits of eight changed as asked are a write kept, as memoryAnswers()
// counts; four are not.
void test_a_write_is_kept_with_five_bits_of_eight() {
  TEST_ASSERT_TRUE(EiWritePath::kept(0x00, 0xFF));
  TEST_ASSERT_TRUE(EiWritePath::kept(0x00, 0x1F));
  TEST_ASSERT_TRUE(EiWritePath::kept(0xA5, 0x5A ^ 0x07));
  TEST_ASSERT_FALSE(EiWritePath::kept(0x00, 0x0F));
  TEST_ASSERT_FALSE(EiWritePath::kept(0x3C, 0x3C));
}

// The verdicts from the two orders and the reads, and which say more than
// EI Check's bank line.
void test_what_each_pair_of_orders_and_reads_says() {
  EiWritePath::Bank bank = {true, true, 0xFF, 0x00};
  TEST_ASSERT_EQUAL((int)Kept::BOTH, (int)EiWritePath::keptOf(bank));
  bank.wrFirst = false;
  TEST_ASSERT_EQUAL((int)Kept::RAS_FIRST, (int)EiWritePath::keptOf(bank));
  bank.rasFirst = false;
  bank.wrFirst = true;
  TEST_ASSERT_EQUAL((int)Kept::WR_FIRST, (int)EiWritePath::keptOf(bank));
  bank.wrFirst = false;
  // Neither: a line driven LOW at the cell is a chip that answers.
  bank.driven = 0xFF;
  bank.value = 0xEF;
  TEST_ASSERT_EQUAL((int)Kept::READS_ONLY, (int)EiWritePath::keptOf(bank));
  bank.driven = 0x10;  // one line driven, and LOW
  TEST_ASSERT_EQUAL((int)Kept::READS_ONLY, (int)EiWritePath::keptOf(bank));
  // Every line driven HIGH: empty sockets behind their buffer.
  bank.driven = 0xFF;
  bank.value = 0xFF;
  TEST_ASSERT_EQUAL((int)Kept::NOTHING, (int)EiWritePath::keptOf(bank));
  // Nothing driven: what the pull-ups make of it.
  bank.driven = 0x00;
  bank.value = 0x00;
  TEST_ASSERT_EQUAL((int)Kept::NOTHING, (int)EiWritePath::keptOf(bank));

  TEST_ASSERT_FALSE(EiWritePath::notable(Kept::BOTH));
  TEST_ASSERT_FALSE(EiWritePath::notable(Kept::NOTHING));
  TEST_ASSERT_TRUE(EiWritePath::notable(Kept::RAS_FIRST));
  TEST_ASSERT_TRUE(EiWritePath::notable(Kept::WR_FIRST));
  TEST_ASSERT_TRUE(EiWritePath::notable(Kept::READS_ONLY));
}

// Memory that takes both orders keeps both, whatever the cell held, and
// holds that byte again afterwards.
void test_memory_that_takes_both_orders_keeps_both_and_is_put_back() {
  for (uint16_t value = 0; value <= 0xFF; value++) {
    FakeBus bus;
    bus.cells[0x8000] = (uint8_t)value;
    const EiWritePath::Bank result = checkBank(bus, 0);
    TEST_ASSERT_EQUAL((int)Kept::BOTH, (int)EiWritePath::keptOf(result));
    TEST_ASSERT_EQUAL_HEX8(value, bus.cells[0x8000]);
  }
}

// Late writes lost - the library's order, which on the interface's delay
// line may be a read-modify-write: only WR* first is kept, and it puts the
// cell back too. The design's Rev D risk, and why "nothing answers" at 8000
// can mean the write path.
void test_late_writes_lost_keep_only_wr_first_and_the_cell_is_put_back() {
  for (uint16_t value = 0; value <= 0xFF; value++) {
    FakeBus bus;
    bus.keepsRasFirst = false;
    bus.cells[0xC000] = (uint8_t)value;
    const EiWritePath::Bank result = checkBank(bus, 1);
    TEST_ASSERT_EQUAL((int)Kept::WR_FIRST, (int)EiWritePath::keptOf(result));
    TEST_ASSERT_TRUE(EiWritePath::notable(EiWritePath::keptOf(result)));
    TEST_ASSERT_EQUAL_HEX8(value, bus.cells[0xC000]);
    TEST_ASSERT_TRUE(bus.wrFirst[bus.writeCount - 1]);  // put back WR* first
  }
}

// Early writes lost: only the library's order is kept, and puts it back.
void test_early_writes_lost_keep_only_ras_first_and_the_cell_is_put_back() {
  for (uint16_t value = 0; value <= 0xFF; value++) {
    FakeBus bus;
    bus.keepsWrFirst = false;
    bus.cells[0x8000] = (uint8_t)value;
    const EiWritePath::Bank result = checkBank(bus, 0);
    TEST_ASSERT_EQUAL((int)Kept::RAS_FIRST, (int)EiWritePath::keptOf(result));
    TEST_ASSERT_EQUAL_HEX8(value, bus.cells[0x8000]);
    TEST_ASSERT_FALSE(bus.wrFirst[bus.writeCount - 1]);
  }
}

// Chips that answer reads and keep no write: reads answer, writes do not,
// and the cell is as it was. The limit of one cell: one that holds FF reads
// as empty sockets do.
void test_chips_that_keep_no_write_answer_reads() {
  FakeBus bus;
  bus.keepsRasFirst = false;
  bus.keepsWrFirst = false;
  bus.cells[0x8000] = 0x3C;
  const EiWritePath::Bank result = checkBank(bus, 0);
  TEST_ASSERT_FALSE(result.rasFirst || result.wrFirst);
  TEST_ASSERT_EQUAL_HEX8(0xFF, result.driven);
  TEST_ASSERT_EQUAL((int)Kept::READS_ONLY, (int)EiWritePath::keptOf(result));
  TEST_ASSERT_EQUAL_HEX8(0x3C, bus.cells[0x8000]);
  bus.cells[0x8000] = 0xFF;
  TEST_ASSERT_EQUAL((int)Kept::NOTHING, (int)EiWritePath::keptOf(checkBank(bus, 0)));
}

// No memory and nothing that drives: each byte written stays on the lines
// as their charge, and still no order reads as kept - the read-back follows
// a pull to the byte before it. Not "reads answer" either.
void test_a_bus_with_nothing_on_it_keeps_nothing_whatever_its_charge() {
  for (uint16_t charge = 0; charge <= 0xFF; charge++) {
    FakeBus bus;
    bus.memoryHigh = false;
    bus.bus = (uint8_t)charge;
    const EiWritePath::Bank result = checkBank(bus, 0);
    TEST_ASSERT_FALSE(result.rasFirst);
    TEST_ASSERT_FALSE(result.wrFirst);
    TEST_ASSERT_EQUAL_HEX8(0x00, result.driven);
    TEST_ASSERT_EQUAL((int)Kept::NOTHING, (int)EiWritePath::keptOf(result));
  }
}

// A bank without chips: its buffer drives FF on every read. Driven, but no
// memory: nothing, not "reads answer" - an interface with 16K is not a
// write path that fails.
void test_empty_sockets_are_nothing() {
  FakeBus bus;
  bus.emptySockets = true;
  const EiWritePath::Bank result = checkBank(bus, 1);
  TEST_ASSERT_EQUAL_HEX8(0xFF, result.driven);
  TEST_ASSERT_EQUAL_HEX8(0xFF, result.value);
  TEST_ASSERT_EQUAL((int)Kept::NOTHING, (int)EiWritePath::keptOf(result));
}

// A chip out of its socket leaves its bit 1 in every read: seven bits still
// follow, both orders are kept, and EI Check's bank check names the chip.
// Three out, the same; four, and no order is five bits.
void test_chips_out_of_their_sockets() {
  for (uint16_t value = 0; value <= 0xFF; value++) {
    FakeBus bus;
    bus.floatsHigh = 0x08;
    bus.cells[0x8000] = (uint8_t)value;
    TEST_ASSERT_EQUAL((int)Kept::BOTH, (int)EiWritePath::keptOf(checkBank(bus, 0)));
    bus.floatsHigh = 0x0B;
    TEST_ASSERT_EQUAL((int)Kept::BOTH, (int)EiWritePath::keptOf(checkBank(bus, 0)));
    bus.floatsHigh = 0x0F;
    const EiWritePath::Bank four = checkBank(bus, 0);
    TEST_ASSERT_FALSE(four.rasFirst && four.wrFirst);
  }
}

// The writes are the bank's first byte and nothing else: the library's
// order first, then WR* first, then the byte put back - in the library's
// order where both were kept.
void test_only_the_banks_cell_is_written_in_that_order() {
  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    FakeBus bus;
    checkBank(bus, bank);
    TEST_ASSERT_EQUAL_UINT8(3, bus.writeCount);
    for (uint8_t i = 0; i < 3; i++) {
      TEST_ASSERT_EQUAL_HEX16(EiChecks::bankStart(bank), bus.writes[i]);
    }
    TEST_ASSERT_FALSE(bus.wrFirst[0]);
    TEST_ASSERT_TRUE(bus.wrFirst[1]);
    TEST_ASSERT_FALSE(bus.wrFirst[2]);
  }
  TEST_ASSERT_EQUAL_HEX16(0x8000, EiChecks::bankStart(0));
  TEST_ASSERT_EQUAL_HEX16(0xC000, EiChecks::bankStart(1));
}

namespace {

// 37E8: four lines driven, F0 with no printer; every `flickerEvery`th read
// one of them is not driven and reads what the pull left on it.
struct FakeStatus {
  uint8_t bus;
  uint16_t reads;
  uint16_t flickerEvery;
  uint8_t value;

  FakeStatus() : bus(0), reads(0), flickerEvery(0), value(0xF0) {}

  void pull(uint8_t v) {
    bus = v;
  }
  uint8_t read(uint16_t address) {
    TEST_ASSERT_EQUAL_HEX16(EiChecks::PRINTER, address);
    reads++;
    uint8_t driven = 0xF0;
    if (flickerEvery != 0 && reads % flickerEvery == 0) {
      driven = 0x70;
    }
    return (uint8_t)((value & driven) | (bus & ~driven));
  }
};

}  // namespace

// A status that holds reads the same a hundred times; one whose buffer
// drops a line now and then differs on those reads; one that changed since
// the first read differs on all of them.
void test_the_status_read_a_hundred_times() {
  FakeStatus steady;
  const EiChecks::Status first = EiChecks::statusAt(steady, EiChecks::PRINTER);
  TEST_ASSERT_EQUAL_HEX8(0xF0, first.driven);
  TEST_ASSERT_EQUAL_HEX8(0xFF, first.value);  // D3-D0 undriven, pulled up
  TEST_ASSERT_EQUAL_UINT8(0, EiWritePath::statusDiffers(steady, EiChecks::PRINTER, first));
  TEST_ASSERT_EQUAL_UINT16(3 + 3 * EiWritePath::STATUS_READS, steady.reads);

  // Of each status's three reads, a dropped D7 shows in the one after the
  // pull low: reads 31, 124 and 217 of 300 are such reads.
  FakeStatus flicker;
  flicker.flickerEvery = 31;
  flicker.reads = 3;  // as after the first status
  TEST_ASSERT_EQUAL_UINT8(3, EiWritePath::statusDiffers(flicker, EiChecks::PRINTER, first));

  FakeStatus changed;
  changed.value = 0x30;  // a printer switched on since
  TEST_ASSERT_EQUAL_UINT8(EiWritePath::STATUS_READS,
                          EiWritePath::statusDiffers(changed, EiChecks::PRINTER, first));
}

// The Model I's memory at 4000 and the interface's at 8000, apart: both
// markers read back, both cells put back.
void test_the_overlap_marker_with_the_two_apart() {
  FakeBus bus;
  bus.memoryLow = true;
  bus.cells[0x4000] = 0x11;
  bus.cells[0x8000] = 0x22;
  EiWritePath::Overlap read;
  TEST_ASSERT_TRUE(EiWritePath::overlap(bus, read));
  TEST_ASSERT_TRUE(EiWritePath::independent(read));
  TEST_ASSERT_EQUAL_HEX8(EiWritePath::MODEL_I_MARK, read.modelI);
  TEST_ASSERT_EQUAL_HEX8(EiWritePath::EI_MARK, read.ei);
  TEST_ASSERT_EQUAL_HEX8(0x11, bus.cells[0x4000]);
  TEST_ASSERT_EQUAL_HEX8(0x22, bus.cells[0x8000]);
  for (uint8_t i = 0; i < bus.writeCount; i++) {
    TEST_ASSERT_TRUE(bus.writes[i] == 0x4000 || bus.writes[i] == 0x8000);
    TEST_ASSERT_FALSE(bus.wrFirst[i]);
  }
  // Nothing that answers at 8000: the bus there holds the Model I's marker
  // from the read before, which is not the interface's.
  bus.memoryHigh = false;
  TEST_ASSERT_TRUE(EiWritePath::overlap(bus, read));
  TEST_ASSERT_FALSE(EiWritePath::independent(read));
  TEST_ASSERT_EQUAL_HEX8(EiWritePath::MODEL_I_MARK, read.ei);
}

// An interface that also takes 4000-7FFF: the second marker lands in the
// cell it gives 4000, both drive the bus at 4000, and the two are not
// independent.
void test_the_overlap_marker_with_an_interface_that_takes_4000_too() {
  FakeBus bus;
  bus.memoryLow = true;
  bus.claimsModelI = true;
  EiWritePath::Overlap read;
  TEST_ASSERT_TRUE(EiWritePath::overlap(bus, read));
  TEST_ASSERT_FALSE(EiWritePath::independent(read));
  TEST_ASSERT_EQUAL_HEX8(EiWritePath::EI_MARK, read.ei);
  TEST_ASSERT_EQUAL_HEX8(EiWritePath::MODEL_I_MARK & EiWritePath::EI_MARK, read.modelI);
}

// No memory at 4000: nothing to judge the marker by. Not asked - nothing
// written at 8000 - and 4000 put back.
void test_no_overlap_marker_without_memory_at_4000() {
  FakeBus bus;
  bus.memoryLow = false;
  bus.cells[0x8000] = 0x22;
  EiWritePath::Overlap read;
  TEST_ASSERT_FALSE(EiWritePath::overlap(bus, read));
  for (uint8_t i = 0; i < bus.writeCount; i++) {
    TEST_ASSERT_EQUAL_HEX16(0x4000, bus.writes[i]);
  }
  TEST_ASSERT_EQUAL_HEX8(0x22, bus.cells[0x8000]);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_write_is_kept_with_five_bits_of_eight);
  RUN_TEST(test_what_each_pair_of_orders_and_reads_says);
  RUN_TEST(test_memory_that_takes_both_orders_keeps_both_and_is_put_back);
  RUN_TEST(test_late_writes_lost_keep_only_wr_first_and_the_cell_is_put_back);
  RUN_TEST(test_early_writes_lost_keep_only_ras_first_and_the_cell_is_put_back);
  RUN_TEST(test_chips_that_keep_no_write_answer_reads);
  RUN_TEST(test_a_bus_with_nothing_on_it_keeps_nothing_whatever_its_charge);
  RUN_TEST(test_empty_sockets_are_nothing);
  RUN_TEST(test_chips_out_of_their_sockets);
  RUN_TEST(test_only_the_banks_cell_is_written_in_that_order);
  RUN_TEST(test_the_status_read_a_hundred_times);
  RUN_TEST(test_the_overlap_marker_with_the_two_apart);
  RUN_TEST(test_the_overlap_marker_with_an_interface_that_takes_4000_too);
  RUN_TEST(test_no_overlap_marker_without_memory_at_4000);
  return UNITY_END();
}
