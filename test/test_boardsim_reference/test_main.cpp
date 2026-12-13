// Gate G1: the board model reproduces the hardware reference.
//
// The Rev G main board and its keyboard are generated from two netlists and
// joined by their connectors. Nothing of what is checked here was put into
// the model by hand: each test states a behaviour that RetroStack's reference
// (TRS80_M1_Info) documents for the real machine, with where it says so, and
// the model has to show it of its own accord. If one fails, the netlist, a
// part type in scripts/boardsim/parts.py or the simulator is wrong - or the
// reference is.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "KeyboardLayout.h"
#include "PartLookup.h"
#include "boardsim/ModelIMachine.h"

using BoardSim::BusLine;
using BoardSim::L0;
using BoardSim::L1;
using BoardSim::LZ;
using PartLookup::checkedNet;
using PartLookup::checkedPart;

void setUp() {}
void tearDown() {}

namespace {

typedef BoardSim::RevGMachine Machine;

uint8_t romByte(uint16_t address) {
  return BoardSim::romByteAt(address);
}

// The legend of the key switch behind a label of the firmware's layout table.
const char* legendOf(const char* label) {
  static const char* const names[][2] = {{"ENT", "ENTER"}, {"CLR", "CLEAR"}, {"BRK", "BREAK"},
                                         {"DN", "DOWN"},   {"LF", "LEFT"},   {"RT", "RIGHT"},
                                         {"SP", "SPACE"},  {"SHF", "LSHIFT"}};
  for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
    if (strcmp(label, names[i][0]) == 0) {
      return names[i][1];
    }
  }
  return label;
}

}  // namespace

// ---------------------------------------------------------------------------
// Video RAM (reference: docs/video.md)
// ---------------------------------------------------------------------------

void test_video_ram_stores_seven_bits_and_rebuilds_the_eighth() {
  // "seven bits stored and the eighth rebuilt by a NOR gate": bit 6 reads
  // back as NOR(bit 5, bit 7), whatever was written.
  Machine machine;
  for (uint16_t value = 0; value <= 0xFF; value++) {
    machine.bus.writeMemory(0x3C00, (uint8_t)value);
    const uint8_t nor = (value & 0xA0) == 0 ? 0x40 : 0x00;
    TEST_ASSERT_EQUAL_HEX8((uint8_t)((value & 0xBF) | nor), machine.bus.readMemory(0x3C00));
  }
  // The reference's own examples.
  machine.bus.writeMemory(0x3C00, 0x00);
  TEST_ASSERT_EQUAL_HEX8(0x40, machine.bus.readMemory(0x3C00));
  machine.bus.writeMemory(0x3C00, 0xFF);
  TEST_ASSERT_EQUAL_HEX8(0xBF, machine.bus.readMemory(0x3C00));
  machine.bus.writeMemory(0x3C00, 0xC1);
  TEST_ASSERT_EQUAL_HEX8(0x81, machine.bus.readMemory(0x3C00));
}

void test_video_ram_is_one_kilobyte_with_no_repeat_inside() {
  // "A kilobyte at 3C00". Every address line A0-A9 tells cells apart.
  Machine machine;
  machine.bus.writeMemory(0x3C00, 0x20);
  for (uint8_t line = 0; line < 10; line++) {
    machine.bus.writeMemory((uint16_t)(0x3C00 | (1 << line)), (uint8_t)(0x21 + line));
  }
  TEST_ASSERT_EQUAL_HEX8(0x20, machine.bus.readMemory(0x3C00));
  for (uint8_t line = 0; line < 10; line++) {
    TEST_ASSERT_EQUAL_HEX8((uint8_t)(0x21 + line),
                           machine.bus.readMemory((uint16_t)(0x3C00 | (1 << line))));
  }
  TEST_ASSERT_EQUAL_HEX8(0xFF, machine.drivenBits(0x3FFF));
}

// ---------------------------------------------------------------------------
// Port FF (reference: docs/schematics-model-1-rev-g.md, "Port FF, in full")
// ---------------------------------------------------------------------------

void test_port_ff_reads_7f_in_64_columns_and_3f_in_32() {
  // The reference's table for a unit without an Expansion Interface. Bits 0
  // to 5 are not driven and "float high"; here the Mega's pull-ups are what
  // makes them high.
  Machine machine;
  machine.bus.writeIO(0xFF, 0x00);
  machine.bus.writeDataBus(0xFF);
  TEST_ASSERT_EQUAL_HEX8(0x7F, machine.bus.readIO(0xFF));
  machine.bus.writeIO(0xFF, 0x08);
  machine.bus.writeDataBus(0xFF);
  TEST_ASSERT_EQUAL_HEX8(0x3F, machine.bus.readIO(0xFF));
}

void test_port_ff_drives_bits_6_and_7_only() {
  Machine machine;
  machine.bus.writeIO(0xFF, 0x00);
  machine.bus.writeDataBus(0x00);
  const uint8_t low = machine.bus.readIO(0xFF);
  machine.bus.writeDataBus(0xFF);
  const uint8_t high = machine.bus.readIO(0xFF);
  TEST_ASSERT_EQUAL_HEX8(0xC0, (uint8_t)~(low ^ high));
}

void test_port_ff_bit_6_is_written_bit_3_inverted_and_nothing_else() {
  // "Writes latch D0-D3 only"; the read-back of the width is bit 6.
  Machine machine;
  for (uint16_t value = 0; value <= 0xFF; value++) {
    machine.bus.writeIO(0xFF, (uint8_t)value);
    const uint8_t expected = (value & 0x08) ? 0x00 : 0x40;
    TEST_ASSERT_EQUAL_HEX8(expected, machine.bus.readIO(0xFF) & 0x40);
  }
}

void test_any_write_to_port_ff_clears_the_cassette_flip_flop() {
  // docs/cassette.md: "an input flip-flop that any port FF write clears".
  Machine machine;
  machine.bus.writeIO(0xFF, 0x04);
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readIO(0xFF) & 0x80);
  machine.bus.writeIO(0xFF, 0x00);
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readIO(0xFF) & 0x80);
}

void test_port_ff_needs_the_whole_low_byte_and_ignores_the_high_one() {
  // "A0-A7 must all be 1 ... A8-A15 are ignored."
  Machine machine;
  machine.bus.writeIO(0xFF, 0x00);
  machine.bus.writeDataBus(0x00);
  TEST_ASSERT_EQUAL_HEX8(0x40, machine.rawIn(0x00FF) & 0xC0);
  TEST_ASSERT_EQUAL_HEX8(0x40, machine.rawIn(0x12FF) & 0xC0);
  TEST_ASSERT_EQUAL_HEX8(0x40, machine.rawIn(0xFFFF) & 0xC0);
  for (uint8_t line = 0; line < 8; line++) {
    // One low address line missing: nothing answers, the bits follow the latch.
    TEST_ASSERT_EQUAL_HEX8(0x00, machine.rawIn((uint16_t)(0x00FF & ~(1 << line))));
  }
}

// ---------------------------------------------------------------------------
// Keyboard (reference: docs/keyboard.md)
// ---------------------------------------------------------------------------

void test_with_no_key_down_the_keyboard_drives_all_zeros() {
  // "3800 always reads 0". Driven, not floating: the pull-ups change nothing.
  Machine machine;
  for (uint16_t address = 0x3800; address <= 0x38FF; address++) {
    machine.bus.writeDataBus(0xFF);
    TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readMemory(address));
  }
  TEST_ASSERT_EQUAL_HEX8(0xFF, machine.drivenBits(0x3801));
}

void test_every_key_is_where_the_firmware_expects_it() {
  // The firmware's table (KeyboardLayout.h) against the keyboard's netlist:
  // the key with that legend sets that bit in that row, and no other row.
  Machine machine;
  char label[KeyboardLayout::LABEL_SIZE];
  uint8_t keys = 0;
  for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
    for (uint8_t column = 0; column < KeyboardLayout::COLUMNS; column++) {
      if (!KeyboardLayout::hasKeyAt(row, column)) {
        continue;
      }
      KeyboardLayout::copyLabel(row, column, label);
      const char* legend = legendOf(label);
      TEST_ASSERT_TRUE_MESSAGE(machine.board.partByValue(legend, machine.keyboard) >= 0, legend);
      machine.press(legend);
      for (uint8_t read = 0; read < KeyboardLayout::ROWS; read++) {
        const uint8_t expected = read == row ? (uint8_t)(1 << column) : 0x00;
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(
            expected, machine.bus.readMemory(KeyboardLayout::rowAddress(read)), legend);
      }
      machine.press(legend, false);
      keys++;
    }
  }
  // "53 keys on the main block": two of them are SHIFT, on one position.
  TEST_ASSERT_EQUAL_UINT8(52, keys);
}

void test_both_shift_keys_are_the_same_key() {
  // "Row 7 has only SHIFT, on D0. The two SHIFT keys are wired in parallel."
  Machine machine;
  machine.press("RSHIFT");
  TEST_ASSERT_EQUAL_HEX8(0x01, machine.bus.readMemory(0x3880));
  machine.press("RSHIFT", false);
  machine.press("LSHIFT");
  TEST_ASSERT_EQUAL_HEX8(0x01, machine.bus.readMemory(0x3880));
}

void test_the_keyboard_repeats_four_times_up_to_3bff() {
  // "A8 and A9 are not decoded, so it repeats 4 times."
  Machine machine;
  machine.press("A");
  TEST_ASSERT_EQUAL_HEX8(0x02, machine.bus.readMemory(0x3801));
  TEST_ASSERT_EQUAL_HEX8(0x02, machine.bus.readMemory(0x3901));
  TEST_ASSERT_EQUAL_HEX8(0x02, machine.bus.readMemory(0x3A01));
  TEST_ASSERT_EQUAL_HEX8(0x02, machine.bus.readMemory(0x3B01));
}

void test_a_read_is_the_or_of_the_rows_its_address_selects() {
  // "the wire-OR that makes a read the sum of the selected rows"; 38FF is
  // "any key down".
  Machine machine;
  machine.press("A");  // row 0, bit 1
  machine.press("H");  // row 1, bit 0
  TEST_ASSERT_EQUAL_HEX8(0x02, machine.bus.readMemory(0x3801));
  TEST_ASSERT_EQUAL_HEX8(0x01, machine.bus.readMemory(0x3802));
  TEST_ASSERT_EQUAL_HEX8(0x03, machine.bus.readMemory(0x3803));
  TEST_ASSERT_EQUAL_HEX8(0x03, machine.bus.readMemory(0x38FF));
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readMemory(0x3804));
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readMemory(0x3800));
}

void test_three_keys_make_a_fourth_appear() {
  // "There are no diodes, so ghosting is real." A, B and I are down; J sits
  // at the fourth corner of their rectangle and reads as down.
  Machine machine;
  machine.press("A");                                            // row 0, bit 1
  machine.press("B");                                            // row 0, bit 2
  machine.press("I");                                            // row 1, bit 1
  TEST_ASSERT_EQUAL_HEX8(0x06, machine.bus.readMemory(0x3802));  // I, and J that is not down
}

void test_the_keyboard_answers_to_ras_and_the_address_alone() {
  // docs/constraints.md, section 24, from the netlist: no RD* in its select.
  Machine machine;
  machine.press("A");
  machine.bus.writeDataBus(0xFF);
  TEST_ASSERT_EQUAL_HEX8(0x02, machine.rawRead(0x3801, true, false));  // RAS* alone: driven
  TEST_ASSERT_EQUAL_HEX8(0xFF, machine.rawRead(0x3801, false, true));  // RD* alone: nothing
}

void test_a_write_to_the_keyboard_fights_its_buffers() {
  // The hazard of section 24. A write to video RAM, right above, is clean.
  Machine machine;
  machine.board.resetContentions();
  machine.bus.writeMemory(0x3C01, 0xFF);
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
  machine.bus.writeMemory(0x3801, 0xFF);
  TEST_ASSERT_TRUE(machine.board.contentions() > 0);
}

// ---------------------------------------------------------------------------
// Decoding (reference: docs/schematics-model-1-rev-g.md, docs/revisions.md)
// ---------------------------------------------------------------------------

void test_the_level_ii_roms_answer_from_0000_to_2fff() {
  Machine machine;
  const uint16_t addresses[] = {0x0000, 0x0001, 0x0FFF, 0x1000, 0x1FFF, 0x2000, 0x2AAA, 0x2FFF};
  for (size_t i = 0; i < sizeof(addresses) / sizeof(addresses[0]); i++) {
    TEST_ASSERT_EQUAL_HEX8(romByte(addresses[i]), machine.bus.readMemory(addresses[i]));
    TEST_ASSERT_EQUAL_HEX8(0xFF, machine.drivenBits(addresses[i]));
  }
}

void test_each_rom_chip_has_its_own_addresses() {
  // Rev G: one 8K part at 0000-1FFF (Z33), one 4K part at 2000-2FFF (Z34).
  // The ROMs do not drive the bus themselves: two buffers do, switched on by
  // the ROM's select and RD*. With a chip out of its socket the buffers still
  // answer, and what they pass on is their own open inputs: FF, driven.
  {
    Machine machine;
    machine.board.removePart(checkedPart(machine.board, "Z34"));
    TEST_ASSERT_EQUAL_HEX8(romByte(0x1FFF), machine.bus.readMemory(0x1FFF));
    TEST_ASSERT_EQUAL_HEX8(0xFF, machine.drivenBits(0x2000));
    TEST_ASSERT_EQUAL_HEX8(0xFF, machine.bus.readMemory(0x2000));
  }
  {
    Machine machine;
    machine.board.removePart(checkedPart(machine.board, "Z33"));
    TEST_ASSERT_EQUAL_HEX8(0xFF, machine.drivenBits(0x0000));
    TEST_ASSERT_EQUAL_HEX8(0xFF, machine.bus.readMemory(0x0000));
    TEST_ASSERT_EQUAL_HEX8(romByte(0x2000), machine.bus.readMemory(0x2000));
  }
}

void test_nothing_answers_from_3000_to_37ff() {
  // "3000-37FF is unmapped on US boards."
  Machine machine;
  const uint16_t addresses[] = {0x3000, 0x3001, 0x33FF, 0x3400, 0x37DF, 0x37E0, 0x37EC, 0x37FF};
  for (size_t i = 0; i < sizeof(addresses) / sizeof(addresses[0]); i++) {
    TEST_ASSERT_EQUAL_HEX8(0x00, machine.drivenBits(addresses[i]));
  }
}

void test_nothing_on_the_main_board_answers_above_7fff() {
  // "Nothing on the main board answers at 8000-FFFF" - and a write there
  // reaches no cell of the memory below it.
  Machine machine;
  machine.bus.writeMemory(0x4000, 0x5A);
  machine.bus.writeMemory(0x7FFF, 0xA5);
  const uint16_t addresses[] = {0x8000, 0xBFFF, 0xC000, 0xFFFF};
  for (size_t i = 0; i < sizeof(addresses) / sizeof(addresses[0]); i++) {
    machine.bus.writeMemory(addresses[i], 0x11);
    TEST_ASSERT_EQUAL_HEX8(0x00, machine.drivenBits(addresses[i]));
  }
  TEST_ASSERT_EQUAL_HEX8(0x5A, machine.bus.readMemory(0x4000));
  TEST_ASSERT_EQUAL_HEX8(0xA5, machine.bus.readMemory(0x7FFF));
}

void test_sixteen_kilobytes_of_dram_with_no_repeat_inside() {
  Machine machine;
  machine.bus.writeMemory(0x4000, 0xF0);
  for (uint8_t line = 0; line < 14; line++) {
    machine.bus.writeMemory((uint16_t)(0x4000 | (1 << line)), (uint8_t)(0x10 + line));
  }
  TEST_ASSERT_EQUAL_HEX8(0xF0, machine.bus.readMemory(0x4000));
  for (uint8_t line = 0; line < 14; line++) {
    TEST_ASSERT_EQUAL_HEX8((uint8_t)(0x10 + line),
                           machine.bus.readMemory((uint16_t)(0x4000 | (1 << line))));
  }
}

void test_memory_answers_only_with_ras_and_rd() {
  // docs/constraints.md, section 23: the decode works only while RAS* is low.
  Machine machine;
  machine.bus.writeDataBus(0xFF);
  TEST_ASSERT_EQUAL_HEX8(0xFF, machine.rawRead(0x0000, false, true));  // no RAS*: nothing
  TEST_ASSERT_EQUAL_HEX8(0xFF, machine.rawRead(0x0000, true, false));  // no RD*: nothing
  TEST_ASSERT_EQUAL_HEX8(romByte(0x0000), machine.rawRead(0x0000, true, true));
}

// ---------------------------------------------------------------------------
// TEST* (docs/constraints.md, sections 22, 25 and 26, from the netlist)
// ---------------------------------------------------------------------------

void test_under_test_the_board_lets_go_of_what_the_harness_drives() {
  Machine machine(false);
  // The machine by itself: every line is driven by the board.
  for (uint8_t bit = 0; bit < 16; bit++) {
    TEST_ASSERT_TRUE(machine.board.level(machine.bus.netOfAddress(bit)) != LZ);
  }
  // As the bus check holds it: the pins taken from the library, which leaves
  // no pull-up on, then TEST* alone asserted, nothing else driven.
  machine.bus.end();
  machine.bus.writeLine(BusLine::TEST, false);
  machine.bus.configLine(BusLine::TEST, true);
  for (uint8_t bit = 0; bit < 16; bit++) {
    TEST_ASSERT_EQUAL(LZ, machine.board.level(machine.bus.netOfAddress(bit)));
  }
  for (uint8_t bit = 0; bit < 8; bit++) {
    TEST_ASSERT_EQUAL(LZ, machine.board.level(machine.bus.netOfData(bit)));
  }
  const BusLine released[] = {BusLine::RAS, BusLine::CAS, BusLine::MUX, BusLine::RD,
                              BusLine::WR,  BusLine::IN,  BusLine::OUT};
  for (size_t i = 0; i < sizeof(released) / sizeof(released[0]); i++) {
    TEST_ASSERT_EQUAL(LZ, machine.board.level(machine.bus.netOfLine(released[i])));
  }
}

void test_under_test_the_data_bus_reaches_the_z80() {
  // The eight channels into the Z80 are on while TEST* is low.
  Machine machine;
  machine.bus.configDataBus(true);
  machine.bus.writeDataBus(0xA5);
  const char* const cpuData[8] = {"ZD0", "ZD1", "ZD2", "ZD3", "ZD4", "ZD5", "ZD6", "ZD7"};
  for (uint8_t bit = 0; bit < 8; bit++) {
    TEST_ASSERT_EQUAL(((0xA5 >> bit) & 1) ? L1 : L0,
                      machine.board.level(checkedNet(
                          machine.board, BoardSim::mainBoardOf(machine.revision), cpuData[bit])));
  }
  machine.bus.configDataBus(false);
}

void test_int_ack_and_sys_res_stay_driven_under_test() {
  // INT_ACK* has no enable; SYS_RES* is a gate output. Neither is the
  // harness's to drive.
  Machine machine;
  TEST_ASSERT_EQUAL(L1, machine.board.level(machine.bus.netOfLine(BusLine::INT_ACK)));
  TEST_ASSERT_EQUAL(L1, machine.board.level(machine.bus.netOfLine(BusLine::SYS_RES)));
  machine.board.resetContentions();
  machine.bus.configLine(BusLine::SYS_RES, true);  // what the harness must never do
  machine.bus.writeLine(BusLine::SYS_RES, false);
  TEST_ASSERT_TRUE(machine.board.contentions() > 0);
}

void test_a_whole_session_on_a_healthy_board_has_no_contention() {
  Machine machine;
  machine.board.resetContentions();
  machine.bus.readMemory(0x0000);
  machine.bus.writeMemory(0x3C00, 0x41);
  machine.bus.readMemory(0x3C00);
  machine.bus.writeMemory(0x4000, 0x99);
  machine.bus.readMemory(0x4000);
  machine.bus.readMemory(0x3801);
  machine.bus.readMemory(0x8000);
  machine.bus.writeIO(0xFF, 0x04);
  machine.bus.readIO(0xFF);
  machine.bus.refreshNextRow();
  machine.bus.releaseBus();
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
  TEST_ASSERT_FALSE(machine.board.unstable());
}

// ---------------------------------------------------------------------------
// Rev A, D and E (reference: docs/revisions.md)
// ---------------------------------------------------------------------------

namespace {

const BoardSim::Revision OLDER[] = {BoardSim::Revision::A, BoardSim::Revision::D,
                                    BoardSim::Revision::E};
const char* const OLDER_NAMES[] = {"Rev A", "Rev D", "Rev E"};
const size_t OLDER_COUNT = sizeof(OLDER) / sizeof(OLDER[0]);

// Rev A keeps driving RAS*, CAS* and MUX under TEST* (the last tests of this
// section): on it the harness's strobes fight the board's on every cycle.
// The board holds RAS* and CAS* high and MUX low. The model lets the low
// level win, as a TTL output does against one that pulls up: the harness
// gets its RAS* and CAS*, and never its MUX.
bool fightsByDesign(BoardSim::Revision revision) {
  return revision == BoardSim::Revision::A;
}

}  // namespace

void test_the_older_boards_are_the_same_machine_to_a_program() {
  // "What is the same on all four": the address map, the seven-bit video
  // RAM, port FF, the keyboard.
  for (size_t i = 0; i < OLDER_COUNT; i++) {
    BoardSim::ModelIMachine machine(OLDER[i]);
    const char* name = OLDER_NAMES[i];
    TEST_ASSERT_FALSE_MESSAGE(machine.board.unstable(), name);

    machine.bus.writeMemory(0x3C00, 0x00);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x40, machine.bus.readMemory(0x3C00), name);
    machine.bus.writeMemory(0x3C00, 0xFF);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0xBF, machine.bus.readMemory(0x3C00), name);

    machine.bus.writeIO(0xFF, 0x00);
    machine.bus.writeDataBus(0xFF);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x7F, machine.bus.readIO(0xFF), name);
    machine.bus.writeIO(0xFF, 0x08);
    machine.bus.writeDataBus(0xFF);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x3F, machine.bus.readIO(0xFF), name);

    machine.bus.writeDataBus(0xFF);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x00, machine.bus.readMemory(0x3800), name);
    machine.press("A");
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x02, machine.bus.readMemory(0x3801), name);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x02, machine.bus.readMemory(0x3B01), name);
    machine.press("A", false);

    // DRAM needs MUX, which the harness does not get on Rev A (see below).
    if (!fightsByDesign(OLDER[i])) {
      machine.bus.writeMemory(0x4000, 0xF0);
      for (uint8_t line = 0; line < 14; line++) {
        machine.bus.writeMemory((uint16_t)(0x4000 | (1 << line)), (uint8_t)(0x10 + line));
      }
      TEST_ASSERT_EQUAL_HEX8_MESSAGE(0xF0, machine.bus.readMemory(0x4000), name);
      for (uint8_t line = 0; line < 14; line++) {
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(
            (uint8_t)(0x10 + line), machine.bus.readMemory((uint16_t)(0x4000 | (1 << line))), name);
      }
    }

    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x00, machine.drivenBits(0x3000), name);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x00, machine.drivenBits(0x37E0), name);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x00, machine.drivenBits(0x8000), name);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x00, machine.drivenBits(0xFFFF), name);
  }
}

void test_the_older_boards_tell_two_roms_apart_by_a12() {
  // "one select feeds both sockets, and the two devices are told apart by
  // A12": Z33 where A12 is low, Z34 where it is high, over three 4K blocks.
  for (size_t i = 0; i < OLDER_COUNT; i++) {
    BoardSim::ModelIMachine machine(OLDER[i]);
    const char* name = OLDER_NAMES[i];
    const uint16_t addresses[] = {0x0000, 0x0FFF, 0x1000, 0x1FFF, 0x2000, 0x2FFF};
    for (size_t a = 0; a < sizeof(addresses) / sizeof(addresses[0]); a++) {
      TEST_ASSERT_EQUAL_HEX8_MESSAGE(machine.romAt(addresses[a]),
                                     machine.bus.readMemory(addresses[a]), name);
      TEST_ASSERT_EQUAL_HEX8_MESSAGE(0xFF, machine.drivenBits(addresses[a]), name);
    }
    machine.board.removePart(checkedPart(machine, "Z34"));
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(machine.romAt(0x0000), machine.bus.readMemory(0x0000), name);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0xFF, machine.bus.readMemory(0x1000), name);  // the empty socket
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(machine.romAt(0x2000), machine.bus.readMemory(0x2000), name);
    if (!fightsByDesign(OLDER[i])) {
      TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, machine.board.contentions(), name);
    }
  }
}

void test_pin_39_is_plus_five_before_rev_g_and_ground_on_it() {
  // Difference 5, and docs/constraints.md section 21: what Mega pin 17 sees.
  for (size_t i = 0; i < OLDER_COUNT; i++) {
    BoardSim::ModelIMachine machine(OLDER[i], false);
    TEST_ASSERT_EQUAL_MESSAGE(L1, machine.board.level(machine.board.connectorNet(0, "J4", 39)),
                              OLDER_NAMES[i]);
  }
  Machine revG(false);
  TEST_ASSERT_EQUAL(L0, revG.board.level(revG.board.connectorNet(0, "J4", 39)));
}

void test_rev_a_keeps_driving_ras_cas_and_mux_under_test() {
  // Difference 4, and docs/constraints.md section 19: on Rev A the enable of
  // that buffer is tied to ground. From Rev D on the three lines are let go.
  const BusLine lines[] = {BusLine::RAS, BusLine::CAS, BusLine::MUX};
  for (size_t i = 0; i < OLDER_COUNT; i++) {
    BoardSim::ModelIMachine machine(OLDER[i], false);
    machine.bus.end();  // TEST* alone, as in the test above
    machine.bus.writeLine(BusLine::TEST, false);
    machine.bus.configLine(BusLine::TEST, true);
    for (size_t line = 0; line < 3; line++) {
      const bool driven = machine.board.level(machine.bus.netOfLine(lines[line])) != LZ;
      TEST_ASSERT_EQUAL_MESSAGE(fightsByDesign(OLDER[i]), driven, OLDER_NAMES[i]);
    }
    // Every other line is let go on all of them.
    TEST_ASSERT_EQUAL_MESSAGE(LZ, machine.board.level(machine.bus.netOfLine(BusLine::RD)),
                              OLDER_NAMES[i]);
    TEST_ASSERT_EQUAL_MESSAGE(LZ, machine.board.level(machine.bus.netOfAddress(0)), OLDER_NAMES[i]);
    TEST_ASSERT_EQUAL_MESSAGE(LZ, machine.board.level(machine.bus.netOfData(0)), OLDER_NAMES[i]);
  }
}

void test_on_rev_a_the_board_holds_mux_against_the_harness() {
  // What section 19 means for a DRAM access. The multiplexer's select is the
  // board's MUX, low while its Z80 is off the bus; the harness's HIGH for the
  // column half of a cycle meets that LOW. If the board wins, as the model
  // has it, the DRAMs get the row address twice and their cells fall onto
  // each other: a healthy Rev A would fail its DRAM test through the
  // harness. Not measured on a board.
  BoardSim::ModelIMachine machine(BoardSim::Revision::A);
  const uint16_t mux = machine.bus.netOfLine(BusLine::MUX);
  TEST_ASSERT_EQUAL(L0, machine.board.level(mux));
  TEST_ASSERT_FALSE(machine.board.contends(mux));
  machine.bus.writeLine(BusLine::MUX, true);
  TEST_ASSERT_TRUE(machine.board.contends(mux));
  machine.bus.writeLine(BusLine::MUX, false);
  // Cells that differ only in the column half read as one.
  machine.bus.writeMemory(0x4000, 0x11);
  machine.bus.writeMemory(0x6000, 0x22);  // A13 is a column bit
  TEST_ASSERT_EQUAL_HEX8(0x22, machine.bus.readMemory(0x4000));
}

void test_a_session_fights_on_rev_a_and_on_no_other() {
  for (size_t i = 0; i < OLDER_COUNT; i++) {
    BoardSim::ModelIMachine machine(OLDER[i], false);
    machine.board.resetContentions();
    machine.bus.takeBus();
    machine.bus.readMemory(0x0000);
    machine.bus.writeMemory(0x4000, 0x99);
    machine.bus.readMemory(0x4000);
    machine.bus.writeIO(0xFF, 0x04);
    machine.bus.refreshNextRow();
    machine.bus.releaseBus();
    TEST_ASSERT_EQUAL_MESSAGE(fightsByDesign(OLDER[i]), machine.board.contentions() > 0,
                              OLDER_NAMES[i]);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_video_ram_stores_seven_bits_and_rebuilds_the_eighth);
  RUN_TEST(test_video_ram_is_one_kilobyte_with_no_repeat_inside);
  RUN_TEST(test_port_ff_reads_7f_in_64_columns_and_3f_in_32);
  RUN_TEST(test_port_ff_drives_bits_6_and_7_only);
  RUN_TEST(test_port_ff_bit_6_is_written_bit_3_inverted_and_nothing_else);
  RUN_TEST(test_any_write_to_port_ff_clears_the_cassette_flip_flop);
  RUN_TEST(test_port_ff_needs_the_whole_low_byte_and_ignores_the_high_one);
  RUN_TEST(test_with_no_key_down_the_keyboard_drives_all_zeros);
  RUN_TEST(test_every_key_is_where_the_firmware_expects_it);
  RUN_TEST(test_both_shift_keys_are_the_same_key);
  RUN_TEST(test_the_keyboard_repeats_four_times_up_to_3bff);
  RUN_TEST(test_a_read_is_the_or_of_the_rows_its_address_selects);
  RUN_TEST(test_three_keys_make_a_fourth_appear);
  RUN_TEST(test_the_keyboard_answers_to_ras_and_the_address_alone);
  RUN_TEST(test_a_write_to_the_keyboard_fights_its_buffers);
  RUN_TEST(test_the_level_ii_roms_answer_from_0000_to_2fff);
  RUN_TEST(test_each_rom_chip_has_its_own_addresses);
  RUN_TEST(test_nothing_answers_from_3000_to_37ff);
  RUN_TEST(test_nothing_on_the_main_board_answers_above_7fff);
  RUN_TEST(test_sixteen_kilobytes_of_dram_with_no_repeat_inside);
  RUN_TEST(test_memory_answers_only_with_ras_and_rd);
  RUN_TEST(test_under_test_the_board_lets_go_of_what_the_harness_drives);
  RUN_TEST(test_under_test_the_data_bus_reaches_the_z80);
  RUN_TEST(test_int_ack_and_sys_res_stay_driven_under_test);
  RUN_TEST(test_a_whole_session_on_a_healthy_board_has_no_contention);
  RUN_TEST(test_the_older_boards_are_the_same_machine_to_a_program);
  RUN_TEST(test_the_older_boards_tell_two_roms_apart_by_a12);
  RUN_TEST(test_pin_39_is_plus_five_before_rev_g_and_ground_on_it);
  RUN_TEST(test_rev_a_keeps_driving_ras_cas_and_mux_under_test);
  RUN_TEST(test_on_rev_a_the_board_holds_mux_against_the_harness);
  RUN_TEST(test_a_session_fights_on_rev_a_and_on_no_other);
  return UNITY_END();
}
