// ProbeEvidence.h: what each test's result says in probes, and what it
// does not say.
#include <stdint.h>
#include <unity.h>

#include "ProbeEvidence.h"

using Probes::Findings;

void setUp() {}
void tearDown() {}

namespace {

Findings none() {
  Findings findings;
  findings.clear();
  return findings;
}

bool passed(const Findings& findings, Probes::Group group, uint8_t index = 0) {
  const uint8_t probe = Probes::id(group, index);
  return findings.ran.has(probe) && !findings.failed.has(probe);
}

bool failed(const Findings& findings, Probes::Group group, uint8_t index = 0) {
  return findings.failed.has(Probes::id(group, index));
}

bool ran(const Findings& findings, Probes::Group group, uint8_t index = 0) {
  return findings.ran.has(Probes::id(group, index));
}

}  // namespace

// ---------------------------------------------------------------------------
// The bus check
// ---------------------------------------------------------------------------

void test_a_clean_bus_check_passes_every_line_it_judges() {
  const ProbeEvidence::BusCheck clean = {0, 0, 0, 0, 0, 0, false, false, true};
  Findings findings = none();
  ProbeEvidence::ofBusCheck(clean, false, findings);
  // 8 + 8 data, 16 + 16 address, 7 + 7 control, and TEST*, WAIT*, INT_ACK*, INT*.
  TEST_ASSERT_EQUAL_UINT8(66, findings.ran.count());
  TEST_ASSERT_TRUE(findings.failed.empty());
  // The two it asks at other moments are not in it.
  TEST_ASSERT_FALSE(ran(findings, Probes::OTHER_LINE, Probes::TEST_NOT_LOW));
  TEST_ASSERT_FALSE(ran(findings, Probes::OTHER_LINE, Probes::SYS_RES_NOT_LOW));
}

void test_each_stuck_line_fails_its_own_probe() {
  ProbeEvidence::BusCheck found = {0, 0, 0, 0, 0, 0, false, false, true};
  found.dataLow = 0x08;        // D3
  found.dataHigh = 0x80;       // D7
  found.addressHigh = 0x8000;  // A15
  found.addressLow = 0x0101;   // A0, A8
  found.controlHigh = 0x0001;  // RAS*
  found.controlLow = 0x0040;   // OUT*
  Findings findings = none();
  ProbeEvidence::ofBusCheck(found, false, findings);
  TEST_ASSERT_TRUE(failed(findings, Probes::DATA_NOT_LOW, 3));
  TEST_ASSERT_TRUE(failed(findings, Probes::DATA_NOT_HIGH, 7));
  TEST_ASSERT_TRUE(failed(findings, Probes::ADDRESS_NOT_HIGH, 15));
  TEST_ASSERT_TRUE(failed(findings, Probes::ADDRESS_NOT_LOW, 0));
  TEST_ASSERT_TRUE(failed(findings, Probes::ADDRESS_NOT_LOW, 8));
  TEST_ASSERT_TRUE(failed(findings, Probes::CONTROL_NOT_HIGH, 0));
  TEST_ASSERT_TRUE(failed(findings, Probes::CONTROL_NOT_LOW, 6));
  TEST_ASSERT_EQUAL_UINT8(7, findings.failed.count());
  TEST_ASSERT_TRUE(passed(findings, Probes::DATA_NOT_HIGH, 3));  // low is not high
}

void test_the_lines_the_bus_is_not_run_with() {
  ProbeEvidence::BusCheck found = {0, 0, 0, 0, 0, 0, false, false, true};
  found.controlHigh = (uint16_t)(1U << ProbeEvidence::TEST_BIT);
  found.controlLow = (uint16_t)(1U << ProbeEvidence::WAIT_BIT);
  found.intAckLow = true;
  Findings findings = none();
  ProbeEvidence::ofBusCheck(found, false, findings);
  TEST_ASSERT_TRUE(failed(findings, Probes::OTHER_LINE, Probes::TEST_NOT_HIGH));
  TEST_ASSERT_TRUE(failed(findings, Probes::OTHER_LINE, Probes::WAIT_NOT_LOW));
  TEST_ASSERT_TRUE(failed(findings, Probes::OTHER_LINE, Probes::INT_ACK_NOT_LOW));
  // Those bits are not strobes of the bus: no strobe failed.
  for (uint8_t line = 0; line < ProbeEvidence::BUS_CONTROL_LINES; line++) {
    TEST_ASSERT_TRUE(passed(findings, Probes::CONTROL_NOT_HIGH, line));
    TEST_ASSERT_TRUE(passed(findings, Probes::CONTROL_NOT_LOW, line));
  }
}

void test_intak_is_not_judged_where_nothing_drives_it() {
  // An Expansion Interface alone: the line floats, and low says nothing.
  ProbeEvidence::BusCheck found = {0, 0, 0, 0, 0, 0, false, true, false};
  Findings findings = none();
  ProbeEvidence::ofBusCheck(found, false, findings);
  TEST_ASSERT_FALSE(ran(findings, Probes::OTHER_LINE, Probes::INT_ACK_NOT_LOW));
  TEST_ASSERT_TRUE(findings.failed.empty());
}

void test_int_low_is_a_fault_only_where_nothing_may_ask() {
  ProbeEvidence::BusCheck found = {0, 0, 0, 0, 0, 0, true, false, true};
  Findings findings = none();
  ProbeEvidence::ofBusCheck(found, false, findings);  // an Expansion Interface may be there
  TEST_ASSERT_FALSE(ran(findings, Probes::OTHER_LINE, Probes::INT_NOT_LOW));
  findings = none();
  ProbeEvidence::ofBusCheck(found, true, findings);  // a Model I by itself
  TEST_ASSERT_TRUE(failed(findings, Probes::OTHER_LINE, Probes::INT_NOT_LOW));
  // High is a pass either way.
  found.intLow = false;
  findings = none();
  ProbeEvidence::ofBusCheck(found, false, findings);
  TEST_ASSERT_TRUE(passed(findings, Probes::OTHER_LINE, Probes::INT_NOT_LOW));
}

void test_test_and_reset_are_noted_where_they_are_asked() {
  Findings findings = none();
  ProbeEvidence::ofTestAtRest(true, findings);
  TEST_ASSERT_TRUE(failed(findings, Probes::OTHER_LINE, Probes::TEST_NOT_LOW));
  TEST_ASSERT_EQUAL_UINT8(1, findings.ran.count());
  findings = none();
  ProbeEvidence::ofTestAtRest(false, findings);
  ProbeEvidence::ofSysRes(false, findings);
  TEST_ASSERT_TRUE(passed(findings, Probes::OTHER_LINE, Probes::TEST_NOT_LOW));
  TEST_ASSERT_TRUE(passed(findings, Probes::OTHER_LINE, Probes::SYS_RES_NOT_LOW));
  findings = none();
  ProbeEvidence::ofSysRes(true, findings);
  TEST_ASSERT_TRUE(failed(findings, Probes::OTHER_LINE, Probes::SYS_RES_NOT_LOW));
}

void test_test_released_is_noted_as_the_run_saw_it() {
  // LOW on every sample once the harness let go: the line is held LOW, and
  // what holds it is suspected - not cleared.
  Findings findings = none();
  ProbeEvidence::ofTestReleased(TestOutcome::FAIL, findings);
  TEST_ASSERT_TRUE(failed(findings, Probes::OTHER_LINE, Probes::TEST_NOT_LOW));
  TEST_ASSERT_EQUAL_UINT8(1, findings.ran.count());
  // HIGH every time: released.
  findings = none();
  ProbeEvidence::ofTestReleased(TestOutcome::PASS, findings);
  TEST_ASSERT_TRUE(passed(findings, Probes::OTHER_LINE, Probes::TEST_NOT_LOW));
  TEST_ASSERT_EQUAL_UINT8(1, findings.ran.count());
  // Both levels: nothing pulls it up, which shows neither. Not noted.
  findings = none();
  ProbeEvidence::ofTestReleased(TestOutcome::INCONCLUSIVE, findings);
  TEST_ASSERT_FALSE(ran(findings, Probes::OTHER_LINE, Probes::TEST_NOT_LOW));
  TEST_ASSERT_EQUAL_UINT8(0, findings.ran.count());
}

// ---------------------------------------------------------------------------
// The RAM tests
// ---------------------------------------------------------------------------

void test_a_whole_suite_passes_the_bits_without_errors() {
  Findings findings = none();
  ProbeEvidence::ofRamBank(Probes::DRAM_BIT, 0, 0xFF, 0x08, true, findings);
  TEST_ASSERT_TRUE(failed(findings, Probes::DRAM_BIT, 3));
  TEST_ASSERT_TRUE(passed(findings, Probes::DRAM_BIT, 2));
  TEST_ASSERT_EQUAL_UINT8(8, findings.ran.count());
}

void test_the_second_bank_is_the_second_banks_probes() {
  Findings findings = none();
  ProbeEvidence::ofRamBank(Probes::DRAM_BIT, 1, 0xFF, 0x01, true, findings);
  TEST_ASSERT_TRUE(failed(findings, Probes::DRAM_BIT, 8));
  TEST_ASSERT_FALSE(ran(findings, Probes::DRAM_BIT, 0));
}

void test_one_algorithm_alone_fails_bits_and_passes_none() {
  Findings findings = none();
  ProbeEvidence::ofRamBank(Probes::DRAM_BIT, 0, 0xFF, 0x08, false, findings);
  TEST_ASSERT_TRUE(failed(findings, Probes::DRAM_BIT, 3));
  TEST_ASSERT_EQUAL_UINT8(1, findings.ran.count());
  findings = none();
  ProbeEvidence::ofRamBank(Probes::DRAM_BIT, 0, 0xFF, 0x00, false, findings);
  TEST_ASSERT_TRUE(findings.ran.empty());
}

void test_a_bit_that_was_not_tested_says_nothing() {
  // Video RAM of a stock board: bit 6 is not memory and is left out.
  Findings findings = none();
  ProbeEvidence::ofRamBank(Probes::VIDEO_BIT, 0, 0xBF, 0x00, true, findings);
  TEST_ASSERT_FALSE(ran(findings, Probes::VIDEO_BIT, 6));
  TEST_ASSERT_TRUE(passed(findings, Probes::VIDEO_BIT, 5));
  TEST_ASSERT_EQUAL_UINT8(7, findings.ran.count());
}

// ---------------------------------------------------------------------------
// The ROMs
// ---------------------------------------------------------------------------

void test_a_known_set_passes_its_areas() {
  const uint16_t level2[3] = {0xB078, 0xDA45, 0x4006};  // Level II 1.3
  Findings findings = none();
  ProbeEvidence::ofRom(level2, findings);
  TEST_ASSERT_TRUE(passed(findings, Probes::ROM_AREA, 0));
  TEST_ASSERT_TRUE(passed(findings, Probes::ROM_AREA, 1));
  TEST_ASSERT_TRUE(passed(findings, Probes::ROM_AREA, 2));
}

void test_one_area_wrong_among_known_ones_fails() {
  const uint16_t badC[3] = {0xB078, 0xDA45, 0x1234};
  Findings findings = none();
  ProbeEvidence::ofRom(badC, findings);
  TEST_ASSERT_TRUE(passed(findings, Probes::ROM_AREA, 0));
  TEST_ASSERT_TRUE(passed(findings, Probes::ROM_AREA, 1));
  TEST_ASSERT_TRUE(failed(findings, Probes::ROM_AREA, 2));

  // A wrong while B and C are those of Level II 1.3 - and of its lower-case
  // patch, which differs in A only. It matches neither.
  const uint16_t badA[3] = {0x1234, 0xDA45, 0x4006};
  findings = none();
  ProbeEvidence::ofRom(badA, findings);
  TEST_ASSERT_TRUE(failed(findings, Probes::ROM_AREA, 0));
  TEST_ASSERT_TRUE(passed(findings, Probes::ROM_AREA, 1));
  TEST_ASSERT_TRUE(passed(findings, Probes::ROM_AREA, 2));
}

void test_an_area_that_fits_one_of_several_sets_passes() {
  // A and B are those of Level II 1.1a, 1.1b and 1.2; C says which.
  const uint16_t level2v12[3] = {0xAE60, 0xDA45, 0x40BA};
  Findings findings = none();
  ProbeEvidence::ofRom(level2v12, findings);
  TEST_ASSERT_TRUE(findings.failed.empty());
  TEST_ASSERT_EQUAL_UINT8(3, findings.ran.count());
}

void test_roms_nobody_knows_are_not_judged() {
  const uint16_t unknown[3] = {0x1111, 0x2222, 0x3333};
  Findings findings = none();
  ProbeEvidence::ofRom(unknown, findings);
  TEST_ASSERT_TRUE(findings.ran.empty());
  // Nothing answering: every area the same sum.
  const uint16_t silent[3] = {0xF000, 0xF000, 0xF000};
  ProbeEvidence::ofRom(silent, findings);
  TEST_ASSERT_TRUE(findings.ran.empty());
}

// Level I 1.0, 4K: area A is a known set's, B and C are not asked. ROM
// Detection names it from the same sums: since library 2.2.0 a 0 for B in
// its table stands for any checksum (TODO.md, "For the library").
void test_a_4k_rom_is_not_asked_for_areas_it_does_not_have() {
  const uint16_t level1[3] = {0xF6CE, 0xF000, 0xF000};
  Findings findings = none();
  ProbeEvidence::ofRom(level1, findings);
  TEST_ASSERT_TRUE(passed(findings, Probes::ROM_AREA, 0));
  TEST_ASSERT_FALSE(ran(findings, Probes::ROM_AREA, 1));
  TEST_ASSERT_FALSE(ran(findings, Probes::ROM_AREA, 2));
}

// ---------------------------------------------------------------------------
// The Expansion Interface
// ---------------------------------------------------------------------------

namespace {

uint8_t ei(Probes::EiProbe probe) {
  return Probes::id(Probes::EI_CHECK, probe);
}

// What the EI Check finds where nothing is: the bit reads what the
// pull-ups say, INT* never moves - and is "let go", as an empty cable is.
Probes::Findings ofAnEmptyCable() {
  Probes::Findings findings;
  findings.clear();
  findings.note(ei(Probes::EI_TIMER_CLEARS), false);
  findings.note(ei(Probes::EI_TIMER_SETS), false);
  findings.note(ei(Probes::EI_TIMER_MIRROR), false);
  findings.note(ei(Probes::EI_INT_FOLLOWS), false);
  findings.note(ei(Probes::EI_INT_RELEASED), true);
  findings.note(ei(Probes::EI_TIMER_RATE), false);
  return findings;
}

bool silent(const Probes::Findings& findings) {
  Probes::Set passed = findings.ran;
  for (uint8_t i = 0; i < Probes::Set::BYTES; i++) {
    passed.bits[i] = (uint8_t)(passed.bits[i] & ~findings.failed.bits[i]);
  }
  return ProbeEvidence::interfaceSilent(passed, findings.failed);
}

}  // namespace

void test_an_interface_that_gives_no_sign_of_itself_is_silent() {
  TEST_ASSERT_TRUE(silent(ofAnEmptyCable()));
}

void test_an_interface_that_was_not_asked_is_not_silent() {
  Probes::Findings findings;
  findings.clear();
  TEST_ASSERT_FALSE(silent(findings));
  // Nor one of which only the bus check has spoken.
  findings.note(Probes::id(Probes::DATA_NOT_LOW, 3), true);
  TEST_ASSERT_FALSE(silent(findings));
}

void test_any_sign_of_an_interface_ends_the_silence() {
  // The bit clears: a buffer drove a 0 against the pull-ups.
  Probes::Findings findings = ofAnEmptyCable();
  findings.failed.clear();
  findings.note(ei(Probes::EI_TIMER_SETS), false);
  findings.note(ei(Probes::EI_INT_FOLLOWS), false);
  findings.note(ei(Probes::EI_TIMER_RATE), false);
  TEST_ASSERT_FALSE(silent(findings));

  // INT* asks, though the bit is dead: the clock runs.
  findings = ofAnEmptyCable();
  findings.failed.clear();
  findings.note(ei(Probes::EI_TIMER_CLEARS), false);
  findings.note(ei(Probes::EI_TIMER_SETS), false);
  TEST_ASSERT_FALSE(silent(findings));

  // One bit of its memory keeps what is written.
  findings = ofAnEmptyCable();
  findings.note(Probes::id(Probes::DRAM_BIT, 8 + 5), true);
  TEST_ASSERT_FALSE(silent(findings));
  // The main board's memory says nothing about the interface.
  findings = ofAnEmptyCable();
  findings.note(Probes::id(Probes::DRAM_BIT, 5), true);
  TEST_ASSERT_TRUE(silent(findings));
}

// ---------------------------------------------------------------------------
// What a table can take on this board
// ---------------------------------------------------------------------------

namespace {

Probes::Findings quickProbes() {
  Probes::Findings findings;
  findings.clear();
  findings.note(Probes::id(Probes::GAP_3000), false);
  for (uint8_t bit = 0; bit < 8; bit++) {
    findings.note(Probes::id(Probes::VIDEO_BIT, bit), bit != 6);
  }
  return findings;
}

}  // namespace

// ROM socket D of a Japanese board is at 3000: something answering there is
// not a fault, and the gap is not noted.
void test_the_gap_at_3000_is_not_noted_on_a_japanese_board() {
  Probes::Findings findings = quickProbes();
  ProbeEvidence::keepForBoard(BoardRevision::REV_TEC_10, false, findings);
  TEST_ASSERT_FALSE(findings.ran.has(Probes::id(Probes::GAP_3000)));
  TEST_ASSERT_FALSE(findings.failed.has(Probes::id(Probes::GAP_3000)));
  // Bit 6 is memory there and no table says otherwise: kept.
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::VIDEO_BIT, 6)));

  Probes::Findings us = quickProbes();
  ProbeEvidence::keepForBoard(BoardRevision::REV_G, false, us);
  TEST_ASSERT_TRUE(us.failed.has(Probes::id(Probes::GAP_3000)));
}

// A Japanese board's 4.7k pack holds D0-D7 high, and the pull-ups cannot take
// a line it holds low: the bus check finds every data line held high, and
// the ROM's place and the gap at 3400 both read as driven. None of that is
// kept there; what the lines do otherwise is. On a US board, or one not set,
// all of it is kept.
void test_what_the_pull_up_pack_decides_is_not_kept_on_a_japanese_board() {
  Probes::Findings findings;
  findings.clear();
  findings.noteBits(Probes::DATA_NOT_HIGH, 0, 0xFF, 0xFF);
  findings.noteBits(Probes::DATA_NOT_LOW, 0, 0xFF, 0x00);
  findings.note(Probes::id(Probes::ROM_DRIVEN), true);
  findings.note(Probes::id(Probes::GAP_3400), false);
  findings.note(Probes::id(Probes::MODE_LATCH), true);
  const Probes::Findings asFound = findings;

  ProbeEvidence::keepForBoard(BoardRevision::REV_TEC_20, false, findings);
  for (uint8_t line = 0; line < 8; line++) {
    TEST_ASSERT_FALSE(findings.ran.has(Probes::id(Probes::DATA_NOT_HIGH, line)));
    TEST_ASSERT_FALSE(findings.failed.has(Probes::id(Probes::DATA_NOT_HIGH, line)));
    TEST_ASSERT_TRUE(findings.ran.has(Probes::id(Probes::DATA_NOT_LOW, line)));
  }
  TEST_ASSERT_FALSE(findings.ran.has(Probes::id(Probes::ROM_DRIVEN)));
  TEST_ASSERT_FALSE(findings.ran.has(Probes::id(Probes::GAP_3400)));
  TEST_ASSERT_FALSE(findings.failed.has(Probes::id(Probes::GAP_3400)));
  TEST_ASSERT_TRUE(findings.ran.has(Probes::id(Probes::MODE_LATCH)));
  TEST_ASSERT_EQUAL_UINT8(9, findings.ran.count());
  TEST_ASSERT_TRUE(findings.failed.empty());

  const BoardRevision others[] = {BoardRevision::UNKNOWN, BoardRevision::REV_A,
                                  BoardRevision::REV_G};
  for (uint8_t i = 0; i < 3; i++) {
    Probes::Findings us = asFound;
    ProbeEvidence::keepForBoard(others[i], false, us);
    TEST_ASSERT_TRUE(us.ran == asFound.ran);
    TEST_ASSERT_TRUE(us.failed == asFound.failed);
  }
}

// The tables are made with bit 6 made by a gate. With the lower-case
// modification it is a chip no table has, and the gate would be suspected
// for it: the bit is not handed on, and nothing else is touched.
void test_the_lower_case_chip_bit_is_not_judged_by_a_stock_table() {
  Probes::Findings findings = quickProbes();
  ProbeEvidence::keepForBoard(BoardRevision::REV_G, true, findings);
  TEST_ASSERT_FALSE(findings.ran.has(Probes::id(Probes::VIDEO_BIT, 6)));
  TEST_ASSERT_FALSE(findings.failed.has(Probes::id(Probes::VIDEO_BIT, 6)));
  TEST_ASSERT_TRUE(findings.ran.has(Probes::id(Probes::VIDEO_BIT, 5)));
  TEST_ASSERT_TRUE(findings.ran.has(Probes::id(Probes::VIDEO_BIT, 7)));
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::GAP_3000)));

  Probes::Findings stock = quickProbes();
  ProbeEvidence::keepForBoard(BoardRevision::REV_G, false, stock);
  TEST_ASSERT_TRUE(stock.failed.has(Probes::id(Probes::VIDEO_BIT, 6)));
}

// ---------------------------------------------------------------------------
// A machine that does not answer
// ---------------------------------------------------------------------------

namespace {

// Every sign a machine gives failed - the ROM's place, port FF, each bit of
// video RAM and of the first bank of DRAM - but `left`, which never ran.
void everySignBut(uint8_t left, Probes::Set& passed, Probes::Set& failed) {
  Probes::Findings off;
  off.clear();
  off.note(Probes::id(Probes::ROM_DRIVEN), false);
  off.note(Probes::id(Probes::MODE_LATCH), false);
  off.noteBits(Probes::VIDEO_BIT, 0, 0xFF, 0xFF);
  off.noteBits(Probes::DRAM_BIT, 0, 0xFF, 0xFF);
  passed.clear();
  failed = off.failed;
  failed.bits[left >> 3] = (uint8_t)(failed.bits[left >> 3] & ~(1 << (left & 7)));
}

}  // namespace

// With the lower-case modification set, a US board's bit 6 of video RAM is
// not kept: it never runs. A machine that is off is still one where nothing
// answers, and one that answered since says so. So with the ROM's place on a
// Japanese board, which its pull-up pack drives. Port FF and the first bank
// of DRAM are kept on every board: where one of them did not run, nothing is
// said.
void test_a_sign_this_board_does_not_keep_is_not_asked_for() {
  Probes::Set passed;
  Probes::Set failed;
  everySignBut(Probes::id(Probes::VIDEO_BIT, 6), passed, failed);
  TEST_ASSERT_TRUE(ProbeEvidence::nothingAnswers(passed, failed));
  TEST_ASSERT_FALSE(ProbeEvidence::answeredSince(passed, failed));

  passed.add(Probes::id(Probes::VIDEO_BIT, 6));
  TEST_ASSERT_FALSE(ProbeEvidence::nothingAnswers(passed, failed));
  TEST_ASSERT_FALSE(ProbeEvidence::answeredSince(passed, failed));

  // Everything failed once and passed since, bit 6 never asked.
  everySignBut(Probes::id(Probes::VIDEO_BIT, 6), passed, failed);
  passed = failed;
  TEST_ASSERT_FALSE(ProbeEvidence::nothingAnswers(passed, failed));
  TEST_ASSERT_TRUE(ProbeEvidence::answeredSince(passed, failed));

  everySignBut(Probes::id(Probes::ROM_DRIVEN), passed, failed);
  TEST_ASSERT_TRUE(ProbeEvidence::nothingAnswers(passed, failed));

  everySignBut(Probes::id(Probes::MODE_LATCH), passed, failed);
  TEST_ASSERT_FALSE(ProbeEvidence::nothingAnswers(passed, failed));
  TEST_ASSERT_FALSE(ProbeEvidence::answeredSince(passed, failed));
  everySignBut(Probes::id(Probes::DRAM_BIT, 3), passed, failed);
  TEST_ASSERT_FALSE(ProbeEvidence::nothingAnswers(passed, failed));
  everySignBut(Probes::id(Probes::VIDEO_BIT, 5), passed, failed);
  TEST_ASSERT_FALSE(ProbeEvidence::nothingAnswers(passed, failed));
}

// What a board set one way kept and is no fact of the board as it is set
// now goes: a GAP_3000 failure the start recorded with Board Rev Unknown,
// on a board then set to TEC 20, and with it the data lines its pack holds
// and the ROM's place; bit 6 of video RAM when the lower-case modification
// is set on a Rev G, and nothing without it. Every other probe stays.
void test_what_was_kept_under_another_setting_goes_with_it() {
  Probes::Findings start;
  start.clear();
  start.noteBits(Probes::DATA_NOT_HIGH, 0, 0xFF, 0xFF);
  start.noteBits(Probes::DATA_NOT_LOW, 0, 0xFF, 0x00);
  start.note(Probes::id(Probes::ROM_DRIVEN), true);
  start.note(Probes::id(Probes::GAP_3000), false);
  start.noteBits(Probes::VIDEO_BIT, 0, 0xFF, 0x40);
  start.note(Probes::id(Probes::MODE_LATCH), true);
  Probes::Set passed = start.ran;
  passed.remove(start.failed);
  Probes::Set failed = start.failed;

  Probes::Set japanesePassed = passed;
  Probes::Set japaneseFailed = failed;
  TEST_ASSERT_EQUAL_UINT8(10, ProbeEvidence::forgetForBoard(BoardRevision::REV_TEC_20, false,
                                                            japanesePassed, japaneseFailed));
  TEST_ASSERT_FALSE(japaneseFailed.has(Probes::id(Probes::GAP_3000)));
  TEST_ASSERT_FALSE(japanesePassed.has(Probes::id(Probes::ROM_DRIVEN)));
  for (uint8_t line = 0; line < 8; line++) {
    TEST_ASSERT_FALSE(japaneseFailed.has(Probes::id(Probes::DATA_NOT_HIGH, line)));
    TEST_ASSERT_TRUE(japanesePassed.has(Probes::id(Probes::DATA_NOT_LOW, line)));
  }
  // Bit 6 is memory there, and it failed: kept.
  TEST_ASSERT_TRUE(japaneseFailed.has(Probes::id(Probes::VIDEO_BIT, 6)));
  TEST_ASSERT_EQUAL_UINT8(1, japaneseFailed.count());
  // Asked again, nothing more goes.
  TEST_ASSERT_EQUAL_UINT8(0, ProbeEvidence::forgetForBoard(BoardRevision::REV_TEC_50, false,
                                                           japanesePassed, japaneseFailed));

  Probes::Set lowerPassed = passed;
  Probes::Set lowerFailed = failed;
  TEST_ASSERT_EQUAL_UINT8(
      1, ProbeEvidence::forgetForBoard(BoardRevision::REV_G, true, lowerPassed, lowerFailed));
  TEST_ASSERT_FALSE(lowerFailed.has(Probes::id(Probes::VIDEO_BIT, 6)));
  TEST_ASSERT_TRUE(lowerFailed.has(Probes::id(Probes::GAP_3000)));
  TEST_ASSERT_TRUE(lowerPassed.has(Probes::id(Probes::VIDEO_BIT, 5)));

  Probes::Set stockPassed = passed;
  Probes::Set stockFailed = failed;
  TEST_ASSERT_EQUAL_UINT8(
      0, ProbeEvidence::forgetForBoard(BoardRevision::REV_G, false, stockPassed, stockFailed));
  TEST_ASSERT_TRUE(stockPassed == passed);
  TEST_ASSERT_TRUE(stockFailed == failed);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_clean_bus_check_passes_every_line_it_judges);
  RUN_TEST(test_each_stuck_line_fails_its_own_probe);
  RUN_TEST(test_the_lines_the_bus_is_not_run_with);
  RUN_TEST(test_intak_is_not_judged_where_nothing_drives_it);
  RUN_TEST(test_int_low_is_a_fault_only_where_nothing_may_ask);
  RUN_TEST(test_test_and_reset_are_noted_where_they_are_asked);
  RUN_TEST(test_test_released_is_noted_as_the_run_saw_it);
  RUN_TEST(test_a_whole_suite_passes_the_bits_without_errors);
  RUN_TEST(test_the_second_bank_is_the_second_banks_probes);
  RUN_TEST(test_one_algorithm_alone_fails_bits_and_passes_none);
  RUN_TEST(test_a_bit_that_was_not_tested_says_nothing);
  RUN_TEST(test_a_known_set_passes_its_areas);
  RUN_TEST(test_one_area_wrong_among_known_ones_fails);
  RUN_TEST(test_an_area_that_fits_one_of_several_sets_passes);
  RUN_TEST(test_roms_nobody_knows_are_not_judged);
  RUN_TEST(test_a_4k_rom_is_not_asked_for_areas_it_does_not_have);
  RUN_TEST(test_an_interface_that_gives_no_sign_of_itself_is_silent);
  RUN_TEST(test_an_interface_that_was_not_asked_is_not_silent);
  RUN_TEST(test_any_sign_of_an_interface_ends_the_silence);
  RUN_TEST(test_the_gap_at_3000_is_not_noted_on_a_japanese_board);
  RUN_TEST(test_what_the_pull_up_pack_decides_is_not_kept_on_a_japanese_board);
  RUN_TEST(test_the_lower_case_chip_bit_is_not_judged_by_a_stock_table);
  RUN_TEST(test_a_sign_this_board_does_not_keep_is_not_asked_for);
  RUN_TEST(test_what_was_kept_under_another_setting_goes_with_it);
  return UNITY_END();
}
