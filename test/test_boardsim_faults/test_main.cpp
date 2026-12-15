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
#include "PartLookup.h"
#include "RamIcNames.h"
#include "RamTests.h"
#include "boardsim/FaultCheck.h"
#include "boardsim/FaultList.h"
#include "boardsim/ModelIMachine.h"
#include "boardsim/ProbeRun.h"

using BoardSim::L0;
using BoardSim::PinFault;
using BoardSim::SimBus;
using PartLookup::checkedEiPart;
using PartLookup::checkedPart;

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
ChipName chipOf(const RamIcNames::RamBankInfo* bank, uint8_t bit) {
  RamIcNames::RamBankInfo info;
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
  const RamIcNames::RamBankInfo* mainBoard =
      RamIcNames::bankAt(RamIcNames::dram(BoardFamily::US, true), 0);
  for (uint8_t bit = 0; bit < 8; bit++) {
    const ChipName chip = chipOf(mainBoard, bit);
    Machine machine;
    machine.board.removePart(checkedPart(machine, chip.text));
    const Errors errors = quickPasses(machine, 0x4000);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(1 << bit, errors.bits, chip.text);
  }
}

void test_each_video_ram_chip_the_firmware_names_is_the_chip_on_that_bit() {
  for (uint8_t bit = 0; bit < 8; bit++) {
    const ChipName chip = chipOf(RamIcNames::bankAt(RamIcNames::vram(BoardFamily::US), 0), bit);
    if (strcmp(chip.text, "LC") == 0) {
      TEST_ASSERT_EQUAL_UINT8(6, bit);
      continue;
    }
    Machine machine;
    machine.board.removePart(checkedPart(machine, chip.text));
    const Errors errors = quickPasses(machine, 0x3C00, VIDEO_BITS);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(1 << bit, errors.bits, chip.text);
  }
}

void test_a_dram_output_stuck_shows_in_its_bit_alone() {
  // Pin 14 of a 4116 is its data output.
  {
    Machine machine;
    machine.board.faultPin(checkedPart(machine, "Z19"), 14, PinFault::STUCK_LOW);
    TEST_ASSERT_EQUAL_HEX8(0x08, quickPasses(machine, 0x4000).bits);
  }
  {
    Machine machine;
    machine.board.faultPin(checkedPart(machine, "Z19"), 14, PinFault::STUCK_HIGH);
    TEST_ASSERT_EQUAL_HEX8(0x08, quickPasses(machine, 0x4000).bits);
  }
}

void test_an_open_address_pin_of_one_dram_is_found_in_its_bit() {
  // Pin 5 is A0. Open, the chip sees 1: every cell with A0 = 0 in its row or
  // its column lands on a neighbour. The data is right wherever it is written
  // and read alone, so the quick passes see nothing; the passes that tell
  // addresses apart do.
  Machine machine;
  machine.board.faultPin(checkedPart(machine, "Z19"), 5, PinFault::OPEN);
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
  machine.board.faultPin(checkedPart(machine, "Z35"), 4, PinFault::STUCK_LOW);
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
  machine.board.removePart(checkedPart(machine, "Z21"));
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
    machine.board.faultPin(checkedPart(machine, "Z19"), 14, PinFault::STUCK_LOW);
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
    machine.board.removePart(checkedPart(machine, "Z21"));  // nothing is selected any more
    BoardIo io(machine.bus);
    const Detection::DramSize size = Detection::dramSize(io);
    TEST_ASSERT_EQUAL_UINT16(0, size.sizeKB);
    TEST_ASSERT_EQUAL_HEX8(0x00, Detection::dramFaultyBits(size));
  }
  {
    // A bad chip in the Expansion Interface: 16K is found, and the block
    // that ended the scan is memory with a fault, not the end of memory.
    BoardSim::ModelIMachine machine(BoardSim::Revision::G, true, true);
    machine.board.removePart(checkedEiPart(machine, "Z13"));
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
  machine.board.removePart(checkedPart(machine, "Z33"));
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
  machine.board.faultPin(checkedPart(machine, "Z52"), 4, PinFault::STUCK_LOW);
  machine.board.resetContentions();
  machine.bus.takeBus();
  machine.bus.readMemory(0x0000);
  TEST_ASSERT_TRUE(machine.board.contentions() > 0);
}

void test_faults_come_off_again() {
  Machine machine;
  machine.board.removePart(checkedPart(machine, "Z19"));
  machine.board.stickNet(machine.bus.netOfData(0), L0);
  TEST_ASSERT_TRUE(bitCount(quickPasses(machine, 0x4000).bits) == 2);
  machine.board.clearFaults();
  TEST_ASSERT_EQUAL_UINT32(0, quickPasses(machine, 0x4000).total);
}

// ---------------------------------------------------------------------------
// Faults of inputs
// ---------------------------------------------------------------------------

namespace {

// The bus check on a machine with one fault.
Probes::Findings busCheckWith(const BoardSim::Fault& fault) {
  Machine machine(false);
  BoardSim::apply(machine, fault);
  Probes::Findings findings;
  findings.clear();
  BoardSim::probeBusLines(machine.bus, findings, Target::busCheckPlan(Target::Kind::MODEL_I),
                          false);
  return findings;
}

}  // namespace

// Z13's data input is on D7. Shorted inside the chip, it holds the line for
// every part on it, and the bus check sees D7 held low. Held the old way -
// what its own gate sees - the line is free.
void test_an_input_shorted_inside_its_chip_holds_its_whole_line() {
  Machine machine(false);
  const int chip = checkedPart(machine, "Z13");
  TEST_ASSERT_EQUAL_UINT16(machine.bus.netOfData(7), machine.board.pinNet(chip, 2));
  const uint8_t d7Low = Probes::id(Probes::DATA_NOT_LOW, 7);
  const BoardSim::Fault holds = {BoardSim::FaultKind::INPUT_HOLDS_LOW, chip, 2, false};
  TEST_ASSERT_TRUE(busCheckWith(holds).failed.has(d7Low));
  const BoardSim::Fault seen = {BoardSim::FaultKind::PIN_LOW, chip, 2, false};
  const Probes::Findings ownGate = busCheckWith(seen);
  TEST_ASSERT_TRUE(ownGate.ran.has(d7Low));
  TEST_ASSERT_FALSE(ownGate.failed.has(d7Low));
}

// Every input that is not on a rail is listed shorted both ways, and no
// pin the part drives; every input of a CMOS part is listed open as well,
// and no input of any other part.
void test_each_input_is_listed_shorted_both_ways_and_a_cmos_one_open() {
  Machine machine(false);
  const BoardSim::Board& board = machine.board;
  size_t inputsOffRails = 0;
  size_t cmosInputs = 0;
  for (int part = 0; part < (int)board.partCount(); part++) {
    if (!board.partDef(part).simulated) {
      continue;
    }
    const std::vector<BoardSim::Board::PartPin> pins = board.pinsOf(part);
    for (size_t i = 0; i < pins.size(); i++) {
      const bool onRail =
          (board.netFlags(pins[i].net) & (BoardSim::NET_LOW | BoardSim::NET_HIGH)) != 0;
      inputsOffRails += !pins[i].output && !onRail ? 1 : 0;
      cmosInputs += !pins[i].output && BoardSim::isCmos(board.partDef(part).value) ? 1 : 0;
    }
  }
  size_t holds = 0;
  size_t floats = 0;
  const std::vector<BoardSim::Fault> faults = BoardSim::allFaults(machine);
  for (size_t i = 0; i < faults.size(); i++) {
    const BoardSim::Fault& fault = faults[i];
    if (fault.kind == BoardSim::FaultKind::INPUT_HOLDS_LOW ||
        fault.kind == BoardSim::FaultKind::INPUT_HOLDS_HIGH) {
      holds++;
      const uint16_t net = board.pinNet(fault.part, fault.which);
      TEST_ASSERT_EQUAL_UINT8(0, board.netFlags(net) & (BoardSim::NET_LOW | BoardSim::NET_HIGH));
    } else if (fault.kind == BoardSim::FaultKind::INPUT_FLOATS) {
      floats++;
      TEST_ASSERT_TRUE(BoardSim::isCmos(board.partDef(fault.part).value));
    }
  }
  TEST_ASSERT_EQUAL_UINT32(2 * inputsOffRails, holds);
  TEST_ASSERT_EQUAL_UINT32(cmosInputs, floats);
  TEST_ASSERT_TRUE(floats > 0);  // the 74C00 and 74C04s of the video
}

void test_cmos_parts_are_told_by_their_type() {
  TEST_ASSERT_TRUE(BoardSim::isCmos("74C04"));
  TEST_ASSERT_TRUE(BoardSim::isCmos("4049B"));
  TEST_ASSERT_TRUE(BoardSim::isCmos("4518"));
  TEST_ASSERT_FALSE(BoardSim::isCmos("74LS04"));
  TEST_ASSERT_FALSE(BoardSim::isCmos("4116"));
  TEST_ASSERT_FALSE(BoardSim::isCmos("MK4116"));
  TEST_ASSERT_FALSE(BoardSim::isCmos("40"));
}

// What a floating CMOS input reads, the model cannot say, and apply()
// leaves it unsimulated: with it, every probe finds what it finds on a
// healthy machine. (On this board the first such input is in the video
// chain, which no probe reaches, so the probes alone could not tell; that
// the interface's open inputs fail nothing is held by its tables' class 0,
// test_fault_dictionary.)
void test_an_open_cmos_input_changes_nothing_the_model_can_say() {
  Machine healthy(false);
  Machine open(false);
  const std::vector<BoardSim::Fault> faults = BoardSim::allFaults(open);
  size_t i = 0;
  while (i < faults.size() && faults[i].kind != BoardSim::FaultKind::INPUT_FLOATS) {
    i++;
  }
  TEST_ASSERT_TRUE(i < faults.size());
  BoardSim::apply(open, faults[i]);
  const Probes::Findings before = BoardSim::allProbes(healthy);
  const Probes::Findings after = BoardSim::allProbes(open);
  TEST_ASSERT_TRUE(before.ran == after.ran);
  TEST_ASSERT_TRUE(before.failed == after.failed);
}

// TEST* has its pull-up on the main board, and the harness reads the line
// at rest without one of its own there. With the resistor open the line
// floats, which the model reads as low: the bus check stops there.
void test_an_open_pull_up_is_seen_where_the_harness_reads_its_line() {
  Machine machine(false);
  const uint16_t test = machine.board.connectorNet(machine.main, "J4", 23);  // TEST*
  int resistor = -1;
  uint8_t pin = 0;
  for (int part = 0; part < (int)machine.board.partCount(); part++) {
    const std::vector<BoardSim::Board::PartPull> pulls = machine.board.pullsOf(part);
    for (size_t i = 0; i < pulls.size(); i++) {
      if (pulls[i].net == test && pulls[i].up) {
        resistor = part;
        pin = pulls[i].pin;
      }
    }
  }
  TEST_ASSERT_TRUE(resistor >= 0);
  const uint8_t atRest = Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_LOW);
  const BoardSim::Fault none = {BoardSim::FaultKind::NONE, -1, 0, false};
  TEST_ASSERT_FALSE(busCheckWith(none).failed.has(atRest));
  const BoardSim::Fault open = {BoardSim::FaultKind::PULL_OPEN, resistor, pin, false};
  TEST_ASSERT_TRUE(busCheckWith(open).failed.has(atRest));
}

// Every pulled line a part of the model is on has the resistor that pulls
// it in the model, so that it can be opened.
void test_every_pull_on_a_line_of_the_logic_is_a_resistor_of_the_board() {
  Machine machine(false);
  const BoardSim::Board& board = machine.board;
  std::vector<uint16_t> owned;
  for (int part = 0; part < (int)board.partCount(); part++) {
    const std::vector<BoardSim::Board::PartPull> pulls = board.pullsOf(part);
    for (size_t i = 0; i < pulls.size(); i++) {
      owned.push_back(pulls[i].net);
    }
  }
  size_t pulled = 0;
  for (int part = 0; part < (int)board.partCount(); part++) {
    const std::vector<BoardSim::Board::PartPin> pins = board.pinsOf(part);
    for (size_t i = 0; i < pins.size(); i++) {
      if (board.netFlags(pins[i].net) & (BoardSim::NET_PULL_UP | BoardSim::NET_PULL_DOWN)) {
        pulled++;
        bool found = false;
        for (size_t k = 0; k < owned.size(); k++) {
          found = found || owned[k] == pins[i].net;
        }
        TEST_ASSERT_TRUE_MESSAGE(found, board.partDef(part).ref);
      }
    }
  }
  TEST_ASSERT_TRUE(pulled > 20);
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
  RUN_TEST(test_an_input_shorted_inside_its_chip_holds_its_whole_line);
  RUN_TEST(test_each_input_is_listed_shorted_both_ways_and_a_cmos_one_open);
  RUN_TEST(test_cmos_parts_are_told_by_their_type);
  RUN_TEST(test_an_open_cmos_input_changes_nothing_the_model_can_say);
  RUN_TEST(test_an_open_pull_up_is_seen_where_the_harness_reads_its_line);
  RUN_TEST(test_every_pull_on_a_line_of_the_logic_is_a_resistor_of_the_board);
  return UNITY_END();
}
