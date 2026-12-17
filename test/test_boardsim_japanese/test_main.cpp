// The Japanese main board (TEC 20 and 50) as the board model has it, from
// its schematic netlist (jap20.net of RetroStack's hardware reference), with
// the ALPS keyboard on the Tandy-to-TEC adapter. Each test states what the
// reference documents for the board (docs/schematics-japanese-model-1.md,
// the netlist), or what the firmware's own rules for a Japanese board rest
// on, and the model has to show it of its own accord.
#include <stdint.h>
#include <unity.h>

#include "BusLineCheck.h"
#include "PartLookup.h"
#include "ProbeEvidence.h"
#include "RevisionHints.h"
#include "boardsim/ProbeRun.h"

using BoardSim::BusLine;
using BoardSim::L0;
using BoardSim::L1;
using BoardSim::LZ;
using PartLookup::checkedNet;
using PartLookup::checkedPart;

void setUp() {}
void tearDown() {}

namespace {

struct Machine : BoardSim::ModelIMachine {
  explicit Machine(bool takeBus = true)
      : BoardSim::ModelIMachine(BoardSim::Revision::JAP20, takeBus) {}

  // The 4.7k pack on D0-D7 (RP1) taken off, so that what drives a line can
  // be told from what only holds it.
  void withoutPack() {
    const int pack = checkedPart(*this, "RP1");
    for (uint8_t pin = 2; pin <= 9; pin++) {
      board.openPull(pack, pin);
    }
  }

  uint16_t net(const char* name) {
    return checkedNet(board, BoardSim::mainBoardOf(revision), name);
  }

  // Nothing drives a net of the connector or of the video RAM's data both
  // ways once the board has come to rest.
  void assertRests() {
    for (uint8_t pin = 1; pin <= 40; pin++) {
      TEST_ASSERT_FALSE(board.contends(board.connectorNet(main, "J4", pin)));
    }
    const char* const videoData[8] = {"VD0", "VD1", "VD2", "VD3", "VD4", "VD5", "VD6", "VD7"};
    for (uint8_t bit = 0; bit < 8; bit++) {
      TEST_ASSERT_FALSE_MESSAGE(board.contends(net(videoData[bit])), videoData[bit]);
    }
  }
};

// Each of the `lines` lowest address lines tells cells apart.
void assertNoRepeat(BoardSim::SimBus& bus, uint16_t base, uint8_t lines) {
  bus.writeMemory(base, 0xF0);
  for (uint8_t line = 0; line < lines; line++) {
    bus.writeMemory((uint16_t)(base | (1 << line)), (uint8_t)(0x10 + line));
  }
  TEST_ASSERT_EQUAL_HEX8(0xF0, bus.readMemory(base));
  for (uint8_t line = 0; line < lines; line++) {
    TEST_ASSERT_EQUAL_HEX8((uint8_t)(0x10 + line), bus.readMemory((uint16_t)(base | (1 << line))));
  }
}

// As the bus check holds the bus: TEST* alone asserted, nothing else driven.
void testAlone(BoardSim::SimBus& bus) {
  bus.end();
  bus.writeLine(BusLine::TEST, false);
  bus.configLine(BusLine::TEST, true);
}

// The data lines that follow when each is driven LOW alone, as the bus
// check's MegaPins::dataGivesWay() drives them (BusChecks.h): the latch LOW,
// then the one pin an output, read, let go.
uint8_t dataGivingWay(BoardSim::SimBus& bus) {
  uint8_t gaveWay = 0;
  for (uint8_t line = 0; line < 8; line++) {
    const uint8_t mask = (uint8_t)(1 << line);
    bus.writeDataBus(0x00);
    bus.configDataPins(mask);
    gaveWay = (uint8_t)(gaveWay | ((bus.readDataBus() & mask) == 0 ? mask : 0));
    bus.configDataPins(0x00);
  }
  return gaveWay;
}

}  // namespace

void test_the_board_comes_up_at_rest() {
  Machine machine;
  TEST_ASSERT_FALSE(machine.board.unstable());
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
  machine.assertRests();
}

void test_video_ram_stores_all_eight_bits() {
  // "its video RAM is eight bits wide, so a code written to 3C00-3FFF reads
  // back unchanged": two 2114s of four bits, through a 74LS245 (Z12).
  Machine machine;
  for (uint8_t bit = 0; bit < 8; bit++) {
    machine.bus.writeMemory(0x3C00, (uint8_t)(1 << bit));
    TEST_ASSERT_EQUAL_HEX8((uint8_t)(1 << bit), machine.bus.readMemory(0x3C00));
    machine.bus.writeMemory(0x3C00, (uint8_t)~(1 << bit));
    TEST_ASSERT_EQUAL_HEX8((uint8_t)~(1 << bit), machine.bus.readMemory(0x3C00));
  }
  machine.assertRests();
  // Bit 6 is memory: the quick probe asked as on a US board, which looks for
  // the bit made from bits 5 and 7, fails here; asked as for a Japanese
  // board, all eight bits pass.
  BoardSim::ProbeBus bus(machine.bus);
  Probes::Findings asUs;
  asUs.clear();
  Probes::probeVideoRam(bus, false, asUs);
  TEST_ASSERT_TRUE(asUs.failed.has(Probes::id(Probes::VIDEO_BIT, 6)));
  Probes::Findings asJapanese;
  asJapanese.clear();
  Probes::probeVideoRam(bus, true, asJapanese);
  TEST_ASSERT_EQUAL_UINT(8, asJapanese.ran.count());
  TEST_ASSERT_EQUAL_UINT(0, asJapanese.failed.count());
}

void test_video_ram_is_one_kilobyte_with_no_repeat_inside() {
  Machine machine;
  assertNoRepeat(machine.bus, 0x3C00, 10);
}

void test_a_video_ram_write_turns_the_chips_round_and_leaves_nothing_driven_both_ways() {
  // A session without a write to video RAM fights nowhere. A write does, for
  // a moment: the write strobe reaches Z12's enable (Z51) and its direction
  // (Z40) through a gate each - the model takes one before the other, so Z12
  // drives the data lines for a step - and the 2114s drive their pins until
  // the strobe reaches them. The model has no delays; the parts race alike.
  // Nothing stays so.
  Machine machine;
  machine.board.resetContentions();
  machine.bus.readMemory(0x0000);
  machine.bus.writeMemory(0x4000, 0x99);
  machine.bus.readMemory(0x4000);
  machine.bus.readMemory(0x3C00);
  machine.bus.writeIO(0xFF, 0x04);
  machine.bus.refreshNextRow();
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
  machine.bus.writeMemory(0x3C00, 0x00);
  machine.assertRests();
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readMemory(0x3C00));
}

void test_the_video_ram_transceiver_is_off_unless_video_ram_is_read_or_written() {
  // Z12's enable is RD* or WR* at 3C00-3FFF (Z51, Z29). Were it on, the
  // 2114s - always selected - would drive the bus at every address.
  Machine machine;
  machine.withoutPack();
  machine.bus.writeMemory(0x3C00, 0x00);
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.drivenBits(0x3400));
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.drivenBits(0x8000));
  TEST_ASSERT_EQUAL_HEX8(0xFF, machine.drivenBits(0x3C00));
  TEST_ASSERT_EQUAL_HEX8(machine.romAt(0x0000), machine.bus.readMemory(0x0000));
}

void test_the_roms_have_a_select_each() {
  // An 8K ROM (Z42) at 0000-1FFF and a 4K ROM (Z43) at 2000-2FFF.
  Machine machine;
  const uint16_t addresses[] = {0x0000, 0x0FFF, 0x1000, 0x1FFF, 0x2000, 0x2FFF};
  for (size_t a = 0; a < sizeof(addresses) / sizeof(addresses[0]); a++) {
    TEST_ASSERT_EQUAL_HEX8(machine.romAt(addresses[a]), machine.bus.readMemory(addresses[a]));
  }
  TEST_ASSERT_TRUE(machine.romAt(0x0000) != machine.romAt(0x2000));
  machine.withoutPack();
  // JP1 gives block 1000 to the first ROM: open, it is not selected there.
  const int jp1 = checkedPart(machine, "JP1");
  TEST_ASSERT_TRUE(machine.board.linkClosed(jp1, 1));
  machine.board.setLink(jp1, 1, false);
  TEST_ASSERT_EQUAL_HEX8(0xFF, machine.drivenBits(0x0000));
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.drivenBits(0x1000));
  machine.board.setLink(jp1, 1, true);
  // The second socket empty: its place reads the pull-ups behind the
  // buffers, which still drive.
  machine.board.removePart(checkedPart(machine, "Z43"));
  TEST_ASSERT_EQUAL_HEX8(0xFF, machine.bus.readMemory(0x2000));
  TEST_ASSERT_EQUAL_HEX8(machine.romAt(0x1000), machine.bus.readMemory(0x1000));
}

void test_rom_socket_d_answers_at_3000_and_nothing_from_3400_to_37df() {
  // Probes.h asks GAP_3400 on a Japanese board: socket D is 3000-33FF, read
  // through the board's buffers (JP3), and nothing answers above it.
  Machine machine;
  machine.withoutPack();
  TEST_ASSERT_EQUAL_HEX8(0xFF, machine.drivenBits(0x3000));
  TEST_ASSERT_EQUAL_HEX8(0xFF, machine.drivenBits(0x33FF));
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.drivenBits(0x3400));
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.drivenBits(0x37DF));
  BoardSim::ProbeBus bus(machine.bus);
  Probes::Findings findings;
  findings.clear();
  Probes::probeDecoding(bus, findings, true);
  TEST_ASSERT_FALSE(findings.failed.has(Probes::id(Probes::ROM_DRIVEN)));
  TEST_ASSERT_TRUE(findings.ran.has(Probes::id(Probes::GAP_3400)));
  TEST_ASSERT_FALSE(findings.failed.has(Probes::id(Probes::GAP_3400)));
  // Asked as on a US board, the gap from 3000 fails: socket D is there.
  findings.clear();
  Probes::probeDecoding(bus, findings, false);
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::GAP_3000)));
  // Without JP3 the board's buffers stay off at 3000 as well.
  machine.board.setLink(checkedPart(machine, "JP3"), 1, false);
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.drivenBits(0x3000));
}

void test_with_the_pack_every_line_reads_as_driven() {
  // Why the ledger keeps neither ROM_DRIVEN nor GAP_3400 on a Japanese board
  // (ProbeEvidence.h): the pack holds a line that nothing drives where the
  // Mega's pull-ups would let it follow them.
  Machine machine;
  TEST_ASSERT_EQUAL_HEX8(0xFF, machine.drivenBits(0x3400));
  TEST_ASSERT_EQUAL_HEX8(0xFF, machine.drivenBits(0x37DF));
  TEST_ASSERT_EQUAL_HEX8(0xFF, machine.drivenBits(0x8000));
}

void test_under_test_the_pack_holds_the_data_lines_and_gives_way() {
  // RP1 on J4's D0-D7, and nothing else driving them while TEST* is held:
  // the bus check (BusLineCheck.h) finds all eight held high; driven LOW
  // alone, each gives way - the pattern RevisionHints.h forgives on a board
  // set to TEC.
  Machine machine(false);
  testAlone(machine.bus);
  for (uint8_t bit = 0; bit < 16; bit++) {
    TEST_ASSERT_EQUAL(LZ, machine.board.level(machine.bus.netOfAddress(bit)));
  }
  const BusLine released[] = {BusLine::RAS, BusLine::CAS, BusLine::MUX, BusLine::RD,
                              BusLine::WR,  BusLine::IN,  BusLine::OUT};
  for (size_t i = 0; i < sizeof(released) / sizeof(released[0]); i++) {
    TEST_ASSERT_EQUAL(LZ, machine.board.level(machine.bus.netOfLine(released[i])));
  }
  BoardSim::LinePins pins(machine.bus);
  const BusLineCheck::StuckLines data = BusLineCheck::dataBus(pins);
  TEST_ASSERT_EQUAL_HEX16(0x00FF, data.stuckHigh);
  for (uint8_t line = 0; line < 8; line++) {
    TEST_ASSERT_EQUAL(L1, machine.board.level(machine.bus.netOfData(line)));
  }
  machine.board.resetContentions();
  const uint8_t gaveWay = dataGivingWay(machine.bus);
  TEST_ASSERT_EQUAL_HEX8(0xFF, gaveWay);
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());  // a resistor, no output
  TEST_ASSERT_TRUE(RevisionHints::showsPullUpPack(data.stuckHigh, gaveWay));
  uint16_t counted = data.stuckHigh;
  TEST_ASSERT_TRUE(RevisionHints::forgivePullUpPack(BoardRevision::REV_TEC_20, counted, gaveWay));
  TEST_ASSERT_EQUAL_HEX16(0, counted);
  // Without the pack the lines float.
  machine.withoutPack();
  for (uint8_t line = 0; line < 8; line++) {
    TEST_ASSERT_EQUAL(LZ, machine.board.level(machine.bus.netOfData(line)));
  }
}

void test_a_data_line_shorted_to_five_volts_does_not_give_way() {
  // The pack forgives only what gives way: a line the rail holds stays a
  // stuck line on a board set to TEC.
  Machine machine(false);
  machine.board.stickNet(machine.bus.netOfData(3), L1);
  testAlone(machine.bus);
  const uint8_t gaveWay = dataGivingWay(machine.bus);
  TEST_ASSERT_EQUAL_HEX8(0xF7, gaveWay);
  uint16_t counted = 0x00FF;
  RevisionHints::forgivePullUpPack(BoardRevision::REV_TEC_20, counted, gaveWay);
  TEST_ASSERT_EQUAL_HEX16(0x0008, counted);
}

void test_sixteen_kilobytes_of_dram_with_no_repeat_inside() {
  Machine machine;
  assertNoRepeat(machine.bus, 0x4000, 14);
  machine.assertRests();
}

void test_the_keyboard_answers_through_the_adapter() {
  // The ALPS keyboard on the adapter's Tandy side, its TEC side on CN1: the
  // rows are read from the bus the ROMs share, at 3800-3BFF.
  Machine machine;
  machine.bus.writeDataBus(0xFF);
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readMemory(0x3800));
  machine.press("A");
  TEST_ASSERT_EQUAL_HEX8(0x02, machine.bus.readMemory(0x3801));
  TEST_ASSERT_EQUAL_HEX8(0x02, machine.bus.readMemory(0x3B01));
  machine.press("A", false);
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readMemory(0x3801));
}

void test_port_ff_reads_7f_in_64_columns_and_3f_in_32() {
  // "Functionally identical to Rev G": the latch's inputs are rotated, its
  // outputs with them.
  Machine machine;
  machine.bus.writeIO(0xFF, 0x00);
  machine.bus.writeDataBus(0xFF);
  TEST_ASSERT_EQUAL_HEX8(0x7F, machine.bus.readIO(0xFF));
  machine.bus.writeIO(0xFF, 0x08);
  machine.bus.writeDataBus(0xFF);
  TEST_ASSERT_EQUAL_HEX8(0x3F, machine.bus.readIO(0xFF));
}

void test_pin_39_is_ground() {
  // docs/constraints.md section 21: ground on a Rev G and on the Japanese
  // boards, +5 V before Rev G.
  Machine machine(false);
  TEST_ASSERT_EQUAL(L0, machine.board.level(machine.board.connectorNet(machine.main, "J4", 39)));
}

void test_a_healthy_board_fails_only_what_the_pack_makes_and_the_ledger_keeps_none_of_it() {
  // Every probe, asked as the firmware asks a board set to TEC 20: the bus
  // check finds D0-D7 held high, and the gap at 3400 reads as driven. Those
  // and the ROM's place are what keepForBoard() leaves out on a Japanese
  // board (C23's rules); everything else passes.
  Machine machine;
  Probes::Findings findings = BoardSim::runProbes(machine);
  TEST_ASSERT_FALSE(machine.board.unstable());
  Probes::Set expected;
  expected.clear();
  for (uint8_t line = 0; line < 8; line++) {
    expected.add(Probes::id(Probes::DATA_NOT_HIGH, line));
  }
  expected.add(Probes::id(Probes::GAP_3400));
  TEST_ASSERT_EQUAL_UINT(expected.count(), findings.failed.count());
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    TEST_ASSERT_EQUAL(expected.has(probe), findings.failed.has(probe));
  }
  TEST_ASSERT_TRUE(findings.ran.has(Probes::id(Probes::ROM_DRIVEN)));
  TEST_ASSERT_FALSE(findings.ran.has(Probes::id(Probes::GAP_3000)));
  TEST_ASSERT_TRUE(findings.ran.has(Probes::id(Probes::VIDEO_BIT, 6)));

  Probes::Findings us = findings;
  ProbeEvidence::keepForBoard(BoardRevision::REV_G, false, us);
  TEST_ASSERT_EQUAL_UINT(expected.count(), us.failed.count());

  ProbeEvidence::keepForBoard(BoardRevision::REV_TEC_20, false, findings);
  TEST_ASSERT_EQUAL_UINT(0, findings.failed.count());
  TEST_ASSERT_FALSE(findings.ran.has(Probes::id(Probes::ROM_DRIVEN)));
  TEST_ASSERT_FALSE(findings.ran.has(Probes::id(Probes::GAP_3400)));
  TEST_ASSERT_FALSE(findings.ran.has(Probes::id(Probes::DATA_NOT_HIGH, 0)));
  TEST_ASSERT_TRUE(findings.ran.has(Probes::id(Probes::VIDEO_BIT, 6)));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_board_comes_up_at_rest);
  RUN_TEST(test_video_ram_stores_all_eight_bits);
  RUN_TEST(test_video_ram_is_one_kilobyte_with_no_repeat_inside);
  RUN_TEST(test_a_video_ram_write_turns_the_chips_round_and_leaves_nothing_driven_both_ways);
  RUN_TEST(test_the_video_ram_transceiver_is_off_unless_video_ram_is_read_or_written);
  RUN_TEST(test_the_roms_have_a_select_each);
  RUN_TEST(test_rom_socket_d_answers_at_3000_and_nothing_from_3400_to_37df);
  RUN_TEST(test_with_the_pack_every_line_reads_as_driven);
  RUN_TEST(test_under_test_the_pack_holds_the_data_lines_and_gives_way);
  RUN_TEST(test_a_data_line_shorted_to_five_volts_does_not_give_way);
  RUN_TEST(test_sixteen_kilobytes_of_dram_with_no_repeat_inside);
  RUN_TEST(test_the_keyboard_answers_through_the_adapter);
  RUN_TEST(test_port_ff_reads_7f_in_64_columns_and_3f_in_32);
  RUN_TEST(test_pin_39_is_ground);
  RUN_TEST(test_a_healthy_board_fails_only_what_the_pack_makes_and_the_ledger_keeps_none_of_it);
  return UNITY_END();
}
