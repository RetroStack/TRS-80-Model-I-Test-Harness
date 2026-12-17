// The probes of Probes.h: their numbering, and what the quick probes and the
// bus check find on the board model - nothing on a healthy machine, and the
// right thing, and only that, for a fault put on a pin, a net or a part.
#include <stdint.h>
#include <stdio.h>
#include <unity.h>

#include "LedgerText.h"
#include "PartLookup.h"
#include "Probes.h"
#include "boardsim/ProbeRun.h"

using BoardSim::L0;
using BoardSim::PinFault;
using PartLookup::checkedEiPart;
using PartLookup::checkedPart;
using Probes::Findings;

void setUp() {}
void tearDown() {}

namespace {

typedef BoardSim::RevGMachine Machine;

// Whether `findings` failed exactly the probes listed (ended by 0xFF).
void assertFailedOnly(const Findings& findings, const uint8_t* expected, const char* what) {
  Probes::Set wanted;
  wanted.clear();
  for (; *expected != 0xFF; expected++) {
    wanted.add(*expected);
  }
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    // The probe by its number and by what its failure means (LedgerText.h).
    char meaning[48];
    LedgerText::failure(probe, meaning, sizeof(meaning));
    char message[112];
    snprintf(message, sizeof(message), "%s: probe %u, %s", what, probe, meaning);
    TEST_ASSERT_EQUAL_MESSAGE(wanted.has(probe), findings.failed.has(probe), message);
  }
}

// An Expansion Interface comes up asking for an interrupt, its timer and its
// floppy controller both: reading their status answers them, so that INT*
// is at rest for the bus check.
void answerInterrupts(BoardSim::ModelIMachine& machine) {
  machine.bus.readMemory(0x37E0);
  machine.bus.readMemory(0x37EC);
}

}  // namespace

// ---------------------------------------------------------------------------
// Numbering
// ---------------------------------------------------------------------------

void test_the_groups_add_up_to_the_count() {
  uint8_t total = 0;
  for (uint8_t group = 0; group < Probes::GROUP_COUNT; group++) {
    TEST_ASSERT_EQUAL_UINT8(total, Probes::id((Probes::Group)group));
    total = (uint8_t)(total + Probes::GROUP_SIZE[group]);
  }
  TEST_ASSERT_EQUAL_UINT8(Probes::COUNT, total);
  TEST_ASSERT_EQUAL_UINT8(Probes::DRAM_BANKS * 8, Probes::GROUP_SIZE[Probes::DRAM_BIT]);
}

void test_a_probe_number_gives_back_its_group_and_index() {
  for (uint8_t group = 0; group < Probes::GROUP_COUNT; group++) {
    for (uint8_t index = 0; index < Probes::GROUP_SIZE[group]; index++) {
      uint8_t found = 0xFF;
      TEST_ASSERT_EQUAL(group, Probes::groupOf(Probes::id((Probes::Group)group, index), found));
      TEST_ASSERT_EQUAL_UINT8(index, found);
    }
  }
}

void test_a_set_keeps_what_is_put_in() {
  Probes::Set set;
  set.clear();
  TEST_ASSERT_TRUE(set.empty());
  set.add(0);
  set.add(Probes::COUNT - 1);
  TEST_ASSERT_TRUE(set.has(0) && set.has(Probes::COUNT - 1) && !set.has(1));
  Probes::Set other;
  other.clear();
  other.add(5);
  TEST_ASSERT_FALSE(set.meets(other));
  other.add(Probes::COUNT - 1);
  TEST_ASSERT_TRUE(set.meets(other));
}

// ---------------------------------------------------------------------------
// A healthy machine
// ---------------------------------------------------------------------------

void test_a_healthy_rev_g_fails_no_probe() {
  Machine machine;
  const Findings findings = BoardSim::runProbes(machine);
  const uint8_t none[] = {0xFF};
  assertFailedOnly(findings, none, "healthy");
  // Everything ran but the two banks it does not have, the checks of the
  // Expansion Interface it does not have either - EI Writes too - and the
  // gap of the Japanese boards.
  TEST_ASSERT_EQUAL_UINT8(Probes::COUNT - 16 - Probes::EI_CHECK_COUNT - Probes::EI_FLOPPY_COUNT - 1,
                          findings.ran.count());
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

void test_a_healthy_rev_g_with_expansion_interface_fails_no_probe() {
  BoardSim::ModelIMachine machine(BoardSim::Revision::G, true, true);
  answerInterrupts(machine);
  machine.board.resetContentions();
  const Findings findings = BoardSim::runProbes(machine, 3, true);
  const uint8_t none[] = {0xFF};
  assertFailedOnly(findings, none, "with Expansion Interface");
  TEST_ASSERT_EQUAL_UINT8(Probes::COUNT - 1, findings.ran.count());  // all but GAP_3400
  // The probes put a value on the data bus between cycles (pull): nothing
  // on either board drives it then.
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

void test_the_quick_probes_leave_memory_and_mode_as_they_found_them() {
  Machine machine;
  machine.bus.writeMemory(0x3C00, 0x21);
  machine.bus.writeMemory(0x3C01, 0x22);
  machine.bus.writeMemory(0x3E00, 0x23);
  machine.bus.writeMemory(0x4000, 0x91);
  machine.bus.writeMemory(0x6000, 0x92);
  machine.bus.writeIO(0xFF, 0x08);  // 32 columns
  BoardSim::runProbes(machine);
  TEST_ASSERT_EQUAL_HEX8(0x21, machine.bus.readMemory(0x3C00));
  TEST_ASSERT_EQUAL_HEX8(0x22, machine.bus.readMemory(0x3C01));
  TEST_ASSERT_EQUAL_HEX8(0x23, machine.bus.readMemory(0x3E00));
  TEST_ASSERT_EQUAL_HEX8(0x91, machine.bus.readMemory(0x4000));
  TEST_ASSERT_EQUAL_HEX8(0x92, machine.bus.readMemory(0x6000));
  TEST_ASSERT_EQUAL_HEX8(0x00, machine.bus.readIO(0xFF) & 0x40);
}

// ---------------------------------------------------------------------------
// One fault, and what it is seen by
// ---------------------------------------------------------------------------

void test_with_test_held_low_by_something_else_only_that_is_found() {
  // The bus check stops there and no screen takes the bus: one probe ran.
  Machine machine;
  machine.board.stickNet(machine.bus.netOfLine(BoardSim::BusLine::TEST), L0);
  const Findings findings = BoardSim::runProbes(machine);
  const uint8_t expected[] = {Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_LOW), 0xFF};
  assertFailedOnly(findings, expected, "TEST* low");
  TEST_ASSERT_EQUAL_UINT8(1, findings.ran.count());
}

void test_the_lines_the_bus_is_not_run_with_are_each_found_held() {
  struct Case {
    BoardSim::BusLine line;
    BoardSim::Level level;
    uint8_t probe;
  };
  const Case cases[] = {
      {BoardSim::BusLine::TEST, BoardSim::L1, Probes::TEST_NOT_HIGH},
      {BoardSim::BusLine::WAIT, L0, Probes::WAIT_NOT_LOW},
      {BoardSim::BusLine::INT, L0, Probes::INT_NOT_LOW},
      {BoardSim::BusLine::INT_ACK, L0, Probes::INT_ACK_NOT_LOW},
      {BoardSim::BusLine::SYS_RES, L0, Probes::SYS_RES_NOT_LOW},
  };
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    Machine machine;
    machine.board.stickNet(machine.bus.netOfLine(cases[i].line), cases[i].level);
    const Findings findings = BoardSim::runProbes(machine);
    const uint8_t probe = Probes::id(Probes::OTHER_LINE, cases[i].probe);
    char meaning[LedgerText::FAILURE_SIZE];
    LedgerText::failure(probe, meaning, sizeof(meaning));
    TEST_ASSERT_TRUE_MESSAGE(findings.failed.has(probe), meaning);
  }
}

void test_a_dram_output_that_drives_nothing_fails_its_bit_and_nothing_else() {
  Machine machine;
  machine.board.faultPin(checkedPart(machine, "Z19"), 14, PinFault::OPEN);
  const uint8_t expected[] = {Probes::id(Probes::DRAM_BIT, 3), 0xFF};
  assertFailedOnly(BoardSim::runProbes(machine), expected, "Z19 output open");
}

void test_a_dram_output_shorted_low_takes_the_rom_with_it() {
  // The eight DRAMs and the ROMs put their data on the same eight lines, in
  // front of one pair of buffers. An output that pulls its line down does so
  // while the ROM is read as well: the same bit is wrong there. That is what
  // tells a shorted output from a dead one.
  Machine machine;
  machine.board.faultPin(checkedPart(machine, "Z19"), 14, PinFault::STUCK_LOW);
  const uint8_t expected[] = {Probes::id(Probes::DRAM_BIT, 3), Probes::id(Probes::ROM_AREA, 0),
                              Probes::id(Probes::ROM_AREA, 1), Probes::id(Probes::ROM_AREA, 2),
                              0xFF};
  assertFailedOnly(BoardSim::runProbes(machine), expected, "Z19 output low");
}

void test_a_video_ram_chip_out_fails_its_bit_and_nothing_else() {
  Machine machine;
  machine.board.removePart(checkedPart(machine, "Z45"));
  const uint8_t expected[] = {Probes::id(Probes::VIDEO_BIT, 3), 0xFF};
  assertFailedOnly(BoardSim::runProbes(machine), expected, "Z45");
}

void test_a_key_held_down_fails_its_column_and_nothing_else() {
  Machine machine;
  machine.press("A");  // column bit 1
  const uint8_t expected[] = {Probes::id(Probes::KEYBOARD_REST, 1), 0xFF};
  assertFailedOnly(BoardSim::runProbes(machine), expected, "key A");
}

void test_an_address_line_open_at_one_dram_fails_that_chips_bit() {
  // Pin 13 of a 4116 is A6. Open, the chip sees 1 where the others see the
  // address: only walking the address lines finds it, and only in its bit.
  Machine machine;
  machine.board.faultPin(checkedPart(machine, "Z19"), 13, PinFault::OPEN);
  const uint8_t expected[] = {Probes::id(Probes::DRAM_BIT, 3), 0xFF};
  assertFailedOnly(BoardSim::runProbes(machine), expected, "Z19 A6");
}

void test_a_dead_multiplexer_output_fails_every_bit_of_the_dram_and_nothing_else() {
  Machine machine;
  machine.board.faultPin(checkedPart(machine, "Z35"), 4, PinFault::STUCK_LOW);
  const Findings findings = BoardSim::runProbes(machine);
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    uint8_t index = 0;
    const bool dram = Probes::groupOf(probe, index) == Probes::DRAM_BIT && index < 8;
    TEST_ASSERT_EQUAL(dram, findings.failed.has(probe));
  }
}

void test_a_data_line_shorted_to_ground_is_seen_by_the_bus_check_and_by_all_that_use_it() {
  Machine machine;
  machine.board.stickNet(machine.bus.netOfData(3), L0);
  const Findings findings = BoardSim::runProbes(machine);
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::DATA_NOT_LOW, 3)));
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::DRAM_BIT, 3)));
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::VIDEO_BIT, 3)));
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::ROM_AREA, 0)));
  // A line that is shorted looks driven: it does not follow the pull-ups.
  TEST_ASSERT_FALSE(findings.failed.has(Probes::id(Probes::ROM_DRIVEN)));
  // The display width is written with this very line: it cannot be set.
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::MODE_LATCH)));
  // The other data lines, and what does not use this one, are untouched.
  TEST_ASSERT_FALSE(findings.failed.has(Probes::id(Probes::DATA_NOT_LOW, 2)));
  TEST_ASSERT_FALSE(findings.failed.has(Probes::id(Probes::DRAM_BIT, 2)));
  TEST_ASSERT_FALSE(findings.failed.has(Probes::id(Probes::CASSETTE_LATCH)));
  TEST_ASSERT_FALSE(
      findings.failed.has(Probes::id(Probes::KEYBOARD_REST, 3)));  // 0 is what it reads
}

void test_two_data_lines_shorted_to_each_other_fail_both_bits() {
  // Neither is held high or low: the bus check passes. Memory does not.
  Machine machine;
  machine.board.bridge(machine.bus.netOfData(0), machine.bus.netOfData(1));
  const Findings findings = BoardSim::runProbes(machine);
  TEST_ASSERT_FALSE(findings.failed.has(Probes::id(Probes::DATA_NOT_HIGH, 0)));
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::DRAM_BIT, 0)));
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::DRAM_BIT, 1)));
  TEST_ASSERT_FALSE(findings.failed.has(Probes::id(Probes::DRAM_BIT, 2)));
}

void test_the_gate_that_makes_video_bit_6_fails_that_probe_alone() {
  // Z30 pin 13 is the NOR of bits 5 and 7 that stands in for bit 6.
  Machine machine;
  machine.board.faultPin(checkedPart(machine, "Z30"), 13, PinFault::STUCK_LOW);
  const uint8_t expected[] = {Probes::id(Probes::VIDEO_BIT, 6), 0xFF};
  assertFailedOnly(BoardSim::runProbes(machine), expected, "Z30");
}

void test_a_rom_out_of_its_socket_fails_its_areas_and_is_still_driven() {
  // The 4K ROM of Rev G is area C. Its buffers still drive the bus (FF).
  Machine machine;
  machine.board.removePart(checkedPart(machine, "Z34"));
  const uint8_t expected[] = {Probes::id(Probes::ROM_AREA, 2), 0xFF};
  assertFailedOnly(BoardSim::runProbes(machine), expected, "Z34");
}

void test_with_the_decoder_dead_the_gap_is_not_asked_about() {
  // Nothing is selected: "nothing answers at 3000" would pass by the same
  // silence that fails everything else. It is not noted at all.
  Machine machine;
  machine.board.removePart(checkedPart(machine, "Z21"));
  const Findings findings = BoardSim::runProbes(machine);
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::ROM_DRIVEN)));
  TEST_ASSERT_FALSE(findings.ran.has(Probes::id(Probes::GAP_3000)));
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::DRAM_BIT, 0)));
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::KEYBOARD_REST, 0)));
}

namespace {

// A bus on which the ROM drives 0000-2FFF, something drives [first, end),
// and nothing else answers.
struct GapBus {
  GapBus(uint16_t from, uint16_t to) : first(from), end(to), pulled(0) {}
  uint8_t read(uint16_t address) {
    return address < 0x3000 || (address >= first && address < end) ? 0x5A : pulled;
  }
  void pull(uint8_t value) {
    pulled = value;
  }
  uint16_t first;
  uint16_t end;
  uint8_t pulled;
};

Findings decodingOf(GapBus bus, bool socketDAt3000) {
  Findings findings;
  findings.clear();
  Probes::probeDecoding(bus, findings, socketDAt3000);
  return findings;
}

}  // namespace

// A Japanese board has ROM socket D at 3000-33FF: the gap asked there is
// 3400-37DF, as a probe of its own. A ROM in socket D is no fault of it;
// something answering above it is.
void test_on_a_japanese_board_the_gap_asked_is_3400_to_37df() {
  const uint8_t gap3000 = Probes::id(Probes::GAP_3000);
  const uint8_t gap3400 = Probes::id(Probes::GAP_3400);
  const Findings socketD = decodingOf(GapBus(0x3000, 0x3400), true);
  TEST_ASSERT_TRUE(socketD.ran.has(gap3400));
  TEST_ASSERT_FALSE(socketD.failed.has(gap3400));
  TEST_ASSERT_FALSE(socketD.ran.has(gap3000));
  TEST_ASSERT_TRUE(decodingOf(GapBus(0x3400, 0x3800), true).failed.has(gap3400));
  // A US board asks 3000 to 37DF, as before: socket D there is a fault.
  const Findings us = decodingOf(GapBus(0x3000, 0x3400), false);
  TEST_ASSERT_TRUE(us.failed.has(gap3000));
  TEST_ASSERT_FALSE(us.ran.has(gap3400));
  TEST_ASSERT_TRUE(decodingOf(GapBus(0, 0), false).ran.has(gap3000));
  TEST_ASSERT_FALSE(decodingOf(GapBus(0, 0), false).failed.has(gap3000));
}

void test_a_chip_of_the_expansion_interface_fails_its_bank_and_bit() {
  BoardSim::ModelIMachine machine(BoardSim::Revision::G, true, true);
  answerInterrupts(machine);
  machine.board.removePart(checkedEiPart(machine, "Z13"));  // lower bank, bit 3
  const uint8_t expected[] = {Probes::id(Probes::DRAM_BIT, 8 + 3), 0xFF};
  assertFailedOnly(BoardSim::runProbes(machine, 3), expected, "EI Z13");
}

// ---------------------------------------------------------------------------
// The tests the operator takes part in: the keyboard, EI Writes
// ---------------------------------------------------------------------------

namespace {

// EI Writes alone, agreed to, with the loopback plug fitted.
template <typename Machine>
Findings eiWritesOn(Machine& machine) {
  Findings findings;
  findings.clear();
  BoardSim::probeEiWrites(machine, findings);
  return findings;
}

uint8_t floppy(Probes::EiFloppy probe) {
  return Probes::id(Probes::EI_FLOPPY, probe);
}

}  // namespace

// A row driver out (kb.Z1, rows A0, A1, A4, A5; TRS80_M1_Info, keyboard.md):
// its rows' keys never register, every column still has a key elsewhere.
void test_a_row_driver_out_fails_its_four_rows_and_nothing_else() {
  Machine machine;
  machine.board.removePart(checkedPart(machine.board, "Z1", machine.keyboard));
  const uint8_t expected[] = {Probes::id(Probes::KEY_ROW, 0), Probes::id(Probes::KEY_ROW, 1),
                              Probes::id(Probes::KEY_ROW, 4), Probes::id(Probes::KEY_ROW, 5), 0xFF};
  assertFailedOnly(BoardSim::runProbes(machine), expected, "kb.Z1 out");
}

// A column buffer out (kb.Z3: D0, D2, D3, D5): its columns read nothing that
// is driven, at rest too, and row 7 - SHIFT alone, in column 0 - with them.
void test_a_column_buffer_out_fails_its_columns_and_the_row_only_they_have() {
  Machine machine;
  machine.board.removePart(checkedPart(machine.board, "Z3", machine.keyboard));
  const uint8_t expected[] = {
      Probes::id(Probes::KEYBOARD_REST, 0), Probes::id(Probes::KEYBOARD_REST, 2),
      Probes::id(Probes::KEYBOARD_REST, 3), Probes::id(Probes::KEYBOARD_REST, 5),
      Probes::id(Probes::KEY_ROW, 7),       Probes::id(Probes::KEY_COLUMN, 0),
      Probes::id(Probes::KEY_COLUMN, 2),    Probes::id(Probes::KEY_COLUMN, 3),
      Probes::id(Probes::KEY_COLUMN, 5),    0xFF};
  assertFailedOnly(BoardSim::runProbes(machine), expected, "kb.Z3 out");
}

void test_a_healthy_interface_alone_passes_every_write_check() {
  BoardSim::EiMachine machine;
  const Findings findings = eiWritesOn(machine);
  const uint8_t none[] = {0xFF};
  assertFailedOnly(findings, none, "EI Writes, healthy");
  TEST_ASSERT_EQUAL_UINT8(Probes::EI_FLOPPY_COUNT, findings.ran.count());
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

// The drive-select latch out (Z47): no drive makes READY. Its outputs
// float high, Z46A sees no drive and says NOT READY: the controller is
// asked all the same, and the motor timer is not, with no drive to time.
void test_the_drive_latch_out_fails_the_four_drives_and_nothing_else() {
  BoardSim::EiMachine machine;
  machine.board.removePart(checkedEiPart(machine, "Z47"));
  const Findings findings = eiWritesOn(machine);
  const uint8_t expected[] = {floppy(Probes::FDC_DRIVE_0), floppy(Probes::FDC_DRIVE_1),
                              floppy(Probes::FDC_DRIVE_2), floppy(Probes::FDC_DRIVE_3), 0xFF};
  assertFailedOnly(findings, expected, "EI Z47 out");
  TEST_ASSERT_FALSE(findings.ran.has(floppy(Probes::FDC_MOTOR_HOLDS)));
  TEST_ASSERT_TRUE(findings.ran.has(floppy(Probes::FDC_LOW_BITS)));
}

// The motor one-shot out (Z33): its Q floats high, the latch is never
// cleared, and READY stays after the 5 s.
void test_the_motor_one_shot_out_fails_the_release_alone() {
  BoardSim::EiMachine machine;
  machine.board.removePart(checkedEiPart(machine, "Z33"));
  const uint8_t expected[] = {floppy(Probes::FDC_MOTOR_RELEASES), 0xFF};
  assertFailedOnly(eiWritesOn(machine), expected, "EI Z33 out");
}

// READY held high (Z46 pin 6): the controller says READY with no drive
// selected, and its registers are left alone - not one of them is written.
void test_ready_held_high_leaves_the_registers_alone() {
  BoardSim::EiMachine machine;
  machine.board.faultPin(checkedEiPart(machine, "Z46"), 6, PinFault::STUCK_HIGH);
  const Findings findings = eiWritesOn(machine);
  const uint8_t expected[] = {floppy(Probes::FDC_STATUS_DRIVEN), floppy(Probes::FDC_DRIVE_0),
                              floppy(Probes::FDC_DRIVE_1),       floppy(Probes::FDC_DRIVE_2),
                              floppy(Probes::FDC_DRIVE_3),       0xFF};
  assertFailedOnly(findings, expected, "EI Z46 pin 6 high");
  TEST_ASSERT_FALSE(findings.ran.has(floppy(Probes::FDC_LOW_BITS)));
  TEST_ASSERT_FALSE(findings.ran.has(floppy(Probes::FDC_WRITES_APART)));
}

// Z50's write direction never enabled (pin 1 high): bits 0-3 never reach
// the controller. Force Interrupt, D0, has none of them set and still
// arrives; the registers lose those bits, and with them the three apart.
void test_the_low_bits_buffer_not_writing_fails_the_low_bits() {
  BoardSim::EiMachine machine;
  machine.board.faultPin(checkedEiPart(machine, "Z50"), 1, PinFault::STUCK_HIGH);
  const uint8_t expected[] = {floppy(Probes::FDC_LOW_BITS), floppy(Probes::FDC_APART), 0xFF};
  assertFailedOnly(eiWritesOn(machine), expected, "EI Z50 pin 1 high");
}

// The printer's BUSY input held low (Z49 pin 10): what comes back on D7 -
// DATA1, written as D0 - is always 0.
void test_a_printer_status_line_held_fails_its_loopback_bit() {
  BoardSim::EiMachine machine;
  machine.board.faultPin(checkedEiPart(machine, "Z49"), 10, PinFault::STUCK_LOW);
  const uint8_t expected[] = {floppy(Probes::PRINTER_LOOP_0), 0xFF};
  assertFailedOnly(eiWritesOn(machine), expected, "EI Z49 pin 10 low");
}

// A11 not decoded for 37E0 (Z40 pin 13 low): a read of 3FE0 answers the
// clock. The lines that are high in 37E0 are still decoded.
void test_a11_not_decoded_fails_the_high_lines_probe() {
  BoardSim::EiMachine machine;
  machine.board.faultPin(checkedEiPart(machine, "Z40"), 13, PinFault::STUCK_LOW);
  const Findings findings = BoardSim::runEiProbes(machine);
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_HIGH_LINES)));
  TEST_ASSERT_FALSE(findings.failed.has(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_DECODED)));
  TEST_ASSERT_FALSE(findings.failed.has(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_KEPT)));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_groups_add_up_to_the_count);
  RUN_TEST(test_a_probe_number_gives_back_its_group_and_index);
  RUN_TEST(test_a_set_keeps_what_is_put_in);
  RUN_TEST(test_a_healthy_rev_g_fails_no_probe);
  RUN_TEST(test_a_healthy_rev_g_with_expansion_interface_fails_no_probe);
  RUN_TEST(test_the_quick_probes_leave_memory_and_mode_as_they_found_them);
  RUN_TEST(test_with_test_held_low_by_something_else_only_that_is_found);
  RUN_TEST(test_the_lines_the_bus_is_not_run_with_are_each_found_held);
  RUN_TEST(test_a_dram_output_that_drives_nothing_fails_its_bit_and_nothing_else);
  RUN_TEST(test_a_dram_output_shorted_low_takes_the_rom_with_it);
  RUN_TEST(test_a_video_ram_chip_out_fails_its_bit_and_nothing_else);
  RUN_TEST(test_a_key_held_down_fails_its_column_and_nothing_else);
  RUN_TEST(test_an_address_line_open_at_one_dram_fails_that_chips_bit);
  RUN_TEST(test_a_dead_multiplexer_output_fails_every_bit_of_the_dram_and_nothing_else);
  RUN_TEST(test_a_data_line_shorted_to_ground_is_seen_by_the_bus_check_and_by_all_that_use_it);
  RUN_TEST(test_two_data_lines_shorted_to_each_other_fail_both_bits);
  RUN_TEST(test_the_gate_that_makes_video_bit_6_fails_that_probe_alone);
  RUN_TEST(test_a_rom_out_of_its_socket_fails_its_areas_and_is_still_driven);
  RUN_TEST(test_with_the_decoder_dead_the_gap_is_not_asked_about);
  RUN_TEST(test_on_a_japanese_board_the_gap_asked_is_3400_to_37df);
  RUN_TEST(test_a_chip_of_the_expansion_interface_fails_its_bank_and_bit);
  RUN_TEST(test_a_row_driver_out_fails_its_four_rows_and_nothing_else);
  RUN_TEST(test_a_column_buffer_out_fails_its_columns_and_the_row_only_they_have);
  RUN_TEST(test_a_healthy_interface_alone_passes_every_write_check);
  RUN_TEST(test_the_drive_latch_out_fails_the_four_drives_and_nothing_else);
  RUN_TEST(test_the_motor_one_shot_out_fails_the_release_alone);
  RUN_TEST(test_ready_held_high_leaves_the_registers_alone);
  RUN_TEST(test_the_low_bits_buffer_not_writing_fails_the_low_bits);
  RUN_TEST(test_a_printer_status_line_held_fails_its_loopback_bit);
  RUN_TEST(test_a11_not_decoded_fails_the_high_lines_probe);
  return UNITY_END();
}
