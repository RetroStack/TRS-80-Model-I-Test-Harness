// The firmware's own test logic on the board model, healthy and with a fault
// put where faults are: on a pin, a net or a whole part.
//
// This is the first place where "what does this test report when that part
// is bad" is found out and not assumed. The expectations are worked out from
// the circuit; the model has to agree.
#include <stdint.h>
#include <unity.h>

#include "BusCanary.h"
#include "Detection.h"
#include "ModelIo.h"
#include "RamIcNames.h"
#include "RamTests.h"
#include "boardsim/ModelIMachine.h"

using BoardSim::L0;
using BoardSim::PinFault;
using BoardSim::SimBus;

void setUp() {}
void tearDown() {}

namespace {

typedef BoardSim::RevGMachine Machine;
typedef BasicModelIo<SimBus> BoardIo;

// The chip behind each data bit, from the firmware's own tables for a Model I
// that is not Japanese (RamIcNames.h), read as the firmware reads them. Bit 6
// of the video RAM has no chip on a stock board: "LC" is the lower-case
// modification, which has no designator.
struct ChipName {
  char text[4];
};
ChipName chipOf(const RamBankInfo* bank, uint8_t bit) {
  RamBankInfo info;
  memcpy_P(&info, bank, sizeof(info));
  ChipName name;
  memcpy(name.text, info.ics[bit], sizeof(name.text));
  return name;
}

const uint8_t VIDEO_BITS = 0xBF;  // what the firmware tests of video RAM on a stock board

// The bits in which a set of passes found errors.
struct Errors {
  uint32_t total;
  uint8_t bits;
};

Errors runPasses(Machine& machine, uint16_t start, uint16_t length, uint8_t firstPass,
                 uint8_t lastPass, uint8_t testedBits = 0xFF) {
  BoardIo io(machine.bus, testedBits, start);
  Errors errors = {0, 0};
  for (uint8_t pass = firstPass; pass <= lastPass; pass++) {
    const RamTests::Result result = RamTests::runPass(io, pass, start, length);
    errors.total += result.totalErrors;
    for (uint8_t bit = 0; bit < 8; bit++) {
      if (result.bitErrors[bit] != 0) {
        errors.bits = (uint8_t)(errors.bits | (1 << bit));
      }
    }
  }
  return errors;
}

// The quick passes: repeated write, repeated read, checkerboard - each both
// ways. Enough for a bit that is dead.
Errors quickPasses(Machine& machine, uint16_t start, uint8_t testedBits = 0xFF) {
  return runPasses(machine, start, 32, 0, 5, testedBits);
}

uint8_t bitCount(uint8_t value) {
  uint8_t count = 0;
  for (; value != 0; value = (uint8_t)(value & (value - 1))) {
    count++;
  }
  return count;
}

}  // namespace

// ---------------------------------------------------------------------------
// A healthy board
// ---------------------------------------------------------------------------

void test_the_whole_ram_suite_passes_on_a_healthy_board() {
  Machine machine;
  const uint8_t last = (uint8_t)(RamTests::PASS_COUNT - 1);
  TEST_ASSERT_EQUAL_UINT32(0, runPasses(machine, 0x4000, 48, 0, last).total);
  TEST_ASSERT_EQUAL_UINT32(0, runPasses(machine, 0x7FD0, 48, 0, last).total);  // to the last byte
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

void test_the_video_ram_suite_passes_with_bit_6_left_out() {
  Machine machine;
  const uint8_t last = (uint8_t)(RamTests::PASS_COUNT - 1);
  TEST_ASSERT_EQUAL_UINT32(0, runPasses(machine, 0x3C00, 48, 0, last, VIDEO_BITS).total);
  // With bit 6 under test the walking-bit passes fail, and in bit 6 alone:
  // the bit is not stored but made from bits 5 and 7.
  TEST_ASSERT_EQUAL_HEX8(0x40, runPasses(machine, 0x3C00, 48, 6, 7, 0xFF).bits);
  // The checkerboard cannot tell: 55 and AA both happen to obey the rule.
  TEST_ASSERT_EQUAL_HEX8(0x00, runPasses(machine, 0x3C00, 48, 4, 5, 0xFF).bits);
}

void test_detection_finds_16k_and_a_stock_video_ram() {
  Machine machine;
  BoardIo io(machine.bus);
  const Detection::DramSize size = Detection::dramSize(io);
  TEST_ASSERT_EQUAL_UINT16(16, size.sizeKB);
  TEST_ASSERT_EQUAL_HEX16(0x8000, size.endAddress);
  TEST_ASSERT_TRUE(Detection::lowerCaseMod(io).verdict == Detection::LowerCase::STOCK);
}

void test_the_takeover_check_reads_the_same_rom_every_time() {
  Machine machine;
  BoardIo io(machine.bus);
  BusCanary::Known known = {false, 0};
  TEST_ASSERT_TRUE(BusCanary::check(io, known) == BusCanary::Verdict::SAME);
  machine.bus.releaseBus();
  machine.bus.takeBus();
  TEST_ASSERT_TRUE(BusCanary::check(io, known) == BusCanary::Verdict::SAME);
  TEST_ASSERT_EQUAL_UINT32(0, io.writes);  // it writes nothing
}

// ---------------------------------------------------------------------------
// Memory chips
// ---------------------------------------------------------------------------

void test_each_dram_chip_the_firmware_names_is_the_chip_on_that_bit() {
  const RamBankInfo* mainBoard = RamIcNames::dram(BoardFamily::US, true);
  for (uint8_t bit = 0; bit < 8; bit++) {
    const ChipName chip = chipOf(mainBoard, bit);
    Machine machine;
    TEST_ASSERT_TRUE_MESSAGE(machine.part(chip.text) >= 0, chip.text);
    machine.board.removePart(machine.part(chip.text));
    const Errors errors = quickPasses(machine, 0x4000);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(1 << bit, errors.bits, chip.text);
  }
}

void test_each_video_ram_chip_the_firmware_names_is_the_chip_on_that_bit() {
  for (uint8_t bit = 0; bit < 8; bit++) {
    const ChipName chip = chipOf(RamIcNames::vram(BoardFamily::US), bit);
    if (strcmp(chip.text, "LC") == 0) {
      TEST_ASSERT_EQUAL_UINT8(6, bit);
      continue;
    }
    Machine machine;
    TEST_ASSERT_TRUE_MESSAGE(machine.part(chip.text) >= 0, chip.text);
    machine.board.removePart(machine.part(chip.text));
    const Errors errors = quickPasses(machine, 0x3C00, VIDEO_BITS);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(1 << bit, errors.bits, chip.text);
  }
}

void test_a_dram_output_stuck_shows_in_its_bit_alone() {
  // Pin 14 of a 4116 is its data output.
  {
    Machine machine;
    machine.board.faultPin(machine.part("Z19"), 14, PinFault::STUCK_LOW);
    TEST_ASSERT_EQUAL_HEX8(0x08, quickPasses(machine, 0x4000).bits);
  }
  {
    Machine machine;
    machine.board.faultPin(machine.part("Z19"), 14, PinFault::STUCK_HIGH);
    TEST_ASSERT_EQUAL_HEX8(0x08, quickPasses(machine, 0x4000).bits);
  }
}

void test_an_open_address_pin_of_one_dram_is_found_in_its_bit() {
  // Pin 5 is A0. Open, the chip sees 1: every cell with A0 = 0 in its row or
  // its column lands on a neighbour. The data is right wherever it is written
  // and read alone, so the quick passes see nothing; the passes that tell
  // addresses apart do.
  Machine machine;
  machine.board.faultPin(machine.part("Z19"), 5, PinFault::OPEN);
  const Errors quick = runPasses(machine, 0x4000, 32, 0, 3);
  TEST_ASSERT_EQUAL_HEX8(0x00, quick.bits);
  const uint8_t last = (uint8_t)(RamTests::PASS_COUNT - 1);
  const Errors all = runPasses(machine, 0x4000, 32, 4, last);
  TEST_ASSERT_EQUAL_HEX8(0x08, all.bits);
}

void test_a_dead_address_multiplexer_output_is_found_in_every_bit() {
  // Z35 and Z51 put row and column on the seven address pins of all eight
  // chips. One output stuck: every chip confuses the same cells, and no bit
  // is spared - which is how this is told from a bad chip.
  Machine machine;
  machine.board.faultPin(machine.part("Z35"), 4, PinFault::STUCK_LOW);
  const uint8_t last = (uint8_t)(RamTests::PASS_COUNT - 1);
  const Errors errors = runPasses(machine, 0x4000, 32, 4, last);
  TEST_ASSERT_EQUAL_HEX8(0xFF, errors.bits);
}

// ---------------------------------------------------------------------------
// Decoding and the bus
// ---------------------------------------------------------------------------

void test_with_the_address_decoder_dead_nothing_answers() {
  // Z21 selects ROM, RAM, keyboard and video RAM. Without it every read is
  // the echo of the last byte written, and the firmware's logic says so in
  // its own terms: no DRAM, no ROM, and no verdict on the video RAM.
  Machine machine;
  machine.board.removePart(machine.part("Z21"));
  BoardIo io(machine.bus);
  TEST_ASSERT_EQUAL_UINT16(0, Detection::dramSize(io).sizeKB);
  TEST_ASSERT_TRUE(Detection::lowerCaseMod(io).verdict == Detection::LowerCase::INCONCLUSIVE);
  BusCanary::Known known = {false, 0};
  TEST_ASSERT_TRUE(BusCanary::check(io, known) == BusCanary::Verdict::NO_ROM);
  TEST_ASSERT_FALSE(known.valid);
}

void test_detection_tells_a_bad_chip_from_a_machine_that_is_off() {
  // Both end the scan at its first block. What came back says which it was.
  {
    Machine machine;
    machine.board.faultPin(machine.part("Z19"), 14, PinFault::STUCK_LOW);
    BoardIo io(machine.bus);
    const Detection::DramSize size = Detection::dramSize(io);
    TEST_ASSERT_EQUAL_UINT16(0, size.sizeKB);
    TEST_ASSERT_EQUAL_HEX8(0x08, Detection::dramFaultyBits(size));
  }
  {
    Machine machine;
    machine.board.stickNet(machine.bus.netOfData(0), L0);
    BoardIo io(machine.bus);
    TEST_ASSERT_EQUAL_HEX8(0x01, Detection::dramFaultyBits(Detection::dramSize(io)));
  }
  {
    Machine machine;
    machine.board.removePart(machine.part("Z21"));  // nothing is selected any more
    BoardIo io(machine.bus);
    const Detection::DramSize size = Detection::dramSize(io);
    TEST_ASSERT_EQUAL_UINT16(0, size.sizeKB);
    TEST_ASSERT_EQUAL_HEX8(0x00, Detection::dramFaultyBits(size));
  }
  {
    // A bad chip in the Expansion Interface: 16K is found, and the block
    // that ended the scan is memory with a fault, not the end of memory.
    BoardSim::ModelIMachine machine(BoardSim::Revision::G, true, true);
    machine.board.removePart(machine.eiPart("Z13"));
    BoardIo io(machine.bus);
    const Detection::DramSize size = Detection::dramSize(io);
    TEST_ASSERT_EQUAL_UINT16(16, size.sizeKB);
    TEST_ASSERT_EQUAL_HEX16(0x8000, size.endAddress);
    TEST_ASSERT_EQUAL_HEX8(0x08, Detection::dramFaultyBits(size));
  }
}

void test_a_rom_out_of_its_socket_is_no_rom_or_a_change() {
  // The first ROM gone: its buffers pass on FF for every byte.
  Machine machine;
  BoardIo io(machine.bus);
  BusCanary::Known fresh = {false, 0};
  BusCanary::Known known = {false, 0};
  TEST_ASSERT_TRUE(BusCanary::check(io, known) == BusCanary::Verdict::SAME);
  machine.board.removePart(machine.part("Z33"));
  TEST_ASSERT_TRUE(BusCanary::check(io, fresh) == BusCanary::Verdict::NO_ROM);
  TEST_ASSERT_TRUE(BusCanary::check(io, known) == BusCanary::Verdict::CHANGED);
}

void test_a_data_line_that_goes_bad_between_takeovers_is_a_change() {
  Machine machine;
  BoardIo io(machine.bus);
  BusCanary::Known known = {false, 0};
  TEST_ASSERT_TRUE(BusCanary::check(io, known) == BusCanary::Verdict::SAME);
  machine.board.stickNet(machine.bus.netOfData(3), L0);
  TEST_ASSERT_TRUE(BusCanary::check(io, known) == BusCanary::Verdict::CHANGED);
}

void test_a_stuck_address_line_is_a_change_and_ram_errors_in_every_bit() {
  // A0 shorted to ground at the connector: odd addresses read the even ones.
  Machine machine;
  BoardIo io(machine.bus);
  BusCanary::Known known = {false, 0};
  TEST_ASSERT_TRUE(BusCanary::check(io, known) == BusCanary::Verdict::SAME);
  machine.board.stickNet(machine.bus.netOfAddress(0), L0);
  TEST_ASSERT_TRUE(BusCanary::check(io, known) == BusCanary::Verdict::CHANGED);
  const uint8_t last = (uint8_t)(RamTests::PASS_COUNT - 1);
  TEST_ASSERT_EQUAL_HEX8(0xFF, runPasses(machine, 0x4000, 32, 4, last).bits);
}

void test_a_stuck_data_line_is_one_bit_in_dram_and_in_video_ram_alike() {
  // What tells a bus line from a chip: the same bit fails in both memories.
  Machine machine;
  machine.board.stickNet(machine.bus.netOfData(3), L0);
  TEST_ASSERT_EQUAL_HEX8(0x08, quickPasses(machine, 0x4000).bits);
  TEST_ASSERT_EQUAL_HEX8(0x08, quickPasses(machine, 0x3C00, VIDEO_BITS).bits);
}

void test_a_board_that_does_not_let_go_fights_the_harness() {
  // Z52 pin 4 is the inverted TEST* that switches the Z80's buffers off the
  // bus. Stuck low, they stay on while the harness drives the same lines.
  // The model counts the fight; which side wins on a real board is not
  // something it knows.
  Machine machine(false);
  machine.board.faultPin(machine.part("Z52"), 4, PinFault::STUCK_LOW);
  machine.board.resetContentions();
  machine.bus.takeBus();
  machine.bus.readMemory(0x0000);
  TEST_ASSERT_TRUE(machine.board.contentions() > 0);
}

void test_faults_come_off_again() {
  Machine machine;
  machine.board.removePart(machine.part("Z19"));
  machine.board.stickNet(machine.bus.netOfData(0), L0);
  TEST_ASSERT_TRUE(bitCount(quickPasses(machine, 0x4000).bits) == 2);
  machine.board.clearFaults();
  TEST_ASSERT_EQUAL_UINT32(0, quickPasses(machine, 0x4000).total);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_whole_ram_suite_passes_on_a_healthy_board);
  RUN_TEST(test_the_video_ram_suite_passes_with_bit_6_left_out);
  RUN_TEST(test_detection_finds_16k_and_a_stock_video_ram);
  RUN_TEST(test_the_takeover_check_reads_the_same_rom_every_time);
  RUN_TEST(test_each_dram_chip_the_firmware_names_is_the_chip_on_that_bit);
  RUN_TEST(test_each_video_ram_chip_the_firmware_names_is_the_chip_on_that_bit);
  RUN_TEST(test_a_dram_output_stuck_shows_in_its_bit_alone);
  RUN_TEST(test_an_open_address_pin_of_one_dram_is_found_in_its_bit);
  RUN_TEST(test_a_dead_address_multiplexer_output_is_found_in_every_bit);
  RUN_TEST(test_with_the_address_decoder_dead_nothing_answers);
  RUN_TEST(test_detection_tells_a_bad_chip_from_a_machine_that_is_off);
  RUN_TEST(test_a_rom_out_of_its_socket_is_no_rom_or_a_change);
  RUN_TEST(test_a_data_line_that_goes_bad_between_takeovers_is_a_change);
  RUN_TEST(test_a_stuck_address_line_is_a_change_and_ram_errors_in_every_bit);
  RUN_TEST(test_a_stuck_data_line_is_one_bit_in_dram_and_in_video_ram_alike);
  RUN_TEST(test_a_board_that_does_not_let_go_fights_the_harness);
  RUN_TEST(test_faults_come_off_again);
  return UNITY_END();
}
