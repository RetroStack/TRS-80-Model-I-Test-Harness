// The Expansion Interface model against the hardware reference.
//
// The board is generated from its netlist. Each test states a behaviour that
// RetroStack's reference (TRS80_M1_Info, docs/schematics-model-1-ei-rev-d.md)
// documents for the real unit, and the model has to show it of its own
// accord - alone on the harness's cable, and behind a Model I.
#include <stdint.h>
#include <unity.h>

#include "Detection.h"
#include "ModelIo.h"
#include "PartLookup.h"
#include "RamIcNames.h"
#include "RamTests.h"
#include "boardsim/ModelIMachine.h"

using BoardSim::BusLine;
using BoardSim::EiMachine;
using BoardSim::L0;
using BoardSim::L1;
using BoardSim::LZ;
using BoardSim::SimBus;
using PartLookup::checkedEiPart;
using PartLookup::checkedPart;

void setUp() {}
void tearDown() {}

namespace {

const uint32_t TIMER_PERIOD_US = 25000;  // 40 Hz

// With nothing asking: the floppy controller's request read away, then the
// timer's.
void quiet(EiMachine& machine) {
  machine.bus.readMemory(0x37EC);
  machine.bus.readMemory(0x37E0);
}

// A read with the bits nothing drives pulled high, as they float on the
// real bus ("which float high").
uint8_t readFloatingHigh(SimBus& bus, uint16_t address) {
  bus.writeDataBus(0xFF);
  return bus.readMemory(address);
}

// The bits a few quick RAM passes find wrong in 32 bytes from `start`.
uint8_t wrongBits(SimBus& bus, uint16_t start) {
  BasicModelIo<SimBus> io(bus, 0xFF, start);
  uint8_t bits = 0;
  for (uint8_t pass = 0; pass <= 5; pass++) {
    const RamTests::Result result = RamTests::runPass(io, pass, start, 32);
    for (uint8_t bit = 0; bit < 8; bit++) {
      bits = (uint8_t)(bits | (result.bitErrors[bit] != 0 ? (1 << bit) : 0));
    }
  }
  return bits;
}

}  // namespace

// ---------------------------------------------------------------------------
// On the cable alone
// ---------------------------------------------------------------------------

void test_the_board_powers_up_and_comes_to_rest() {
  EiMachine machine;
  TEST_ASSERT_FALSE_MESSAGE(machine.board.unstable(), machine.board.unstableAt());
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, machine.board.contentions(), machine.board.contentionAt());
}

void test_the_library_does_not_fight_the_interrupt_line() {
  // docs/constraints.md, section 22: the Expansion Interface pulls INT* low
  // through an open collector, and the library leaves the line released, an
  // input: begin() fights nothing, neither does what the firmware does after
  // it.
  BoardSim::Board board;
  const uint8_t ei = board.add(BoardEi::DEF);
  SimBus bus(board, ei, "J2");
  board.powerUp();
  board.setInterruptRequest(checkedPart(board, "Z42", ei), true);
  board.resetContentions();
  bus.begin();
  TEST_ASSERT_EQUAL_UINT32(0, board.contentions());
  bus.releaseSharedLines();
  board.resetContentions();
  board.run(board.clockOf(checkedPart(board, "Z19", ei)), 2 * TIMER_PERIOD_US * 8);
  TEST_ASSERT_EQUAL_UINT32(0, board.contentions());
}

// ---------------------------------------------------------------------------
// The address decode (sheet 6)
// ---------------------------------------------------------------------------

void test_the_latch_block_is_37e0_to_37ff() {
  // "A4 is not one of its inputs": 37F0 mirrors 37E0. The interrupt status
  // drives D7 and D6 and nothing else.
  EiMachine machine;
  quiet(machine);
  const uint16_t status[] = {0x37E0, 0x37E1, 0x37E3, 0x37F0, 0x37F3};
  for (size_t i = 0; i < sizeof(status) / sizeof(status[0]); i++) {
    TEST_ASSERT_EQUAL_HEX8(0xC0, machine.bus.drivenBits(status[i]));
  }
}

void test_a_read_of_37e4_is_not_connected() {
  // "37E4 is write-only. Z39 pin 6 goes nowhere."
  EiMachine machine;
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.drivenBits(0x37E4));
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.drivenBits(0x37E7));
}

void test_the_block_does_not_repeat_elsewhere() {
  // "it does not alias into 7FEx, BFEx or FFEx" - nor into 3FEx, whose
  // decoder output is left unconnected, nor below 37E0.
  EiMachine machine;
  quiet(machine);
  machine.run(TIMER_PERIOD_US);
  TEST_ASSERT_TRUE(machine.interrupting());
  const uint16_t elsewhere[] = {0x7FE0, 0xBFE0, 0xFFE0, 0x3FE0, 0x37C0, 0x33E0, 0x17E0};
  for (size_t i = 0; i < sizeof(elsewhere) / sizeof(elsewhere[0]); i++) {
    machine.bus.readMemory(elsewhere[i]);
    TEST_ASSERT_TRUE(machine.interrupting());  // only a read of the latch takes it away
  }
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.drivenBits(0x3FE0));
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.drivenBits(0x7FE0));
}

void test_nothing_answers_where_the_keyboard_unit_has_its_own() {
  // ROM, keyboard, video RAM and the first 16K are in the keyboard unit.
  EiMachine machine;
  const uint16_t addresses[] = {0x0000, 0x2FFF, 0x3000, 0x3800, 0x3C00, 0x4000, 0x7FFF};
  for (size_t i = 0; i < sizeof(addresses) / sizeof(addresses[0]); i++) {
    TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.drivenBits(addresses[i]));
  }
}

// ---------------------------------------------------------------------------
// The timer, and how it is acknowledged (sheet 7)
// ---------------------------------------------------------------------------

void test_an_idle_read_is_3f_and_a_pending_timer_reads_bf() {
  EiMachine machine;
  quiet(machine);
  TEST_ASSERT_EQUAL_HEX8(0x3F, readFloatingHigh(machine.bus, 0x37E0));
  machine.run(TIMER_PERIOD_US);
  TEST_ASSERT_EQUAL_HEX8(0xBF, readFloatingHigh(machine.bus, 0x37E0));
  // That read was the acknowledge: "cleared by the rising edge at the end of
  // a read of 37E0".
  TEST_ASSERT_EQUAL_HEX8(0x3F, readFloatingHigh(machine.bus, 0x37E0));
}

void test_the_timer_asks_forty_times_a_second() {
  EiMachine machine;
  quiet(machine);
  uint8_t asked = 0;
  for (uint16_t step = 0; step < 2500; step++) {  // a quarter of a second
    machine.run(100);
    if (machine.interrupting()) {
      asked++;
      machine.bus.readMemory(0x37E0);
      TEST_ASSERT_FALSE(machine.interrupting());
    }
  }
  TEST_ASSERT_EQUAL_UINT8(10, asked);
}

void test_the_timer_bit_comes_back_within_one_period() {
  // What the harness will know an Expansion Interface by: bit 7 falls with a
  // read and is back 25 ms later, which no floating bus does.
  EiMachine machine;
  quiet(machine);
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readMemory(0x37E0) & 0x80);
  machine.run(TIMER_PERIOD_US + 100);
  TEST_ASSERT_EQUAL_HEX8(0x80, machine.bus.readMemory(0x37E0) & 0x80);
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readMemory(0x37E0) & 0x80);
}

void test_only_a_read_of_the_latch_acknowledges_the_timer() {
  EiMachine machine;
  quiet(machine);
  machine.run(TIMER_PERIOD_US);
  TEST_ASSERT_TRUE(machine.interrupting());
  machine.bus.readMemory(0x37E4);
  machine.bus.readMemory(0x37E8);
  machine.bus.readMemory(0x37EC);
  machine.bus.readMemory(0x8000);
  TEST_ASSERT_TRUE(machine.interrupting());
  machine.bus.readMemory(0x37F0);  // the mirror is the latch too
  TEST_ASSERT_FALSE(machine.interrupting());
}

void test_an_unserviced_timer_stays_asking() {
  EiMachine machine;
  quiet(machine);
  machine.run(3 * TIMER_PERIOD_US + 1000);
  TEST_ASSERT_TRUE(machine.interrupting());
  machine.bus.readMemory(0x37E0);
  TEST_ASSERT_FALSE(machine.interrupting());
}

// ---------------------------------------------------------------------------
// The interrupt line and the status buffers (sheet 1)
// ---------------------------------------------------------------------------

void test_nothing_on_the_board_pulls_the_interrupt_line_up() {
  EiMachine machine;
  quiet(machine);
  const uint16_t line = machine.bus.netOfLine(BusLine::INT);
  TEST_ASSERT_EQUAL(L1, machine.board.level(line));  // the harness's own pull-up
  machine.bus.writeLine(BusLine::INT, false);        // which is now off
  TEST_ASSERT_EQUAL(LZ, machine.board.level(line));
  machine.run(TIMER_PERIOD_US);
  TEST_ASSERT_EQUAL(L0, machine.board.level(line));  // an open collector pulls it down
}

void test_the_floppy_request_is_a_buffer_and_not_a_latch() {
  // "it reports the FD1771's INTRQ pin as it stands ... reading the status
  // register clears it, and /37E0_READ has no effect on it whatsoever."
  EiMachine machine;
  machine.board.setInterruptRequest(checkedPart(machine, "Z42"), true);
  machine.bus.readMemory(0x37E0);  // the timer's, if any
  TEST_ASSERT_EQUAL_HEX8(0x40, machine.bus.readMemory(0x37E0) & 0x40);
  TEST_ASSERT_EQUAL_HEX8(0x40, machine.bus.readMemory(0x37E0) & 0x40);  // still there
  TEST_ASSERT_TRUE(machine.interrupting());
  machine.bus.readMemory(0x37EC);
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readMemory(0x37E0) & 0x40);
  TEST_ASSERT_FALSE(machine.interrupting());
}

void test_the_floppy_controller_is_at_37ec_to_37ef() {
  EiMachine machine;
  for (uint16_t address = 0x37EC; address <= 0x37EF; address++) {
    TEST_ASSERT_EQUAL_HEX8(0xFF, machine.bus.drivenBits(address));
  }
  TEST_ASSERT_EQUAL_HEX8(0xFF, machine.bus.drivenBits(0x37FC));  // and at its mirror
}

// ---------------------------------------------------------------------------
// The printer status (sheet 8)
// ---------------------------------------------------------------------------

void test_with_no_printer_the_status_reads_ff() {
  // "With nothing plugged in every input floats high and the port reads FF".
  // Four buffers drive D7 to D4; "D3-D0 have no buffer and float high".
  EiMachine machine;
  TEST_ASSERT_EQUAL_HEX8(0xFF, readFloatingHigh(machine.bus, 0x37E8));
  TEST_ASSERT_EQUAL_HEX8(0xF0, machine.bus.drivenBits(0x37E8));
}

void test_a_ready_printer_reads_3f() {
  // "a ready printer must present 0011 in the top nibble": BUSY (pin 21) and
  // OUT OF PAPER (23) low, UNIT SELECT (25) and FAULT (28) high.
  EiMachine machine;
  const uint8_t low[] = {21, 23};
  const uint8_t high[] = {25, 28};
  for (size_t i = 0; i < 2; i++) {
    const uint16_t pulled = machine.board.addDriver(machine.board.connectorNet(0, "J4", low[i]));
    machine.board.drive(pulled, L0);
    const uint16_t held = machine.board.addDriver(machine.board.connectorNet(0, "J4", high[i]));
    machine.board.drive(held, L1);
  }
  TEST_ASSERT_EQUAL_HEX8(0x3F, readFloatingHigh(machine.bus, 0x37E8));
}

// ---------------------------------------------------------------------------
// Memory (sheets 11 and 12)
// ---------------------------------------------------------------------------

void test_two_banks_of_16k_with_no_repeat() {
  // "8000-BFFF lower, C000-FFFF upper"
  EiMachine machine;
  machine.bus.writeMemory(0x8000, 0xF0);
  machine.bus.writeMemory(0xC000, 0x0F);
  for (uint8_t line = 0; line < 14; line++) {
    machine.bus.writeMemory((uint16_t)(0x8000 | (1 << line)), (uint8_t)(0x10 + line));
    machine.bus.writeMemory((uint16_t)(0xC000 | (1 << line)), (uint8_t)(0x30 + line));
  }
  TEST_ASSERT_EQUAL_HEX8(0xF0, machine.bus.readMemory(0x8000));
  TEST_ASSERT_EQUAL_HEX8(0x0F, machine.bus.readMemory(0xC000));
  for (uint8_t line = 0; line < 14; line++) {
    TEST_ASSERT_EQUAL_HEX8((uint8_t)(0x10 + line),
                           machine.bus.readMemory((uint16_t)(0x8000 | (1 << line))));
    TEST_ASSERT_EQUAL_HEX8((uint8_t)(0x30 + line),
                           machine.bus.readMemory((uint16_t)(0xC000 | (1 << line))));
  }
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

void test_the_memory_makes_its_own_strobes_from_ras() {
  // The bus connector's CAS* and MUX pins go nowhere: a delay line makes
  // both from RAS*. A read with RAS* and RD* alone returns the cell, with
  // the harness's own CAS* and MUX let go.
  EiMachine machine;
  machine.bus.writeMemory(0x9ABC, 0x5A);
  machine.bus.writeMemory(0x9ABD, 0xA5);
  machine.bus.configLine(BusLine::CAS, false);
  machine.bus.writeLine(BusLine::CAS, false);  // and its pull-up off
  machine.bus.configLine(BusLine::MUX, false);
  machine.bus.writeLine(BusLine::MUX, false);
  machine.bus.writeDataBus(0x00);
  machine.bus.writeAddressBus(0x9ABC);
  machine.bus.writeLine(BusLine::RAS, false);
  machine.bus.writeLine(BusLine::RD, false);
  TEST_ASSERT_EQUAL_HEX8(0x5A, machine.bus.readDataBus());
  machine.bus.writeLine(BusLine::RD, true);
  machine.bus.writeLine(BusLine::RAS, true);
  TEST_ASSERT_EQUAL(LZ, machine.board.level(machine.board.connectorNet(0, "J2", 3)));
  TEST_ASSERT_EQUAL(LZ, machine.board.level(machine.board.connectorNet(0, "J2", 16)));
}

void test_each_chip_the_firmware_names_is_the_chip_on_that_bit_of_that_bank() {
  // The interface's two banks from the firmware's own table (RamIcNames.h),
  // read as the firmware reads it: the second and third banks of DRAM.
  for (uint8_t bank = 0; bank < 2; bank++) {
    RamIcNames::RamBankInfo info;
    memcpy_P(&info,
             RamIcNames::bankAt(RamIcNames::dram(BoardFamily::US, true), (uint8_t)(1 + bank)),
             sizeof(info));
    for (uint8_t bit = 0; bit < 8; bit++) {
      const char* chip = info.ics[bit];
      EiMachine machine;
      machine.board.removePart(checkedPart(machine, chip));
      const uint8_t lower = wrongBits(machine.bus, 0x8000);
      const uint8_t upper = wrongBits(machine.bus, 0xC000);
      TEST_ASSERT_EQUAL_HEX8_MESSAGE(bank == 0 ? 1 << bit : 0, lower, chip);
      TEST_ASSERT_EQUAL_HEX8_MESSAGE(bank == 1 ? 1 << bit : 0, upper, chip);
    }
  }
}

void test_the_board_does_not_care_about_test() {
  // TEST* and WAIT* only pass through to the next connector.
  EiMachine machine;
  machine.bus.writeMemory(0x8000, 0x77);
  machine.bus.writeLine(BusLine::TEST, true);  // everything else as it was
  TEST_ASSERT_EQUAL_HEX8(0x77, machine.bus.readMemory(0x8000));
  TEST_ASSERT_EQUAL_HEX8(0xF0, machine.bus.drivenBits(0x37E8));
}

// ---------------------------------------------------------------------------
// Behind a Model I
// ---------------------------------------------------------------------------

void test_a_model_i_with_its_expansion_interface_has_48k() {
  // The two connectors pin for pin. Everything of the keyboard unit still
  // answers, the Expansion Interface answers above it, and nothing fights.
  BoardSim::ModelIMachine machine(BoardSim::Revision::G, true, true);
  machine.bus.readMemory(0x37EC);
  machine.bus.readMemory(0x37E0);
  machine.board.resetContentions();
  BasicModelIo<SimBus> io(machine.bus);
  TEST_ASSERT_EQUAL_UINT16(48, Detection::dramSize(io).sizeKB);
  TEST_ASSERT_EQUAL_HEX8(machine.romAt(0x0000), machine.bus.readMemory(0x0000));
  TEST_ASSERT_EQUAL_HEX8(0x00, readFloatingHigh(machine.bus, 0x3800));
  machine.bus.writeMemory(0x3C00, 0x00);
  TEST_ASSERT_EQUAL_HEX8(0x40, machine.bus.readMemory(0x3C00));
  TEST_ASSERT_EQUAL_HEX8(0x3F, readFloatingHigh(machine.bus, 0x37E0));
  TEST_ASSERT_EQUAL_HEX8(0xFF, readFloatingHigh(machine.bus, 0x37E8));
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
  TEST_ASSERT_FALSE(machine.board.unstable());
}

void test_behind_a_model_i_the_main_board_pulls_the_interrupt_line_up() {
  BoardSim::ModelIMachine machine(BoardSim::Revision::G, true, true);
  machine.bus.readMemory(0x37EC);
  machine.bus.readMemory(0x37E0);
  const uint16_t line = machine.bus.netOfLine(BusLine::INT);
  TEST_ASSERT_EQUAL(L1, machine.board.level(line));  // no pull-up of the harness's is on
  machine.run(TIMER_PERIOD_US);
  TEST_ASSERT_EQUAL(L0, machine.board.level(line));
  machine.bus.readMemory(0x37E0);
  TEST_ASSERT_EQUAL(L1, machine.board.level(line));
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

void test_a_dead_chip_in_one_unit_shows_in_its_bank_alone() {
  BoardSim::ModelIMachine machine(BoardSim::Revision::G, true, true);
  machine.board.removePart(checkedEiPart(machine, "Z13"));  // lower bank, bit 3
  TEST_ASSERT_EQUAL_HEX8(0x00, wrongBits(machine.bus, 0x4000));
  TEST_ASSERT_EQUAL_HEX8(0x08, wrongBits(machine.bus, 0x8000));
  TEST_ASSERT_EQUAL_HEX8(0x00, wrongBits(machine.bus, 0xC000));
  // The same reference on the main board is another chip: bit 7 of the first bank.
  machine.board.clearFaults();
  machine.board.removePart(checkedPart(machine, "Z13"));
  TEST_ASSERT_EQUAL_HEX8(0x80, wrongBits(machine.bus, 0x4000));
  TEST_ASSERT_EQUAL_HEX8(0x00, wrongBits(machine.bus, 0x8000));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_board_powers_up_and_comes_to_rest);
  RUN_TEST(test_the_library_does_not_fight_the_interrupt_line);
  RUN_TEST(test_the_latch_block_is_37e0_to_37ff);
  RUN_TEST(test_a_read_of_37e4_is_not_connected);
  RUN_TEST(test_the_block_does_not_repeat_elsewhere);
  RUN_TEST(test_nothing_answers_where_the_keyboard_unit_has_its_own);
  RUN_TEST(test_an_idle_read_is_3f_and_a_pending_timer_reads_bf);
  RUN_TEST(test_the_timer_asks_forty_times_a_second);
  RUN_TEST(test_the_timer_bit_comes_back_within_one_period);
  RUN_TEST(test_only_a_read_of_the_latch_acknowledges_the_timer);
  RUN_TEST(test_an_unserviced_timer_stays_asking);
  RUN_TEST(test_nothing_on_the_board_pulls_the_interrupt_line_up);
  RUN_TEST(test_the_floppy_request_is_a_buffer_and_not_a_latch);
  RUN_TEST(test_the_floppy_controller_is_at_37ec_to_37ef);
  RUN_TEST(test_with_no_printer_the_status_reads_ff);
  RUN_TEST(test_a_ready_printer_reads_3f);
  RUN_TEST(test_two_banks_of_16k_with_no_repeat);
  RUN_TEST(test_the_memory_makes_its_own_strobes_from_ras);
  RUN_TEST(test_each_chip_the_firmware_names_is_the_chip_on_that_bit_of_that_bank);
  RUN_TEST(test_the_board_does_not_care_about_test);
  RUN_TEST(test_a_model_i_with_its_expansion_interface_has_48k);
  RUN_TEST(test_behind_a_model_i_the_main_board_pulls_the_interrupt_line_up);
  RUN_TEST(test_a_dead_chip_in_one_unit_shows_in_its_bank_alone);
  return UNITY_END();
}
