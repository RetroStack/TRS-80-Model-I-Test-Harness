// SwapCheck.h: which part a suspect changes places with, and what the tests
// say afterwards. The rules first - on the three fault tables and on sets of
// probes - then all of it on the model of a Rev G: a fault is put on a chip,
// the probes run, the chip "changes places" (the same fault on the partner's
// socket instead), the probes run again.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include <vector>

#include "DiagnosisKit.h"
#include "LedgerRead.h"
#include "PartLookup.h"
#include "SwapCheck.h"
#include "boardsim/FaultCheck.h"
#include "boardsim/ProbeRun.h"
#include "dictionaries/DictionaryEi.h"
#include "dictionaries/DictionaryRevG.h"
#include "dictionaries/DictionaryRevGEi.h"

using Diagnosis::Evidence;
using Diagnosis::PartState;
using DiagnosisKit::EI;
using DiagnosisKit::PAIR;
using DiagnosisKit::partIndex;
using DiagnosisKit::REV_G;
using FaultDictionary::Dictionary;
using PartLookup::checkedPart;
using SwapCheck::Outcome;
using SwapCheck::Swap;

void setUp() {}
void tearDown() {}

namespace {

const Dictionary* const TABLES[] = {&REV_G, &EI, &PAIR};

const uint16_t BUS = SwapCheck::bitOf(TestArea::BUS_CHECK);
const uint16_t DETECTION = SwapCheck::bitOf(TestArea::DETECTION);
const uint16_t ROM = SwapCheck::bitOf(TestArea::ROM);
const uint16_t DRAM_SUITE = SwapCheck::bitOf(TestArea::DRAM);
const uint16_t QUICK = (uint16_t)(BUS | DETECTION | ROM);

void valueOf(const Dictionary& dictionary, uint8_t index, char* value) {
  FaultDictionary::Part part;
  FaultDictionary::partAt(dictionary, index, part);
  FaultDictionary::valueOf(dictionary, part, value, SwapCheck::VALUE_SIZE);
}

// Every part in one state.
void fill(uint8_t* states, PartState state) {
  memset(states, (uint8_t)state, 255);
}

// The states the ledger gives the parts for some evidence.
void statesOf(const Dictionary& dictionary, const Evidence& evidence, uint8_t* states) {
  Ledger::Judged judged;
  Ledger::judgeLedger(dictionary, evidence, judged);
  memcpy(states, judged.states, dictionary.partCount);
}

uint8_t dramBit(uint8_t bit) {
  return Probes::id(Probes::DRAM_BIT, bit);
}

// Evidence in which these probes have passed, but for the ones that failed.
Evidence evidenceOf(const uint8_t* ran, uint8_t ranCount, const uint8_t* failed,
                    uint8_t failedCount) {
  Evidence evidence;
  evidence.clear();
  for (uint8_t i = 0; i < ranCount; i++) {
    bool fails = false;
    for (uint8_t f = 0; f < failedCount; f++) {
      fails = fails || failed[f] == ran[i];
    }
    evidence.note(ran[i], !fails);
  }
  return evidence;
}

// A swap begun on some evidence. The parts do not matter to the rules that
// work on sets.
Swap begun(const Evidence& before, uint16_t areasFailed) {
  Swap swap;
  swap.clear();
  swap.begin(1, 2, before, areasFailed, false);
  return swap;
}

}  // namespace

// ---------------------------------------------------------------------------
// Which parts change places
// ---------------------------------------------------------------------------

void test_only_an_ic_with_a_value_that_is_not_programmed_changes_places() {
  // Everything tested good: the most that could ever be offered.
  uint8_t states[255];
  fill(states, PartState::TESTED_GOOD);
  for (uint8_t t = 0; t < 3; t++) {
    const Dictionary& table = *TABLES[t];
    for (uint8_t i = 0; i < table.partCount; i++) {
      FaultDictionary::Part part;
      FaultDictionary::partAt(table, i, part);
      char value[SwapCheck::VALUE_SIZE];
      valueOf(table, i, value);
      const uint8_t partner = SwapCheck::partnerOf(table, states, i);
      if (part.ref[0] != 'Z' || value[0] == '\0' || strncmp(value, "23", 2) == 0 ||
          strcmp(value, "MCM6670") == 0) {
        TEST_ASSERT_EQUAL_MESSAGE(SwapCheck::NO_PART, partner, part.ref);
        continue;
      }
      if (partner == SwapCheck::NO_PART) {
        continue;  // the only one of its value on its board
      }
      FaultDictionary::Part other;
      FaultDictionary::partAt(table, partner, other);
      char otherValue[SwapCheck::VALUE_SIZE];
      valueOf(table, partner, otherValue);
      TEST_ASSERT_TRUE_MESSAGE(partner != i, part.ref);
      TEST_ASSERT_EQUAL_MESSAGE(part.board, other.board, part.ref);
      TEST_ASSERT_EQUAL_STRING_MESSAGE(value, otherValue, part.ref);
      TEST_ASSERT_EQUAL_MESSAGE('Z', other.ref[0], part.ref);
    }
  }
}

void test_the_straps_the_roms_and_the_character_generator_never_change_places() {
  uint8_t states[255];
  fill(states, PartState::TESTED_GOOD);
  // Z3 and Z71 are the two blocks of straps: a Z number, no value, and what
  // they strap is the memory map. Z33 and Z34 are the ROMs, Z29 the
  // character generator.
  static const char* const never[] = {"Z3", "Z71", "Z33", "Z34", "Z29"};
  for (uint8_t i = 0; i < 5; i++) {
    TEST_ASSERT_EQUAL_MESSAGE(SwapCheck::NO_PART,
                              SwapCheck::partnerOf(REV_G, states, partIndex(REV_G, never[i])),
                              never[i]);
    TEST_ASSERT_EQUAL_MESSAGE(SwapCheck::NO_PART,
                              SwapCheck::partnerOf(PAIR, states, partIndex(PAIR, never[i])),
                              never[i]);
  }
}

void test_the_types_that_change_places_are_the_ones_looked_at() {
  // Every value an IC of the three tables has, but for the ones excluded
  // above. A table computed anew with a type that is not here - another ROM,
  // say - fails this until somebody has said whether it may be swapped.
  static const char* const known[] = {
      "2102",    "4049B",   "4116",          "4518",    "7416",    "74C00",         "74C04",
      "74LS00",  "74LS02",  "74LS04",        "74LS05",  "74LS11",  "74LS123",       "74LS132",
      "74LS139", "74LS153", "74LS155",       "74LS156", "74LS157", "74LS166",       "74LS174",
      "74LS175", "74LS20",  "74LS240_Split", "74LS243", "74LS244", "74LS244_Split", "74LS273",
      "74LS30",  "74LS32",  "74LS367",       "74LS368", "74LS74",  "74LS90",        "74LS92",
      "74LS93",  "75452",   "DDU-4-7835",    "FD1771",  "LM3900",  "LM723C",        "MK4116",
      "Z80CPU"};
  for (uint8_t t = 0; t < 3; t++) {
    const Dictionary& table = *TABLES[t];
    for (uint8_t i = 0; i < table.partCount; i++) {
      FaultDictionary::Part part;
      FaultDictionary::partAt(table, i, part);
      char value[SwapCheck::VALUE_SIZE];
      valueOf(table, i, value);
      if (!SwapCheck::swappable(part, value)) {
        continue;
      }
      bool found = false;
      for (uint8_t k = 0; k < sizeof(known) / sizeof(known[0]); k++) {
        found = found || strcmp(known[k], value) == 0;
      }
      TEST_ASSERT_TRUE_MESSAGE(found, value);
    }
  }
}

void test_the_partner_is_tested_good_and_the_nearest_in_number() {
  uint8_t states[255];
  const uint8_t z19 = partIndex(REV_G, "Z19");

  // Nothing of its type is tested good: nobody to swap with.
  fill(states, PartState::NOT_TESTED);
  TEST_ASSERT_EQUAL(SwapCheck::NO_PART, SwapCheck::partnerOf(REV_G, states, z19));
  // Partly tested is not good enough: what was not asked may be the fault.
  fill(states, PartState::PARTLY_TESTED);
  TEST_ASSERT_EQUAL(SwapCheck::NO_PART, SwapCheck::partnerOf(REV_G, states, z19));

  // Z13 and Z20 are: Z20 is next to it.
  fill(states, PartState::NOT_TESTED);
  states[partIndex(REV_G, "Z13")] = (uint8_t)PartState::TESTED_GOOD;
  states[partIndex(REV_G, "Z20")] = (uint8_t)PartState::TESTED_GOOD;
  TEST_ASSERT_EQUAL(partIndex(REV_G, "Z20"), SwapCheck::partnerOf(REV_G, states, z19));
  // Z18 as well: as near as Z20, and the lower number.
  states[partIndex(REV_G, "Z18")] = (uint8_t)PartState::TESTED_GOOD;
  TEST_ASSERT_EQUAL(partIndex(REV_G, "Z18"), SwapCheck::partnerOf(REV_G, states, z19));
  // Another type that is tested good is no partner, however near.
  fill(states, PartState::NOT_TESTED);
  states[partIndex(REV_G, "Z21")] = (uint8_t)PartState::TESTED_GOOD;
  TEST_ASSERT_EQUAL(SwapCheck::NO_PART, SwapCheck::partnerOf(REV_G, states, z19));
}

void test_the_partner_is_on_the_same_board() {
  // Both boards have 74LS367s. With only the interface's tested good, a
  // suspect of the main board has nobody to swap with: the two boards have
  // a supply each, and the instruction is for one of them.
  uint8_t states[255];
  fill(states, PartState::NOT_TESTED);
  for (uint8_t i = 0; i < PAIR.partCount; i++) {
    FaultDictionary::Part part;
    FaultDictionary::partAt(PAIR, i, part);
    if (part.board == FaultDictionary::EXPANSION_INTERFACE) {
      states[i] = (uint8_t)PartState::TESTED_GOOD;
    }
  }
  TEST_ASSERT_EQUAL(SwapCheck::NO_PART, SwapCheck::partnerOf(PAIR, states, partIndex(PAIR, "Z68")));
  // A RAM chip of the interface has its neighbours there.
  const uint8_t ei13 = partIndex(PAIR, "Z13", FaultDictionary::EXPANSION_INTERFACE);
  TEST_ASSERT_EQUAL(partIndex(PAIR, "Z12", FaultDictionary::EXPANSION_INTERFACE),
                    SwapCheck::partnerOf(PAIR, states, ei13));
}

// ---------------------------------------------------------------------------
// What the tests say afterwards
// ---------------------------------------------------------------------------

void test_every_test_that_had_run_is_owed_again_the_quick_ones_first() {
  const uint8_t ran[] = {Probes::id(Probes::DATA_NOT_HIGH, 0), dramBit(3),
                         Probes::id(Probes::ROM_AREA, 0)};
  const uint8_t failed[] = {dramBit(3)};
  const Swap swap = begun(evidenceOf(ran, 3, failed, 1), DETECTION);
  Evidence since;
  since.clear();
  TEST_ASSERT_EQUAL((uint8_t)TestArea::BUS_CHECK, SwapCheck::runAgain(swap, since, 0));
  TEST_ASSERT_EQUAL((int)Outcome::WAITING, (int)SwapCheck::outcomeOf(swap, since, 0, false));

  since.note(Probes::id(Probes::DATA_NOT_HIGH, 0), true);
  TEST_ASSERT_EQUAL((uint8_t)TestArea::DETECTION, SwapCheck::runAgain(swap, since, BUS));
  since.note(dramBit(3), false);
  TEST_ASSERT_EQUAL((uint8_t)TestArea::ROM,
                    SwapCheck::runAgain(swap, since, (uint16_t)(BUS | DETECTION)));
  since.note(Probes::id(Probes::ROM_AREA, 0), true);
  TEST_ASSERT_EQUAL(SwapCheck::NO_AREA, SwapCheck::runAgain(swap, since, QUICK));
}

// The cassette suite keeps a result for its menu row, and records nothing
// for the ledger: a swap never waits for it.
void test_the_cassette_suite_is_never_owed() {
  Evidence none;
  none.clear();
  const Swap swap = begun(none, SwapCheck::bitOf(TestArea::CASSETTE));
  TEST_ASSERT_EQUAL(SwapCheck::NO_AREA, SwapCheck::runAgain(swap, none, 0));
}

void test_a_failure_that_only_the_ram_suite_finds_waits_for_the_suite() {
  // One bad cell: the quick probe of hardware detection passes the bit, the
  // suite fails it. After the swap hardware detection passes the bit again.
  // That is not "nothing fails": the test that found it has not run.
  const uint8_t ran[] = {dramBit(2), dramBit(3)};
  Evidence before = evidenceOf(ran, 2, nullptr, 0);
  before.note(dramBit(3), false);  // by the suite
  const Swap swap = begun(before, DRAM_SUITE);

  Evidence since = evidenceOf(ran, 2, nullptr, 0);  // hardware detection, all passed
  TEST_ASSERT_EQUAL((uint8_t)TestArea::DRAM, SwapCheck::runAgain(swap, since, QUICK));
  TEST_ASSERT_EQUAL((int)Outcome::WAITING, (int)SwapCheck::outcomeOf(swap, since, QUICK, false));

  // The suite again, on top of what hardware detection has just passed. It
  // fails bit 3 as before: the same. That the bit has passed the quick probe
  // and failed the suite is one finding, before the swap and after it.
  const uint8_t all = (uint8_t)(QUICK | DRAM_SUITE);
  Evidence stayed = since;
  stayed.note(dramBit(3), false);
  TEST_ASSERT_EQUAL((int)Outcome::STAYED, (int)SwapCheck::outcomeOf(swap, stayed, all, false));
  // It fails bit 2, the partner's: gone with the chip.
  Evidence moved = since;
  moved.note(dramBit(2), false);
  TEST_ASSERT_EQUAL((int)Outcome::FOLLOWED, (int)SwapCheck::outcomeOf(swap, moved, all, true));
  // It passes both.
  TEST_ASSERT_EQUAL((int)Outcome::GONE, (int)SwapCheck::outcomeOf(swap, since, all, false));
}

void test_a_probe_that_is_not_noted_every_time_is_not_waited_for_for_ever() {
  // INT* low is noted by the bus check only when it can be a fault. Noted
  // before the swap, not noted after it - an interface is asking - and the
  // bus check has run: nothing more is owed for it.
  const uint8_t intLine = Probes::id(Probes::OTHER_LINE, Probes::INT_NOT_LOW);
  const uint8_t ran[] = {intLine, dramBit(3)};
  const uint8_t failed[] = {dramBit(3)};
  const Swap swap = begun(evidenceOf(ran, 2, failed, 1), DETECTION);
  Evidence since;
  since.clear();
  since.note(dramBit(3), false);
  TEST_ASSERT_EQUAL((uint8_t)TestArea::BUS_CHECK, SwapCheck::runAgain(swap, since, DETECTION));
  TEST_ASSERT_EQUAL(SwapCheck::NO_AREA,
                    SwapCheck::runAgain(swap, since, (uint16_t)(BUS | DETECTION)));
  TEST_ASSERT_EQUAL((int)Outcome::STAYED,
                    (int)SwapCheck::outcomeOf(swap, since, (uint16_t)(BUS | DETECTION), false));
}

void test_the_four_ends_of_a_swap() {
  const uint8_t ran[] = {dramBit(1), dramBit(2), dramBit(3)};
  const uint8_t bit3[] = {dramBit(3)};
  const uint8_t bit2[] = {dramBit(2)};
  const Swap swap = begun(evidenceOf(ran, 3, bit3, 1), DETECTION);

  // The same bit fails: the chip that left the socket is good.
  TEST_ASSERT_EQUAL((int)Outcome::STAYED,
                    (int)SwapCheck::outcomeOf(swap, evidenceOf(ran, 3, bit3, 1), DETECTION, false));
  // Whatever the partner's socket looks like then.
  TEST_ASSERT_EQUAL((int)Outcome::STAYED,
                    (int)SwapCheck::outcomeOf(swap, evidenceOf(ran, 3, bit3, 1), DETECTION, true));
  // Another bit fails, and the partner's socket is a suspect for it.
  TEST_ASSERT_EQUAL((int)Outcome::FOLLOWED,
                    (int)SwapCheck::outcomeOf(swap, evidenceOf(ran, 3, bit2, 1), DETECTION, true));
  // Another bit fails, and the partner's socket does not explain it:
  // something else changed with the swap.
  TEST_ASSERT_EQUAL((int)Outcome::UNCLEAR,
                    (int)SwapCheck::outcomeOf(swap, evidenceOf(ran, 3, bit2, 1), DETECTION, false));
  // Nothing fails.
  TEST_ASSERT_EQUAL(
      (int)Outcome::GONE,
      (int)SwapCheck::outcomeOf(swap, evidenceOf(ran, 3, nullptr, 0), DETECTION, false));
}

void test_a_second_fault_does_not_hide_that_the_first_went_with_the_chip() {
  // Two faults: bit 3 of the DRAM, and a ROM. After the swap bit 2 fails and
  // the ROM still does. The partner's socket explains only one of the two,
  // and the chip in it is the faulty one all the same.
  const uint8_t rom = Probes::id(Probes::ROM_AREA, 1);
  const uint8_t ran[] = {dramBit(2), dramBit(3), rom};
  const uint8_t before[] = {dramBit(3), rom};
  const uint8_t after[] = {dramBit(2), rom};
  const Swap swap = begun(evidenceOf(ran, 3, before, 2), (uint16_t)(DETECTION | ROM));
  const uint16_t areas = (uint16_t)(DETECTION | ROM);
  TEST_ASSERT_EQUAL((int)Outcome::FOLLOWED,
                    (int)SwapCheck::outcomeOf(swap, evidenceOf(ran, 3, after, 2), areas, true));
  TEST_ASSERT_EQUAL((int)Outcome::STAYED,
                    (int)SwapCheck::outcomeOf(swap, evidenceOf(ran, 3, before, 2), areas, true));
}

void test_a_failure_that_also_passed_once_is_still_a_failure() {
  // Something that comes and goes: it failed since the swap, and passed.
  // It fails - the same as before, with another chip in the socket.
  const uint8_t ran[] = {dramBit(2), dramBit(3)};
  const uint8_t bit3[] = {dramBit(3)};
  const Swap swap = begun(evidenceOf(ran, 2, bit3, 1), DETECTION);
  Evidence since = evidenceOf(ran, 2, bit3, 1);
  since.note(dramBit(3), true);
  TEST_ASSERT_EQUAL((int)Outcome::STAYED, (int)SwapCheck::outcomeOf(swap, since, DETECTION, false));
}

void test_a_failure_that_was_not_asked_again_has_not_gone() {
  // A ROM area failed before. After the swap ROM detection knows no set at
  // all and notes nothing: nothing fails, and nothing has been mended.
  const uint8_t rom = Probes::id(Probes::ROM_AREA, 1);
  const uint8_t ran[] = {dramBit(3), rom};
  const uint8_t failed[] = {rom};
  const Swap swap = begun(evidenceOf(ran, 2, failed, 1), ROM);
  const uint8_t again[] = {dramBit(3)};
  TEST_ASSERT_EQUAL((int)Outcome::UNCLEAR,
                    (int)SwapCheck::outcomeOf(swap, evidenceOf(again, 1, nullptr, 0),
                                              (uint16_t)(DETECTION | ROM), false));
}

// ---------------------------------------------------------------------------
// When a swap is offered, and what a swap remembers
// ---------------------------------------------------------------------------

void test_a_swap_is_offered_only_when_no_test_is_left_that_would_decide() {
  Swap none;
  none.clear();
  // The ledger asks for a test that has not been run: that first.
  TEST_ASSERT_FALSE(
      SwapCheck::mayOffer(none, Outcome::WAITING, Diagnosis::Test::ROM_DETECTION, false));
  // It has been run and did not decide - ROMs nobody knows - or no test is
  // asked for.
  TEST_ASSERT_TRUE(
      SwapCheck::mayOffer(none, Outcome::WAITING, Diagnosis::Test::ROM_DETECTION, true));
  TEST_ASSERT_TRUE(SwapCheck::mayOffer(none, Outcome::WAITING, Diagnosis::Test::NONE, false));
  // A test of the operator's - every key, or writes agreed to - is offered
  // beside the swap, not before it.
  TEST_ASSERT_TRUE(SwapCheck::mayOffer(none, Outcome::WAITING, Diagnosis::Test::KEYBOARD, false));
  TEST_ASSERT_TRUE(SwapCheck::mayOffer(none, Outcome::WAITING, Diagnosis::Test::EI_WRITES, false));
}

void test_each_test_is_kept_under_its_own_area() {
  TEST_ASSERT_EQUAL((int)TestArea::BUS_CHECK,
                    (int)SwapCheck::areaOfTest(Diagnosis::Test::BUS_CHECK));
  TEST_ASSERT_EQUAL((int)TestArea::DETECTION,
                    (int)SwapCheck::areaOfTest(Diagnosis::Test::HW_DETECTION));
  TEST_ASSERT_EQUAL((int)TestArea::ROM, (int)SwapCheck::areaOfTest(Diagnosis::Test::ROM_DETECTION));
  TEST_ASSERT_EQUAL((int)TestArea::EI_CHECK, (int)SwapCheck::areaOfTest(Diagnosis::Test::EI_CHECK));
  TEST_ASSERT_EQUAL((int)TestArea::KEYBOARD, (int)SwapCheck::areaOfTest(Diagnosis::Test::KEYBOARD));
  TEST_ASSERT_EQUAL((int)TestArea::EI_WRITES,
                    (int)SwapCheck::areaOfTest(Diagnosis::Test::EI_WRITES));
  // And a probe by the test that asks it.
  TEST_ASSERT_EQUAL((int)TestArea::KEYBOARD,
                    (int)SwapCheck::areaOf(Probes::id(Probes::KEY_COLUMN, 3)));
  TEST_ASSERT_EQUAL((int)TestArea::EI_WRITES,
                    (int)SwapCheck::areaOf(Probes::id(Probes::EI_FLOPPY, Probes::FDC_DRIVE_2)));
  TEST_ASSERT_EQUAL((int)TestArea::EI_CHECK, (int)SwapCheck::areaOf(Probes::id(
                                                 Probes::EI_CHECK, Probes::EI_TIMER_HIGH_LINES)));
}

void test_no_second_swap_while_the_first_is_judged() {
  Evidence empty;
  empty.clear();
  Swap swap;
  swap.clear();
  swap.begin(7, 9, empty, 0, false);
  const Outcome notNow[] = {Outcome::WAITING, Outcome::FOLLOWED, Outcome::GONE, Outcome::UNCLEAR};
  for (uint8_t i = 0; i < 4; i++) {
    TEST_ASSERT_FALSE(SwapCheck::mayOffer(swap, notNow[i], Diagnosis::Test::NONE, false));
  }
  // The same failed: the chip was not it, and the next suspect is due.
  TEST_ASSERT_TRUE(SwapCheck::mayOffer(swap, Outcome::STAYED, Diagnosis::Test::NONE, false));
}

void test_a_socket_whose_chip_a_swap_has_shown_good_is_not_offered_again() {
  uint8_t states[255];
  fill(states, PartState::TESTED_GOOD);
  const uint8_t z19 = partIndex(REV_G, "Z19");
  const uint8_t z18 = partIndex(REV_G, "Z18");
  const uint8_t z68 = partIndex(REV_G, "Z68");
  Evidence empty;
  empty.clear();
  Swap swap;
  swap.clear();
  TEST_ASSERT_EQUAL(z18, SwapCheck::offerFor(REV_G, states, swap, z19));

  // Z19 was swapped and the same failed: not Z19 again, the next suspect.
  swap.begin(z19, z18, empty, 0, false);
  TEST_ASSERT_EQUAL(SwapCheck::NO_PART, SwapCheck::offerFor(REV_G, states, swap, z19));
  TEST_ASSERT_TRUE(SwapCheck::offerFor(REV_G, states, swap, z68) != SwapCheck::NO_PART);

  // The next swap is begun: Z19 stays cleared.
  swap.begin(z68, SwapCheck::offerFor(REV_G, states, swap, z68), empty, 0, true);
  TEST_ASSERT_TRUE(swap.isCleared(z19));
  TEST_ASSERT_EQUAL(SwapCheck::NO_PART, SwapCheck::offerFor(REV_G, states, swap, z19));
  // A swap that did not end with "the same fails" clears nothing.
  swap.begin(z19, z18, empty, 0, false);
  TEST_ASSERT_FALSE(swap.isCleared(z68));
  // Forgetting everything forgets this too.
  swap.clear();
  TEST_ASSERT_FALSE(swap.pending);
  TEST_ASSERT_EQUAL(z18, SwapCheck::offerFor(REV_G, states, swap, z19));
}

// The DRAM suite run on less than 16 KB, or ROM Detection on ROMs it does
// not know, notes no probe. It has run all the same: once its area has
// recorded, it is not owed again, and the swap is judged.
void test_a_test_that_ran_and_noted_nothing_is_not_owed_again() {
  const uint8_t ran[] = {dramBit(3)};
  const uint8_t failed[] = {dramBit(3)};
  const Swap swap = begun(evidenceOf(ran, 1, failed, 1), DRAM_SUITE);
  Evidence since = evidenceOf(ran, 1, nullptr, 0);  // hardware detection passes the bit
  TEST_ASSERT_EQUAL((uint8_t)TestArea::DRAM, SwapCheck::runAgain(swap, since, QUICK));
  const uint8_t all = (uint8_t)(QUICK | DRAM_SUITE);
  TEST_ASSERT_EQUAL(SwapCheck::NO_AREA, SwapCheck::runAgain(swap, since, all));
  TEST_ASSERT_EQUAL((int)Outcome::GONE, (int)SwapCheck::outcomeOf(swap, since, all, false));
}

// ROMs the table knew before a swap and that read as no known set after
// it: ROM Detection notes nothing for ROMs it does not know, but these it
// knew. Their areas fail, and the swap is not taken for "nothing fails".
void test_roms_that_no_longer_read_after_a_swap_fail() {
  const uint8_t rom[] = {Probes::id(Probes::ROM_AREA, 0), Probes::id(Probes::ROM_AREA, 1),
                         Probes::id(Probes::ROM_AREA, 2), dramBit(3)};
  const uint8_t failed[] = {dramBit(3)};
  const Swap swap = begun(evidenceOf(rom, 4, failed, 1), DETECTION);

  Probes::Findings findings;
  findings.clear();  // what ROM Detection noted: nothing
  SwapCheck::noteRomAreasLost(swap, findings);
  for (uint8_t area = 0; area < 3; area++) {
    TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::ROM_AREA, area)));
  }
  Evidence since = evidenceOf(rom + 3, 1, nullptr, 0);  // bit 3 passes now
  since.record(findings);
  TEST_ASSERT_TRUE(Outcome::GONE != SwapCheck::outcomeOf(swap, since, QUICK, false));

  // ROMs that read as a set it knows are noted as such and left alone.
  Probes::Findings known;
  known.clear();
  known.note(Probes::id(Probes::ROM_AREA, 0), true);
  SwapCheck::noteRomAreasLost(swap, known);
  TEST_ASSERT_FALSE(known.ran.has(Probes::id(Probes::ROM_AREA, 1)));
  // Without a swap nothing is added: unknown ROMs are not faulty ones.
  Swap none;
  none.clear();
  Probes::Findings unknown;
  unknown.clear();
  SwapCheck::noteRomAreasLost(none, unknown);
  TEST_ASSERT_FALSE(unknown.ran.has(Probes::id(Probes::ROM_AREA, 0)));
}

// Every suspect the ledger names can have its chip shown good in turn:
// none is offered again, not even a fifth.
void test_every_listed_socket_shown_good_stays_cleared() {
  Evidence empty;
  empty.clear();
  Swap swap;
  swap.clear();
  for (uint8_t socket = 1; socket <= Ledger::SUSPECTS_LISTED + 1; socket++) {
    swap.begin(socket, 200, empty, 0, socket > 1);
  }
  for (uint8_t socket = 1; socket <= Ledger::SUSPECTS_LISTED; socket++) {
    char message[48];
    snprintf(message, sizeof(message), "socket %u shown good is offered again", socket);
    TEST_ASSERT_TRUE_MESSAGE(swap.isCleared(socket), message);
  }
}

void test_a_swap_keeps_what_had_run_and_what_had_failed() {
  const uint8_t ran[] = {dramBit(2), dramBit(3)};
  const uint8_t failed[] = {dramBit(3)};
  const Swap swap = begun(evidenceOf(ran, 2, failed, 1), DETECTION);
  TEST_ASSERT_TRUE(swap.pending);
  TEST_ASSERT_TRUE(swap.ranBefore.has(dramBit(2)) && swap.ranBefore.has(dramBit(3)));
  TEST_ASSERT_FALSE(swap.ranBefore.has(dramBit(4)));
  TEST_ASSERT_TRUE(swap.failedBefore.has(dramBit(3)));
  TEST_ASSERT_FALSE(swap.failedBefore.has(dramBit(2)));
  TEST_ASSERT_EQUAL(DETECTION, swap.areasFailedBefore);
}

// After a swap the fault went with: a part that did not move is cleared
// where every failure it explains passed before the swap - not where one
// of them failed then too, or had not run, and never the socket the chip
// went into or a part that explains nothing.
void test_a_part_that_stayed_is_cleared_only_by_failures_that_passed_before() {
  const uint8_t ran[] = {dramBit(2), dramBit(3)};
  const uint8_t failed[] = {dramBit(3)};
  const Swap swap = begun(evidenceOf(ran, 2, failed, 1), DETECTION);  // from 1 with 2
  Probes::Set explained;
  explained.clear();
  TEST_ASSERT_FALSE_MESSAGE(SwapCheck::clearedBy(swap, 7, explained), "explains nothing");
  explained.add(dramBit(2));
  TEST_ASSERT_TRUE_MESSAGE(SwapCheck::clearedBy(swap, 7, explained), "bit 2 passed before");
  TEST_ASSERT_FALSE_MESSAGE(SwapCheck::clearedBy(swap, swap.with, explained),
                            "the chip is in that socket now");
  TEST_ASSERT_TRUE_MESSAGE(SwapCheck::clearedBy(swap, swap.from, explained),
                           "the socket it left stayed too");
  explained.add(dramBit(3));
  TEST_ASSERT_FALSE_MESSAGE(SwapCheck::clearedBy(swap, 7, explained), "bit 3 failed before");
  explained.clear();
  explained.add(dramBit(2));
  explained.add(dramBit(4));
  TEST_ASSERT_FALSE_MESSAGE(SwapCheck::clearedBy(swap, 7, explained), "bit 4 had not run");
}

// ---------------------------------------------------------------------------
// On the model of a Rev G
// ---------------------------------------------------------------------------

namespace {

// The probes on a Rev G with one pin fault, or with none (pin 0).
Evidence probed(const char* ref, uint8_t pin, BoardSim::PinFault fault) {
  BoardSim::RevGMachine machine;
  if (pin != 0) {
    machine.board.faultPin(checkedPart(machine, ref), pin, fault);
  }
  return DiagnosisKit::evidenceOf(machine);
}

// The swap the ledger would offer for a suspect on some evidence, begun.
// False when the part is no suspect there, or has nobody to swap with.
bool beginSwapOf(const Evidence& before, const char* ref, Swap& swap) {
  uint8_t states[255];
  statesOf(REV_G, before, states);
  const uint8_t suspect = partIndex(REV_G, ref);
  swap.clear();
  if (states[suspect] != (uint8_t)PartState::SUSPECT) {
    return false;
  }
  const uint8_t partner = SwapCheck::offerFor(REV_G, states, swap, suspect);
  if (partner == SwapCheck::NO_PART) {
    return false;
  }
  swap.begin(suspect, partner, before, DETECTION, false);
  return true;
}

Outcome outcomeOn(const Swap& swap, const Evidence& since) {
  uint8_t states[255];
  statesOf(REV_G, since, states);
  return SwapCheck::outcomeOf(swap, since, QUICK, states[swap.with] == (uint8_t)PartState::SUSPECT);
}

const char* refOf(uint8_t index) {
  static FaultDictionary::Part part;
  FaultDictionary::partAt(REV_G, index, part);
  return part.ref;
}

}  // namespace

void test_a_ram_chip_with_its_output_stuck_from_the_offer_to_the_verdict() {
  // Bit 3 of the DRAM fails. Z19 is its chip; the ROMs and a data buffer
  // share its line and are suspects with it.
  const Evidence before = probed("Z19", 14, BoardSim::PinFault::STUCK_LOW);
  Swap swap;
  TEST_ASSERT_TRUE(beginSwapOf(before, "Z19", swap));
  TEST_ASSERT_EQUAL_STRING("Z18", refOf(swap.with));

  // Nothing has been run again yet.
  Evidence none;
  none.clear();
  TEST_ASSERT_EQUAL((int)Outcome::WAITING, (int)SwapCheck::outcomeOf(swap, none, 0, false));

  // The chip is the faulty one: its fault is in Z18's socket now.
  TEST_ASSERT_EQUAL((int)Outcome::FOLLOWED,
                    (int)outcomeOn(swap, probed("Z18", 14, BoardSim::PinFault::STUCK_LOW)));
  // The socket is: the fault is where it was, with Z18's chip in it.
  TEST_ASSERT_EQUAL((int)Outcome::STAYED, (int)outcomeOn(swap, before));
  // It was a contact, and pulling the chip has mended it.
  TEST_ASSERT_EQUAL((int)Outcome::GONE,
                    (int)outcomeOn(swap, probed("Z19", 0, BoardSim::PinFault::NONE)));
}

void test_whatever_pin_of_a_chip_is_at_fault_a_fault_that_moves_is_never_called_the_same() {
  // The tables say which part, not which pin. For every fault of a DRAM and
  // of a video RAM chip that makes the chip a suspect with somebody to swap
  // with: the same fault in the partner's socket ends as "went with the
  // chip" - or as "nothing fails", where the new place does not show it.
  // Never as "the same fails", which would clear the faulty chip.
  static const char* const chips[] = {"Z19", "Z45"};
  uint16_t swaps = 0;
  uint16_t followed = 0;
  for (uint8_t chip = 0; chip < 2; chip++) {
    // The faults of FaultList.h: each pin held low and held high, and an
    // output open as well - an input that is open reads high.
    BoardSim::RevGMachine pinsFrom;
    const std::vector<BoardSim::Board::PartPin> pins =
        pinsFrom.board.pinsOf(checkedPart(pinsFrom, chips[chip]));
    for (size_t i = 0; i < pins.size(); i++) {
      static const BoardSim::PinFault kinds[] = {
          BoardSim::PinFault::STUCK_LOW, BoardSim::PinFault::STUCK_HIGH, BoardSim::PinFault::OPEN};
      for (uint8_t kind = 0; kind < (pins[i].output ? 3 : 2); kind++) {
        const uint8_t pin = pins[i].number;
        const Evidence before = probed(chips[chip], pin, kinds[kind]);
        Swap swap;
        if (!beginSwapOf(before, chips[chip], swap)) {
          continue;
        }
        swaps++;
        const Outcome outcome = outcomeOn(swap, probed(refOf(swap.with), pin, kinds[kind]));
        char what[40];
        snprintf(what, sizeof(what), "%s pin %u kind %u", chips[chip], (unsigned)pin,
                 (unsigned)kind);
        TEST_ASSERT_TRUE_MESSAGE(outcome == Outcome::FOLLOWED || outcome == Outcome::GONE, what);
        followed = (uint16_t)(followed + (outcome == Outcome::FOLLOWED ? 1 : 0));
      }
    }
  }
  // The test says something only if swaps were offered, and most of them
  // followed: the two chips sit in rows of their kind, used alike.
  TEST_ASSERT_TRUE(swaps >= 20);
  TEST_ASSERT_EQUAL_UINT16(swaps, followed);
}

void test_while_every_bit_fails_no_ram_chip_has_anybody_to_swap_with() {
  // The DRAM's address multiplexer out of its socket: every bit fails. No
  // RAM chip is tested good then, so none can be the known-good partner of
  // another - swapping two chips of which neither is known tells nothing.
  BoardSim::RevGMachine machine;
  machine.board.removePart(checkedPart(machine, "Z35"));
  const Evidence before = DiagnosisKit::evidenceOf(machine);
  for (uint8_t bit = 0; bit < 8; bit++) {
    TEST_ASSERT_TRUE(before.failed.has(dramBit(bit)));
  }
  uint8_t states[255];
  statesOf(REV_G, before, states);
  TEST_ASSERT_EQUAL((uint8_t)PartState::SUSPECT, states[partIndex(REV_G, "Z35")]);
  static const char* const chips[] = {"Z13", "Z14", "Z15", "Z16", "Z17", "Z18", "Z19", "Z20"};
  for (uint8_t i = 0; i < 8; i++) {
    TEST_ASSERT_TRUE(states[partIndex(REV_G, chips[i])] != (uint8_t)PartState::TESTED_GOOD);
    TEST_ASSERT_EQUAL_MESSAGE(SwapCheck::NO_PART,
                              SwapCheck::partnerOf(REV_G, states, partIndex(REV_G, chips[i])),
                              chips[i]);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_only_an_ic_with_a_value_that_is_not_programmed_changes_places);
  RUN_TEST(test_the_straps_the_roms_and_the_character_generator_never_change_places);
  RUN_TEST(test_the_types_that_change_places_are_the_ones_looked_at);
  RUN_TEST(test_the_partner_is_tested_good_and_the_nearest_in_number);
  RUN_TEST(test_the_partner_is_on_the_same_board);
  RUN_TEST(test_every_test_that_had_run_is_owed_again_the_quick_ones_first);
  RUN_TEST(test_a_failure_that_only_the_ram_suite_finds_waits_for_the_suite);
  RUN_TEST(test_a_probe_that_is_not_noted_every_time_is_not_waited_for_for_ever);
  RUN_TEST(test_the_four_ends_of_a_swap);
  RUN_TEST(test_a_second_fault_does_not_hide_that_the_first_went_with_the_chip);
  RUN_TEST(test_a_failure_that_also_passed_once_is_still_a_failure);
  RUN_TEST(test_a_failure_that_was_not_asked_again_has_not_gone);
  RUN_TEST(test_a_swap_is_offered_only_when_no_test_is_left_that_would_decide);
  RUN_TEST(test_each_test_is_kept_under_its_own_area);
  RUN_TEST(test_no_second_swap_while_the_first_is_judged);
  RUN_TEST(test_a_socket_whose_chip_a_swap_has_shown_good_is_not_offered_again);
  RUN_TEST(test_a_swap_keeps_what_had_run_and_what_had_failed);
  RUN_TEST(test_a_part_that_stayed_is_cleared_only_by_failures_that_passed_before);
  RUN_TEST(test_a_test_that_ran_and_noted_nothing_is_not_owed_again);
  RUN_TEST(test_roms_that_no_longer_read_after_a_swap_fail);
  RUN_TEST(test_every_listed_socket_shown_good_stays_cleared);
  RUN_TEST(test_a_ram_chip_with_its_output_stuck_from_the_offer_to_the_verdict);
  RUN_TEST(test_whatever_pin_of_a_chip_is_at_fault_a_fault_that_moves_is_never_called_the_same);
  RUN_TEST(test_while_every_bit_fails_no_ram_chip_has_anybody_to_swap_with);
  RUN_TEST(test_the_cassette_suite_is_never_owed);
  return UNITY_END();
}
