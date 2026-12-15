// The harness's end of the cable on the simulated Rev G board: the Mega's
// pins as SimBus models them, and the library's bus cycles played on the
// board model.
//
// Two things are under test at once, and each checks the other: that the
// adapter does what the library does, and that the board built from the
// netlist answers those cycles as a Model I does.
#include <stdint.h>
#include <unity.h>

#include "ModelIo.h"
#include "PartLookup.h"
#include "RamTests.h"
#include "boardsim/ModelIMachine.h"

using BoardSim::BusLine;
using BoardSim::L0;
using BoardSim::L1;
using BoardSim::SimBus;
using PartLookup::checkedPart;

void setUp() {}
void tearDown() {}

namespace {

// The machine as it is after the library's begin(): the bus not yet taken.
struct Machine : BoardSim::RevGMachine {
  Machine() : BoardSim::RevGMachine(false) {}
};

}  // namespace

// ---------------------------------------------------------------------------
// Taking and releasing the bus
// ---------------------------------------------------------------------------

void test_after_begin_nothing_is_driven_and_the_shared_lines_rest_high() {
  // The board's pull-ups hold TEST*, INT* and WAIT* high; the harness drives
  // none of them, so another device that pulls one low fights nobody.
  Machine machine;
  TEST_ASSERT_FALSE(machine.bus.holdsBus());
  TEST_ASSERT_TRUE(machine.bus.readLine(BusLine::TEST));
  TEST_ASSERT_TRUE(machine.bus.readLine(BusLine::INT));
  TEST_ASSERT_TRUE(machine.bus.readLine(BusLine::WAIT));
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
  machine.board.stickNet(machine.bus.netOfLine(BusLine::TEST), L0);
  machine.board.stickNet(machine.bus.netOfLine(BusLine::INT), L0);
  machine.board.stickNet(machine.bus.netOfLine(BusLine::WAIT), L0);
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

void test_without_the_bus_a_cycle_does_nothing() {
  // The library refuses: readMemory() returns 0 and writes are dropped.
  Machine machine;
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readMemory(0x0000));
  machine.bus.writeMemory(0x4000, 0x5A);
  TEST_ASSERT_TRUE(machine.bus.takeBus());
  machine.bus.writeMemory(0x4000, 0xA5);
  machine.bus.releaseBus();
  machine.bus.writeMemory(0x4000, 0x11);
  TEST_ASSERT_TRUE(machine.bus.takeBus());
  TEST_ASSERT_EQUAL_HEX8(0xA5, machine.bus.readMemory(0x4000));
}

void test_taking_the_bus_pulls_test_low_and_drives_the_address_and_strobes() {
  Machine machine;
  TEST_ASSERT_TRUE(machine.bus.takeBus());
  TEST_ASSERT_TRUE(machine.bus.holdsBus());
  TEST_ASSERT_EQUAL(L0, machine.board.level(machine.bus.netOfLine(BusLine::TEST)));
  TEST_ASSERT_EQUAL(L1, machine.board.level(machine.bus.netOfLine(BusLine::RAS)));
  TEST_ASSERT_EQUAL(L1, machine.board.level(machine.bus.netOfLine(BusLine::CAS)));
  TEST_ASSERT_EQUAL(L0, machine.board.level(machine.bus.netOfLine(BusLine::MUX)));
  TEST_ASSERT_EQUAL(L1, machine.board.level(machine.bus.netOfLine(BusLine::RD)));
  TEST_ASSERT_EQUAL(L1, machine.board.level(machine.bus.netOfLine(BusLine::WR)));
  machine.bus.writeAddressBus(0xA55A);
  TEST_ASSERT_EQUAL_HEX16(0xA55A, machine.bus.readAddressBus());
  // The board has let go of every line the harness now drives.
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

void test_the_bus_is_refused_while_test_already_reads_low() {
  Machine machine;
  machine.board.stickNet(machine.bus.netOfLine(BusLine::TEST), L0);
  TEST_ASSERT_FALSE(machine.bus.takeBus());
  TEST_ASSERT_FALSE(machine.bus.holdsBus());
}

void test_the_bus_is_refused_when_test_does_not_go_low() {
  // Something drives TEST* high: the Z80 has not been asked for its bus. The
  // pin is let go again, and no cycle runs.
  Machine machine;
  machine.board.stickNet(machine.bus.netOfLine(BusLine::TEST), L1);
  TEST_ASSERT_FALSE(machine.bus.takeBus());
  TEST_ASSERT_FALSE(machine.bus.holdsBus());
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readMemory(0x0000));
  machine.board.stickNet(machine.bus.netOfLine(BusLine::TEST), BoardSim::LZ);
  TEST_ASSERT_TRUE(machine.bus.readLine(BusLine::TEST));
}

void test_releasing_the_bus_lets_go_of_everything() {
  Machine machine;
  TEST_ASSERT_TRUE(machine.bus.takeBus());
  machine.bus.writeMemory(0x4000, 0x00);
  machine.bus.releaseBus();
  TEST_ASSERT_FALSE(machine.bus.holdsBus());
  TEST_ASSERT_EQUAL(L1, machine.board.level(machine.bus.netOfLine(BusLine::TEST)));
  // With TEST* high the board drives its own bus again; the harness must not.
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
  // TEST* itself is let go, not driven HIGH: held low, it fights nobody.
  machine.board.stickNet(machine.bus.netOfLine(BusLine::TEST), L0);
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

// ---------------------------------------------------------------------------
// The Mega's pins
// ---------------------------------------------------------------------------

void test_a_write_leaves_no_pull_up_on() {
  // docs/constraints.md, section 20: the data port goes back to input after
  // a write and its latch is cleared, so an unanswered read does not echo
  // the byte written through the pull-ups. What it reads is what the
  // firmware asks for with pull(), or what a floating line reads.
  Machine machine;
  TEST_ASSERT_TRUE(machine.bus.takeBus());
  machine.bus.writeMemory(0x8000, 0xA5);  // nothing is at 0x8000 on a main board
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readMemory(0x8000));
  machine.bus.pull(0x3C);
  TEST_ASSERT_EQUAL_HEX8(0x3C, machine.bus.readMemory(0x8000));
  machine.bus.writeIO(0xFE, 0xFF);  // nothing answers at port FE either
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readIO(0xFE));
}

void test_what_a_floating_line_reads_is_a_setting() {
  Machine machine;
  TEST_ASSERT_TRUE(machine.bus.takeBus());
  machine.bus.writeMemory(0x8000, 0x00);  // a write leaves no pull-up on
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readMemory(0x8000));
  machine.bus.setFloatingReadsHigh(true);
  TEST_ASSERT_EQUAL_HEX8(0xFF, machine.bus.readMemory(0x8000));
  // A line that is driven does not care.
  TEST_ASSERT_EQUAL_HEX8(BoardSim::romByteAt(0x0123), machine.bus.readMemory(0x0123));
}

// ---------------------------------------------------------------------------
// The library's cycles on the board
// ---------------------------------------------------------------------------

void test_memory_cycles_reach_rom_video_ram_and_dram() {
  Machine machine;
  TEST_ASSERT_TRUE(machine.bus.takeBus());
  TEST_ASSERT_EQUAL_HEX8(BoardSim::romByteAt(0x0000), machine.bus.readMemory(0x0000));
  TEST_ASSERT_EQUAL_HEX8(BoardSim::romByteAt(0x1FFF), machine.bus.readMemory(0x1FFF));
  TEST_ASSERT_EQUAL_HEX8(BoardSim::romByteAt(0x2000), machine.bus.readMemory(0x2000));
  TEST_ASSERT_EQUAL_HEX8(BoardSim::romByteAt(0x2FFF), machine.bus.readMemory(0x2FFF));
  machine.bus.writeMemory(0x3C00, 0x21);
  machine.bus.writeMemory(0x3FFF, 0x9E);
  TEST_ASSERT_EQUAL_HEX8(0x21, machine.bus.readMemory(0x3C00));
  TEST_ASSERT_EQUAL_HEX8(0x9E, machine.bus.readMemory(0x3FFF));
  machine.bus.writeMemory(0x4000, 0x5A);
  machine.bus.writeMemory(0x7FFF, 0xA5);
  TEST_ASSERT_EQUAL_HEX8(0x5A, machine.bus.readMemory(0x4000));
  TEST_ASSERT_EQUAL_HEX8(0xA5, machine.bus.readMemory(0x7FFF));
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

void test_a_write_to_rom_changes_nothing_and_fights_nobody() {
  // The ROMs' data buffers need RD* (docs/constraints.md, section 24).
  Machine machine;
  TEST_ASSERT_TRUE(machine.bus.takeBus());
  machine.bus.writeMemory(0x0000, (uint8_t)~BoardSim::romByteAt(0x0000));
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
  TEST_ASSERT_EQUAL_HEX8(BoardSim::romByteAt(0x0000), machine.bus.readMemory(0x0000));
}

void test_refresh_touches_every_row_and_no_cell() {
  Machine machine;
  TEST_ASSERT_TRUE(machine.bus.takeBus());
  for (uint16_t i = 0; i < 256; i++) {
    machine.bus.writeMemory((uint16_t)(0x4000 + i * 61), (uint8_t)(i ^ 0xC3));
  }
  machine.bus.writeMemory(0x3C10, 0x2A);
  for (uint16_t step = 0; step < 300; step++) {
    machine.bus.refreshNextRow();
    // The refresh address has only its row on the bus: the high byte is 0.
    TEST_ASSERT_EQUAL_HEX16((uint16_t)(step & 0x7F), machine.bus.readAddressBus());
  }
  for (uint16_t i = 0; i < 256; i++) {
    TEST_ASSERT_EQUAL_HEX8((uint8_t)(i ^ 0xC3),
                           machine.bus.readMemory((uint16_t)(0x4000 + i * 61)));
  }
  TEST_ASSERT_EQUAL_HEX8(0x2A, machine.bus.readMemory(0x3C10));
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

void test_port_cycles_reach_the_mode_latch() {
  // Port 0xFF: bit 3 written sets the character width, bit 6 read says which
  // one is set, inverted (docs/constraints.md and the reference's port FF
  // table).
  Machine machine;
  TEST_ASSERT_TRUE(machine.bus.takeBus());
  machine.bus.writeIO(0xFF, 0x00);
  TEST_ASSERT_EQUAL_HEX8(0x40, machine.bus.readIO(0xFF) & 0x40);
  machine.bus.writeIO(0xFF, 0x08);
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readIO(0xFF) & 0x40);
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

// ---------------------------------------------------------------------------
// The firmware's own code on the board
// ---------------------------------------------------------------------------

void test_a_ram_test_pass_runs_on_the_board_and_finds_nothing() {
  Machine machine;
  TEST_ASSERT_TRUE(machine.bus.takeBus());
  BasicModelIo<SimBus> io(machine.bus);
  for (uint8_t pass = 0; pass < 3; pass++) {
    const RamTests::Result result = RamTests::runPass(io, pass, 0x4000, 0x0100);
    TEST_ASSERT_EQUAL_UINT32(0, result.totalErrors);
  }
  TEST_ASSERT_TRUE(io.reads > 0 && io.writes > 0);
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

void test_a_ram_test_pass_finds_a_dead_chip_in_its_bit() {
  // Z19 holds bit 3 of the main board's memory (netlist: D3 is on its data
  // input). With the chip gone the test reports that bit and no other.
  Machine machine;
  machine.board.removePart(checkedPart(machine.board, "Z19"));
  TEST_ASSERT_TRUE(machine.bus.takeBus());
  BasicModelIo<SimBus> io(machine.bus);
  uint32_t errorsInBit3 = 0;
  for (uint8_t pass = 0; pass < 3; pass++) {
    const RamTests::Result result = RamTests::runPass(io, pass, 0x4000, 0x0100);
    for (uint8_t bit = 0; bit < 8; bit++) {
      if (bit != 3) {
        TEST_ASSERT_EQUAL_UINT32(0, result.bitErrors[bit]);
      }
    }
    errorsInBit3 += result.bitErrors[3];
  }
  TEST_ASSERT_TRUE(errorsInBit3 > 0);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_after_begin_nothing_is_driven_and_the_shared_lines_rest_high);
  RUN_TEST(test_without_the_bus_a_cycle_does_nothing);
  RUN_TEST(test_taking_the_bus_pulls_test_low_and_drives_the_address_and_strobes);
  RUN_TEST(test_the_bus_is_refused_while_test_already_reads_low);
  RUN_TEST(test_the_bus_is_refused_when_test_does_not_go_low);
  RUN_TEST(test_releasing_the_bus_lets_go_of_everything);
  RUN_TEST(test_a_write_leaves_no_pull_up_on);
  RUN_TEST(test_what_a_floating_line_reads_is_a_setting);
  RUN_TEST(test_memory_cycles_reach_rom_video_ram_and_dram);
  RUN_TEST(test_a_write_to_rom_changes_nothing_and_fights_nobody);
  RUN_TEST(test_refresh_touches_every_row_and_no_cell);
  RUN_TEST(test_port_cycles_reach_the_mode_latch);
  RUN_TEST(test_a_ram_test_pass_runs_on_the_board_and_finds_nothing);
  RUN_TEST(test_a_ram_test_pass_finds_a_dead_chip_in_its_bit);
  return UNITY_END();
}
