// Diagnosis.h: the rules of elimination, each on a dictionary small enough
// to follow by hand, and then on the Rev G dictionary with evidence from
// the board model.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "Diagnosis.h"
#include "DiagnosisKit.h"
#include "boardsim/FaultCheck.h"
#include "boardsim/ProbeRun.h"
#include "dictionaries/DictionaryEi.h"
#include "dictionaries/DictionaryRevG.h"

using Diagnosis::Evidence;
using Diagnosis::PartState;
using Diagnosis::Test;
using Diagnosis::Verdict;
using Diagnosis::Verdicts;
using FaultDictionary::Dictionary;
using FaultDictionary::Part;

void setUp() {}
void tearDown() {}

namespace {

// ---------------------------------------------------------------------------
// A dictionary of five parts and three classes
//
//   class 0 fails A:        Z1 with two faults
//   class 1 fails A and B:  Z1 with one, Z2 with one
//   class 2 fails C:        Z2 with three, Z5 with one
//
//   Z1 has a fourth fault no probe sees. Z3 is not in the model (the Z80),
//   Z4 is and no probe reaches it (video), Z5 is reached in one fault of
//   three.
// ---------------------------------------------------------------------------

const uint8_t A = Probes::id(Probes::DATA_NOT_LOW, 3);  // asked by the bus check
const uint8_t B = Probes::id(Probes::ROM_AREA, 0);      // by ROM detection
const uint8_t C = Probes::id(Probes::DRAM_BIT, 3);      // by hardware detection
const uint8_t D = Probes::id(Probes::MODE_LATCH);       // by hardware detection; in no class

enum { Z1, Z2, Z3, Z4, Z5, SMALL_PARTS };

const char SMALL_VALUES[] = "";  // one value, empty
const FaultDictionary::PackedPart SMALL_PART_TABLE[SMALL_PARTS] = {
    {"Z1", 0, FaultDictionary::MAIN_BOARD, FaultDictionary::NOT_REACHED, 3},
    {"Z2", 0, FaultDictionary::MAIN_BOARD, FaultDictionary::NOT_REACHED, 4},
    {"Z3", 0, FaultDictionary::MAIN_BOARD, FaultDictionary::SEEN_WORKING, 0},
    {"Z4", 0, FaultDictionary::MAIN_BOARD, FaultDictionary::BY_EYE, 0},
    {"Z5", 0, FaultDictionary::MAIN_BOARD, FaultDictionary::SEEN_WORKING, 1},
};
uint8_t smallProbes[3 * (FaultDictionary::PROBE_HEADER + Probes::Set::BYTES)];
const uint8_t SMALL_SIZES[3] = {1, 2, 2};
const FaultDictionary::Member SMALL_MEMBERS[5] = {{Z1, 2}, {Z1, 1}, {Z2, 1}, {Z2, 3}, {Z5, 1}};

Dictionary small() {
  const uint8_t fails[3][2] = {{A, A}, {A, B}, {C, C}};
  uint8_t* record = smallProbes;
  for (uint8_t fault = 0; fault < 3; fault++) {
    Probes::Set set;
    set.clear();
    set.add(fails[fault][0]);
    set.add(fails[fault][1]);
    record += FaultDictionary::packProbes(set, record);
  }
  const Dictionary dictionary = {pgm_get_far_address(SMALL_PART_TABLE),
                                 SMALL_VALUES,
                                 pgm_get_far_address(smallProbes),
                                 pgm_get_far_address(SMALL_SIZES),
                                 pgm_get_far_address(SMALL_MEMBERS),
                                 SMALL_PARTS,
                                 3,
                                 {0, 0},
                                 {0, 0}};
  return dictionary;
}

PartState stateOfPart(const Dictionary& dictionary, const Evidence& evidence, uint8_t index) {
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);
  return Diagnosis::stateOf(dictionary, verdicts, evidence, index);
}

Evidence nothingKnown() {
  Evidence evidence;
  evidence.clear();
  return evidence;
}

int partNamed(const Dictionary& dictionary, const char* ref, uint8_t board) {
  return BoardSim::dictionaryPart(dictionary, ref, board);
}

}  // namespace

// ---------------------------------------------------------------------------
// Clearing
// ---------------------------------------------------------------------------

void test_with_nothing_known_nothing_is_cleared_and_nothing_suspected() {
  const Dictionary dictionary = small();
  const Evidence evidence = nothingKnown();
  TEST_ASSERT_TRUE(evidence.empty());
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);
  for (uint16_t fault = 0; fault < 3; fault++) {
    TEST_ASSERT_EQUAL((int)Verdict::OPEN, (int)verdicts.of(fault));
  }
  TEST_ASSERT_EQUAL((int)PartState::NOT_TESTED, (int)stateOfPart(dictionary, evidence, Z1));
  TEST_ASSERT_EQUAL((int)PartState::NOT_REACHED, (int)stateOfPart(dictionary, evidence, Z3));
  TEST_ASSERT_EQUAL((int)PartState::NOT_REACHED, (int)stateOfPart(dictionary, evidence, Z4));
}

void test_a_pass_clears_the_faults_that_fail_it_and_no_other() {
  const Dictionary dictionary = small();
  Evidence evidence = nothingKnown();
  evidence.note(A, true);
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);
  TEST_ASSERT_EQUAL((int)Verdict::CLEARED, (int)verdicts.of(0));
  TEST_ASSERT_EQUAL((int)Verdict::CLEARED, (int)verdicts.of(1));
  TEST_ASSERT_EQUAL((int)Verdict::OPEN, (int)verdicts.of(2));

  // Z1: all three faults a probe sees are cleared. Its fourth is not, and
  // never will be: it is tested good as far as testing goes.
  const Diagnosis::Tally z1 = Diagnosis::tallyOf(dictionary, verdicts, Z1);
  TEST_ASSERT_EQUAL_UINT8(3, z1.cleared);
  TEST_ASSERT_EQUAL((int)PartState::TESTED_GOOD, (int)stateOfPart(dictionary, evidence, Z1));
  // Z2: one of four.
  TEST_ASSERT_EQUAL_UINT8(1, Diagnosis::tallyOf(dictionary, verdicts, Z2).cleared);
  TEST_ASSERT_EQUAL((int)PartState::PARTLY_TESTED, (int)stateOfPart(dictionary, evidence, Z2));
  // Z5 is only in the class nothing has asked about.
  TEST_ASSERT_EQUAL((int)PartState::NOT_TESTED, (int)stateOfPart(dictionary, evidence, Z5));
}

void test_other_evidence_is_kept_apart_from_tested() {
  const Dictionary dictionary = small();
  Evidence evidence = nothingKnown();
  evidence.machineRan = true;
  TEST_ASSERT_FALSE(evidence.empty());
  TEST_ASSERT_EQUAL((int)PartState::SEEN_WORKING, (int)stateOfPart(dictionary, evidence, Z3));
  TEST_ASSERT_EQUAL((int)PartState::NOT_REACHED, (int)stateOfPart(dictionary, evidence, Z4));
  evidence.pictureGood = true;
  TEST_ASSERT_EQUAL((int)PartState::BY_EYE, (int)stateOfPart(dictionary, evidence, Z4));

  // A part the probes do reach is not made good by the machine running:
  // it is what the probes say.
  TEST_ASSERT_EQUAL((int)PartState::NOT_TESTED, (int)stateOfPart(dictionary, evidence, Z5));
  evidence.note(C, true);
  TEST_ASSERT_EQUAL((int)PartState::TESTED_GOOD, (int)stateOfPart(dictionary, evidence, Z5));
}

// ---------------------------------------------------------------------------
// Suspecting
// ---------------------------------------------------------------------------

void test_a_failure_suspects_every_fault_that_fails_it() {
  const Dictionary dictionary = small();
  Evidence evidence = nothingKnown();
  evidence.note(A, false);
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);
  TEST_ASSERT_EQUAL((int)Verdict::SUSPECT, (int)verdicts.of(0));
  TEST_ASSERT_EQUAL((int)Verdict::SUSPECT, (int)verdicts.of(1));
  TEST_ASSERT_EQUAL((int)Verdict::OPEN, (int)verdicts.of(2));
  TEST_ASSERT_EQUAL_UINT8(3, Diagnosis::tallyOf(dictionary, verdicts, Z1).suspect);
  TEST_ASSERT_EQUAL_UINT8(1, Diagnosis::tallyOf(dictionary, verdicts, Z2).suspect);
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)stateOfPart(dictionary, evidence, Z1));
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)stateOfPart(dictionary, evidence, Z2));

  Probes::Set explained;
  Diagnosis::explainedBy(dictionary, evidence, verdicts, Z1, explained);
  TEST_ASSERT_TRUE(explained.has(A));
  TEST_ASSERT_EQUAL_UINT8(1, explained.count());
  bool everything = false;
  TEST_ASSERT_EQUAL_UINT8(
      1, Diagnosis::explainsAtOnce(dictionary, evidence, verdicts, Z1, everything));
  TEST_ASSERT_TRUE(everything);
}

void test_a_pass_takes_a_suspect_away() {
  // A failed: Z1 or Z2. But Z2's fault would also have failed B, and B
  // passed. It is Z1.
  const Dictionary dictionary = small();
  Evidence evidence = nothingKnown();
  evidence.note(A, false);
  evidence.note(B, true);
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);
  TEST_ASSERT_EQUAL((int)Verdict::SUSPECT, (int)verdicts.of(0));
  TEST_ASSERT_EQUAL((int)Verdict::CLEARED, (int)verdicts.of(1));
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)stateOfPart(dictionary, evidence, Z1));
  TEST_ASSERT_EQUAL((int)PartState::PARTLY_TESTED, (int)stateOfPart(dictionary, evidence, Z2));
  const Diagnosis::Tally z1 = Diagnosis::tallyOf(dictionary, verdicts, Z1);
  TEST_ASSERT_EQUAL_UINT8(2, z1.suspect);
  TEST_ASSERT_EQUAL_UINT8(1, z1.cleared);
}

void test_each_failure_keeps_its_own_suspects() {
  // A and C fail. No one fault explains both: nothing is forced into one.
  const Dictionary dictionary = small();
  Evidence evidence = nothingKnown();
  evidence.note(A, false);
  evidence.note(C, false);
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);

  bool everything = true;
  TEST_ASSERT_EQUAL_UINT8(
      1, Diagnosis::explainsAtOnce(dictionary, evidence, verdicts, Z1, everything));
  TEST_ASSERT_FALSE(everything);
  TEST_ASSERT_EQUAL_UINT8(
      1, Diagnosis::explainsAtOnce(dictionary, evidence, verdicts, Z2, everything));
  TEST_ASSERT_FALSE(everything);

  // Z2 has a fault for each of the two failures, Z1 and Z5 for one.
  Probes::Set explained;
  Diagnosis::explainedBy(dictionary, evidence, verdicts, Z2, explained);
  TEST_ASSERT_EQUAL_UINT8(2, explained.count());
  Diagnosis::explainedBy(dictionary, evidence, verdicts, Z1, explained);
  TEST_ASSERT_EQUAL_UINT8(1, explained.count());
  Diagnosis::explainedBy(dictionary, evidence, verdicts, Z5, explained);
  TEST_ASSERT_TRUE(explained.has(C));
  TEST_ASSERT_EQUAL_UINT8(1, explained.count());

  Probes::Set left = evidence.failed;
  Diagnosis::removeExplained(dictionary, verdicts, left);
  TEST_ASSERT_TRUE(left.empty());
}

void test_one_fault_that_explains_everything_is_said_to() {
  const Dictionary dictionary = small();
  Evidence evidence = nothingKnown();
  evidence.note(A, false);
  evidence.note(B, false);
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);
  bool everything = false;
  TEST_ASSERT_EQUAL_UINT8(
      2, Diagnosis::explainsAtOnce(dictionary, evidence, verdicts, Z2, everything));
  TEST_ASSERT_TRUE(everything);
  // Z5 is no suspect at all.
  TEST_ASSERT_EQUAL_UINT8(
      0, Diagnosis::explainsAtOnce(dictionary, evidence, verdicts, Z5, everything));
  TEST_ASSERT_FALSE(everything);
}

void test_a_fault_that_adds_nothing_stands_in_the_shadow() {
  // A and B failed. Class 1 explains both. Class 0 explains A, which is
  // explained already: Z1's two faults there cannot be cleared - A did not
  // pass - and are not needed either.
  const Dictionary dictionary = small();
  Evidence evidence = nothingKnown();
  evidence.note(A, false);
  evidence.note(B, false);
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);
  TEST_ASSERT_EQUAL((int)Verdict::SHADOWED, (int)verdicts.of(0));
  TEST_ASSERT_EQUAL((int)Verdict::SUSPECT, (int)verdicts.of(1));
  const Diagnosis::Tally z1 = Diagnosis::tallyOf(dictionary, verdicts, Z1);
  TEST_ASSERT_EQUAL_UINT8(1, z1.suspect);
  TEST_ASSERT_EQUAL_UINT8(2, z1.shadowed);
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)stateOfPart(dictionary, evidence, Z1));

  // With B's fault cleared instead, class 0 is what explains A: a suspect.
  evidence = nothingKnown();
  evidence.note(A, false);
  evidence.note(B, true);
  Diagnosis::judge(dictionary, evidence, verdicts);
  TEST_ASSERT_EQUAL((int)Verdict::SUSPECT, (int)verdicts.of(0));
}

void test_classes_that_explain_the_same_are_suspects_together() {
  // A failed, B was not asked: class 0 and class 1 both explain exactly A.
  // Neither is in the other's shadow.
  const Dictionary dictionary = small();
  Evidence evidence = nothingKnown();
  evidence.note(A, false);
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);
  TEST_ASSERT_EQUAL((int)Verdict::SUSPECT, (int)verdicts.of(0));
  TEST_ASSERT_EQUAL((int)Verdict::SUSPECT, (int)verdicts.of(1));
}

void test_a_probe_that_passed_and_failed_clears_nothing() {
  const Dictionary dictionary = small();
  Evidence evidence = nothingKnown();
  evidence.note(A, true);
  TEST_ASSERT_TRUE(evidence.clears(A));
  evidence.note(A, false);
  TEST_ASSERT_TRUE(evidence.comesAndGoes(A));
  TEST_ASSERT_FALSE(evidence.clears(A));
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);
  TEST_ASSERT_EQUAL((int)Verdict::SUSPECT, (int)verdicts.of(0));
  TEST_ASSERT_EQUAL((int)Verdict::SUSPECT, (int)verdicts.of(1));
  // The order does not matter: failed first, passed later.
  Evidence other = nothingKnown();
  other.note(A, false);
  other.note(A, true);
  Diagnosis::judge(dictionary, other, verdicts);
  TEST_ASSERT_EQUAL((int)Verdict::SUSPECT, (int)verdicts.of(0));
}

void test_a_failure_nothing_explains_is_kept_not_dropped() {
  const Dictionary dictionary = small();
  // B failed, and the only fault that fails B would have failed A, which
  // passed.
  Evidence evidence = nothingKnown();
  evidence.note(A, true);
  evidence.note(B, false);
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);
  TEST_ASSERT_EQUAL((int)Verdict::CLEARED, (int)verdicts.of(1));
  Probes::Set left = evidence.failed;
  Diagnosis::removeExplained(dictionary, verdicts, left);
  TEST_ASSERT_TRUE(left.has(B));
  TEST_ASSERT_EQUAL_UINT8(1, left.count());

  // D failed, and no fault of the model fails D at all.
  evidence = nothingKnown();
  evidence.note(D, false);
  Diagnosis::judge(dictionary, evidence, verdicts);
  left = evidence.failed;
  Diagnosis::removeExplained(dictionary, verdicts, left);
  TEST_ASSERT_TRUE(left.has(D));
}

void test_findings_of_a_run_become_evidence() {
  Probes::Findings findings;
  findings.clear();
  findings.note(A, true);
  findings.note(B, false);
  Evidence evidence = nothingKnown();
  evidence.record(findings);
  TEST_ASSERT_TRUE(evidence.clears(A));
  TEST_ASSERT_TRUE(evidence.failed.has(B) && !evidence.passed.has(B));
  TEST_ASSERT_FALSE(evidence.ran(C));
  evidence.clear();
  TEST_ASSERT_TRUE(evidence.empty());
}

// ---------------------------------------------------------------------------
// What to run next
// ---------------------------------------------------------------------------

void test_with_nothing_known_the_next_test_asks_about_the_most() {
  // The bus check asks A: four faults. ROM detection asks B: two. Hardware
  // detection asks C: four. The first of the largest.
  const Dictionary dictionary = small();
  const Evidence evidence = nothingKnown();
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);
  uint16_t decides = 0;
  TEST_ASSERT_EQUAL((int)Test::BUS_CHECK,
                    (int)Diagnosis::nextTest(dictionary, evidence, verdicts, decides));
  TEST_ASSERT_EQUAL_UINT16(4, decides);
}

void test_with_suspects_the_next_test_is_the_one_that_splits_them() {
  // A failed: four suspected faults. B would fail for two of them and not
  // for the other two. C says nothing about any of them.
  const Dictionary dictionary = small();
  Evidence evidence = nothingKnown();
  evidence.note(A, false);
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);
  uint16_t decides = 0;
  TEST_ASSERT_EQUAL((int)Test::ROM_DETECTION,
                    (int)Diagnosis::nextTest(dictionary, evidence, verdicts, decides));
  TEST_ASSERT_EQUAL_UINT16(2, decides);
}

void test_when_nothing_splits_the_suspects_the_next_test_asks_about_the_rest() {
  // C failed: Z2 or Z5, and no probe tells them apart. What is left to ask
  // is A, about faults nothing has asked about.
  const Dictionary dictionary = small();
  Evidence evidence = nothingKnown();
  evidence.note(C, false);
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);
  uint16_t decides = 0;
  TEST_ASSERT_EQUAL((int)Test::BUS_CHECK,
                    (int)Diagnosis::nextTest(dictionary, evidence, verdicts, decides));
  TEST_ASSERT_EQUAL_UINT16(4, decides);
}

void test_when_every_probe_has_run_there_is_no_next_test() {
  const Dictionary dictionary = small();
  Evidence evidence = nothingKnown();
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    evidence.note(probe, true);
  }
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);
  uint16_t decides = 99;
  TEST_ASSERT_EQUAL((int)Test::NONE,
                    (int)Diagnosis::nextTest(dictionary, evidence, verdicts, decides));
  TEST_ASSERT_EQUAL_UINT16(0, decides);
}

void test_every_probe_group_has_a_test_that_asks_it() {
  TEST_ASSERT_EQUAL((int)Test::BUS_CHECK, (int)Diagnosis::testOf(Probes::OTHER_LINE));
  TEST_ASSERT_EQUAL((int)Test::ROM_DETECTION, (int)Diagnosis::testOf(Probes::ROM_AREA));
  TEST_ASSERT_EQUAL((int)Test::HW_DETECTION, (int)Diagnosis::testOf(Probes::KEYBOARD_REST));
  TEST_ASSERT_EQUAL((int)Test::HW_DETECTION, (int)Diagnosis::testOf(Probes::GAP_3000));
}

void test_the_expansion_interface_is_asked_by_its_own_check() {
  TEST_ASSERT_EQUAL((int)Test::EI_CHECK,
                    (int)Diagnosis::testOf(Probes::EI_CHECK, Probes::EI_TIMER_RATE));
  // The first bank of DRAM is the main board's, and hardware detection
  // asks it. The other two are in the interface.
  TEST_ASSERT_EQUAL((int)Test::HW_DETECTION, (int)Diagnosis::testOf(Probes::DRAM_BIT, 7));
  TEST_ASSERT_EQUAL((int)Test::EI_CHECK, (int)Diagnosis::testOf(Probes::DRAM_BIT, 8));
  TEST_ASSERT_EQUAL((int)Test::EI_CHECK, (int)Diagnosis::testOf(Probes::DRAM_BIT, 23));
}

void test_faults_only_the_interface_check_sees_make_it_the_next_test() {
  // One part, two classes: three faults stop the clock's bit, two fail bit
  // 3 of the interface's first bank. The bus check has run and found
  // nothing; it could not have.
  const FaultDictionary::PackedPart parts[1] = {
      {"Z24", 0, FaultDictionary::EXPANSION_INTERFACE, FaultDictionary::NOT_REACHED, 5}};
  const uint8_t fails[2] = {Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_SETS),
                            Probes::id(Probes::DRAM_BIT, 8 + 3)};
  uint8_t probes[2 * (FaultDictionary::PROBE_HEADER + Probes::Set::BYTES)];
  uint8_t* record = probes;
  for (uint8_t fault = 0; fault < 2; fault++) {
    Probes::Set set;
    set.clear();
    set.add(fails[fault]);
    record += FaultDictionary::packProbes(set, record);
  }
  const uint8_t sizes[2] = {1, 1};
  const FaultDictionary::Member members[2] = {{0, 3}, {0, 2}};
  const Dictionary dictionary = {pgm_get_far_address(parts),
                                 SMALL_VALUES,
                                 pgm_get_far_address(probes),
                                 pgm_get_far_address(sizes),
                                 pgm_get_far_address(members),
                                 1,
                                 2,
                                 {0, 0},
                                 {0, 0}};

  Evidence evidence = nothingKnown();
  evidence.note(A, true);
  Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);
  uint16_t decides = 0;
  TEST_ASSERT_EQUAL((int)Test::EI_CHECK,
                    (int)Diagnosis::nextTest(dictionary, evidence, verdicts, decides));
  TEST_ASSERT_EQUAL_UINT16(5, decides);

  // The clock's bit came: three faults are cleared. The bank was not
  // asked, the check is still the one that would.
  evidence.note(fails[0], true);
  Diagnosis::judge(dictionary, evidence, verdicts);
  TEST_ASSERT_EQUAL((int)Test::EI_CHECK,
                    (int)Diagnosis::nextTest(dictionary, evidence, verdicts, decides));
  TEST_ASSERT_EQUAL_UINT16(2, decides);
}

// ---------------------------------------------------------------------------
// The Rev G dictionary, with evidence from the board model
// ---------------------------------------------------------------------------

namespace {

using DiagnosisKit::EI;
using DiagnosisKit::REV_G;

struct Diagnosed {
  Evidence evidence;
  Verdicts verdicts;
};

Diagnosed diagnose(BoardSim::ModelIMachine& machine) {
  Diagnosed result;
  result.evidence.clear();
  result.evidence.record(BoardSim::runProbes(machine));
  Diagnosis::judge(REV_G, result.evidence, result.verdicts);
  return result;
}

PartState stateIn(const Diagnosed& diagnosed, const char* ref, uint8_t board = 0) {
  const int index = partNamed(REV_G, ref, board);
  TEST_ASSERT_TRUE_MESSAGE(index >= 0, ref);
  return Diagnosis::stateOf(REV_G, diagnosed.verdicts, diagnosed.evidence, (uint8_t)index);
}

}  // namespace

void test_the_dictionary_fits_the_verdicts() {
  TEST_ASSERT_TRUE(REV_G.classCount <= Diagnosis::MAX_CLASSES);
}

void test_a_healthy_rev_g_clears_every_fault_a_probe_sees() {
  BoardSim::RevGMachine machine;
  const Diagnosed diagnosed = diagnose(machine);
  for (uint16_t fault = 0; fault < REV_G.classCount; fault++) {
    TEST_ASSERT_EQUAL((int)Verdict::CLEARED, (int)diagnosed.verdicts.of(fault));
  }
  uint8_t counts[(uint8_t)PartState::COUNT] = {0};
  for (uint8_t i = 0; i < REV_G.partCount; i++) {
    counts[(uint8_t)Diagnosis::stateOf(REV_G, diagnosed.verdicts, diagnosed.evidence, i)]++;
  }
  TEST_ASSERT_EQUAL_UINT8(0, counts[(uint8_t)PartState::SUSPECT]);
  TEST_ASSERT_EQUAL_UINT8(0, counts[(uint8_t)PartState::NOT_TESTED]);
  TEST_ASSERT_EQUAL_UINT8(0, counts[(uint8_t)PartState::PARTLY_TESTED]);
  // 125: seven parts more than before inputs could hold their line (Z1, Z2,
  // Z7, Z27, Z28, Z42, Z43): an input of each, shorted inside, holds a line a
  // probe reads. Three more since pull-ups are parts: R50, R51 and R58, the
  // pull-ups of INT*, WAIT* and TEST*, each of which the bus check reads.
  TEST_ASSERT_EQUAL_UINT8(125, counts[(uint8_t)PartState::TESTED_GOOD]);
  // The Z80, the video chain, the power supply: nothing was asked of them.
  TEST_ASSERT_EQUAL_UINT8(REV_G.partCount - 125, counts[(uint8_t)PartState::NOT_REACHED]);

  uint16_t decides = 0;
  TEST_ASSERT_EQUAL((int)Test::NONE, (int)Diagnosis::nextTest(REV_G, diagnosed.evidence,
                                                              diagnosed.verdicts, decides));
}

void test_one_dead_dram_is_the_only_suspect_and_the_rest_is_tested_good() {
  BoardSim::RevGMachine machine;
  machine.board.faultPin(machine.part("Z19"), 14, BoardSim::PinFault::OPEN);
  const Diagnosed diagnosed = diagnose(machine);
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)stateIn(diagnosed, "Z19"));
  uint8_t suspects = 0;
  for (uint8_t i = 0; i < REV_G.partCount; i++) {
    suspects = (uint8_t)(suspects +
                         (Diagnosis::tallyOf(REV_G, diagnosed.verdicts, i).suspect != 0 ? 1 : 0));
  }
  TEST_ASSERT_EQUAL_UINT8(1, suspects);
  TEST_ASSERT_EQUAL((int)PartState::TESTED_GOOD, (int)stateIn(diagnosed, "Z20"));
  TEST_ASSERT_EQUAL((int)PartState::TESTED_GOOD, (int)stateIn(diagnosed, "Z35"));

  bool everything = false;
  Diagnosis::explainsAtOnce(REV_G, diagnosed.evidence, diagnosed.verdicts,
                            (uint8_t)partNamed(REV_G, "Z19", 0), everything);
  TEST_ASSERT_TRUE(everything);
}

void test_a_data_line_held_low_leaves_the_parts_on_it_and_clears_the_memories() {
  BoardSim::RevGMachine machine;
  machine.board.stickNet(machine.bus.netOfData(7), BoardSim::L0);
  const Diagnosed diagnosed = diagnose(machine);
  // What the coverage document lists for D7 held low.
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)stateIn(diagnosed, "J4"));
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)stateIn(diagnosed, "Z75"));
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)stateIn(diagnosed, "Z67"));
  // So are the chips with an input on the line: bit 7 of the DRAM and of the
  // video RAM. One of them, shorted inside, holds the line as the connector
  // does, and no probe tells which.
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)stateIn(diagnosed, "Z13"));
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)stateIn(diagnosed, "Z63"));
  // The ROM only drives the line, and failed with it. Nothing says it is bad
  // and nothing can say it is good: undecided, and not on the list.
  TEST_ASSERT_EQUAL((int)PartState::UNDECIDED, (int)stateIn(diagnosed, "Z33"));
  // Bit 3 was not touched by any of it.
  TEST_ASSERT_EQUAL((int)PartState::TESTED_GOOD, (int)stateIn(diagnosed, "Z19"));
  uint8_t suspects = 0;
  for (uint8_t i = 0; i < REV_G.partCount; i++) {
    suspects = (uint8_t)(suspects +
                         (Diagnosis::tallyOf(REV_G, diagnosed.verdicts, i).suspect != 0 ? 1 : 0));
  }
  // J4, Z13, Z44, Z60, Z63, Z67, Z75, Z76 and the keyboard's Z4
  TEST_ASSERT_EQUAL_UINT8(9, suspects);

  Probes::Set left = diagnosed.evidence.failed;
  Diagnosis::removeExplained(REV_G, diagnosed.verdicts, left);
  TEST_ASSERT_TRUE(left.empty());
}

void test_two_faults_at_once_are_two_suspects_each_for_its_own_failure() {
  BoardSim::RevGMachine machine;
  machine.board.faultPin(machine.part("Z19"), 14, BoardSim::PinFault::OPEN);  // DRAM bit 3
  machine.board.removePart(machine.part("Z45"));                              // video RAM bit 3
  const Diagnosed diagnosed = diagnose(machine);
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)stateIn(diagnosed, "Z19"));
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)stateIn(diagnosed, "Z45"));

  Probes::Set explained;
  Diagnosis::explainedBy(REV_G, diagnosed.evidence, diagnosed.verdicts,
                         (uint8_t)partNamed(REV_G, "Z19", 0), explained);
  TEST_ASSERT_TRUE(explained.has(Probes::id(Probes::DRAM_BIT, 3)));
  TEST_ASSERT_FALSE(explained.has(Probes::id(Probes::VIDEO_BIT, 3)));
  bool everything = true;
  Diagnosis::explainsAtOnce(REV_G, diagnosed.evidence, diagnosed.verdicts,
                            (uint8_t)partNamed(REV_G, "Z45", 0), everything);
  TEST_ASSERT_FALSE(everything);

  Probes::Set left = diagnosed.evidence.failed;
  Diagnosis::removeExplained(REV_G, diagnosed.verdicts, left);
  TEST_ASSERT_TRUE(left.empty());
}

void test_a_fault_that_goes_away_keeps_its_suspect() {
  // Failed on one run, passed on the next: Z19 stays a suspect.
  BoardSim::RevGMachine machine;
  machine.board.faultPin(machine.part("Z19"), 14, BoardSim::PinFault::OPEN);
  Diagnosed diagnosed = diagnose(machine);
  machine.board.clearFaults();
  diagnosed.evidence.record(BoardSim::runProbes(machine));
  Diagnosis::judge(REV_G, diagnosed.evidence, diagnosed.verdicts);
  TEST_ASSERT_TRUE(diagnosed.evidence.comesAndGoes(Probes::id(Probes::DRAM_BIT, 3)));
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)stateIn(diagnosed, "Z19"));
  TEST_ASSERT_EQUAL((int)PartState::TESTED_GOOD, (int)stateIn(diagnosed, "Z20"));
}

void test_a_sample_of_all_faults_leads_back_to_the_part() {
  // Every fault there is goes through this with scripts/diagnosis/verify.cpp
  // when the dictionary is written (some minutes of processor time in this
  // build). Here, every 89th.
  BoardSim::ModelIMachine first(BoardSim::Revision::G, false);
  const std::vector<BoardSim::Fault> faults = BoardSim::allFaults(first);
  const size_t count = faults.size();
  TEST_ASSERT_TRUE(count > 2000);
  uint8_t seen = 0;
  for (size_t index = 1; index < count; index += 89) {
    const BoardSim::FaultOutcome outcome =
        BoardSim::checkFault<BoardSim::RevGMachine>(REV_G, index);
    // The fault by its number and in words: "fault 1247: Main board Z19 pin 14 low".
    BoardSim::FaultText text;
    BoardSim::describe(first, faults[index], text);
    char message[112];
    snprintf(message, sizeof(message), "fault %u: %s %s %s", (unsigned)index, text.board, text.part,
             text.what);
    TEST_ASSERT_TRUE_MESSAGE(outcome.right(), message);
    if (outcome.seen) {
      seen++;
      // At most the widest class of parts-coverage.md: a line held, and every
      // chip with an input on it.
      TEST_ASSERT_TRUE_MESSAGE(outcome.suspects >= 1 && outcome.suspects <= 16, message);
    } else {
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, outcome.suspects, message);
    }
  }
  TEST_ASSERT_TRUE(seen >= 8);  // the sample is not all faults nothing sees
}

void test_a_sample_of_the_interface_faults_leads_back_to_the_part() {
  // The same for an Expansion Interface alone and its own table: every
  // 173rd of its faults here, all of them when the table is written.
  BoardSim::EiMachine first(false);
  const std::vector<BoardSim::Fault> faults = BoardSim::allFaults(first);
  const size_t count = faults.size();
  TEST_ASSERT_TRUE(count > 1500);
  uint8_t seen = 0;
  for (size_t index = 1; index < count; index += 173) {
    const BoardSim::FaultOutcome outcome = BoardSim::checkFault<BoardSim::EiMachine>(EI, index);
    // The fault by its number and in words: "fault 1247: Main board Z19 pin 14 low".
    BoardSim::FaultText text;
    BoardSim::describe(first, faults[index], text);
    char message[112];
    snprintf(message, sizeof(message), "fault %u: %s %s %s", (unsigned)index, text.board, text.part,
             text.what);
    TEST_ASSERT_TRUE_MESSAGE(outcome.right(), message);
    if (outcome.seen) {
      seen++;
      // At most the widest class of parts-coverage.md: every bit of both
      // banks wrong - a line all sixteen RAM chips share, held, and each
      // chip's input on it with the drivers of the line.
      TEST_ASSERT_TRUE_MESSAGE(outcome.suspects >= 1 && outcome.suspects <= 34, message);
    } else {
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, outcome.suspects, message);
    }
  }
  TEST_ASSERT_TRUE(seen >= 3);
}

namespace {

// A cable with nothing at its other end, or a machine that is off: every
// read returns what the Mega's own pins hold - the pull-ups of the last
// byte written (docs/constraints.md, section 20).
struct EchoBus {
  uint8_t last = 0;
  uint8_t read(uint16_t) {
    return last;
  }
  void write(uint16_t, uint8_t value) {
    last = value;
  }
  uint8_t in(uint8_t) {
    return last;
  }
  void out(uint8_t, uint8_t value) {
    last = value;
  }
  void pull(uint8_t value) {
    last = value;
  }
};

}  // namespace

void test_a_machine_that_does_not_answer_is_told_from_one_with_a_fault() {
  // Nothing at the other end: every quick probe that can fail does.
  EchoBus echo;
  Probes::Findings findings;
  findings.clear();
  Probes::probeDecoding(echo, findings);
  Probes::probeVideoRam(echo, false, findings);
  Probes::probeDram(echo, 0, findings);
  Probes::probeModePort(echo, findings);
  Evidence silent = nothingKnown();
  silent.record(findings);
  TEST_ASSERT_TRUE(Diagnosis::nothingAnswers(silent));
  // And what would pass by that silence was not asked.
  TEST_ASSERT_FALSE(silent.ran(Probes::id(Probes::GAP_3000)));
  TEST_ASSERT_FALSE(silent.ran(Probes::id(Probes::CASSETTE_LATCH)));

  // The decoder out of its socket silences every memory - and port FF, which
  // it does not select, still answers. That is a fault of the board, not a
  // machine that is off.
  BoardSim::RevGMachine decoderGone;
  decoderGone.board.removePart(decoderGone.part("Z21"));
  const Diagnosed withoutDecoder = diagnose(decoderGone);
  TEST_ASSERT_TRUE(withoutDecoder.evidence.failed.has(Probes::id(Probes::ROM_DRIVEN)));
  TEST_ASSERT_TRUE(withoutDecoder.evidence.clears(Probes::id(Probes::MODE_LATCH)));
  TEST_ASSERT_FALSE(Diagnosis::nothingAnswers(withoutDecoder.evidence));

  // A data line held low breaks a lot, and the machine answers.
  BoardSim::RevGMachine shorted;
  shorted.board.stickNet(shorted.bus.netOfData(7), BoardSim::L0);
  TEST_ASSERT_FALSE(Diagnosis::nothingAnswers(diagnose(shorted).evidence));

  BoardSim::RevGMachine healthy;
  TEST_ASSERT_FALSE(Diagnosis::nothingAnswers(diagnose(healthy).evidence));
  TEST_ASSERT_FALSE(Diagnosis::nothingAnswers(nothingKnown()));
}

void test_the_machine_without_a_fault_has_no_suspect() {
  const BoardSim::FaultOutcome outcome = BoardSim::checkFault<BoardSim::RevGMachine>(REV_G, 0);
  TEST_ASSERT_FALSE(outcome.seen);
  TEST_ASSERT_EQUAL_UINT8(0, outcome.suspects);
  TEST_ASSERT_TRUE(outcome.right());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_with_nothing_known_nothing_is_cleared_and_nothing_suspected);
  RUN_TEST(test_a_pass_clears_the_faults_that_fail_it_and_no_other);
  RUN_TEST(test_other_evidence_is_kept_apart_from_tested);
  RUN_TEST(test_a_failure_suspects_every_fault_that_fails_it);
  RUN_TEST(test_a_pass_takes_a_suspect_away);
  RUN_TEST(test_each_failure_keeps_its_own_suspects);
  RUN_TEST(test_one_fault_that_explains_everything_is_said_to);
  RUN_TEST(test_a_fault_that_adds_nothing_stands_in_the_shadow);
  RUN_TEST(test_classes_that_explain_the_same_are_suspects_together);
  RUN_TEST(test_a_probe_that_passed_and_failed_clears_nothing);
  RUN_TEST(test_a_failure_nothing_explains_is_kept_not_dropped);
  RUN_TEST(test_findings_of_a_run_become_evidence);
  RUN_TEST(test_with_nothing_known_the_next_test_asks_about_the_most);
  RUN_TEST(test_with_suspects_the_next_test_is_the_one_that_splits_them);
  RUN_TEST(test_when_nothing_splits_the_suspects_the_next_test_asks_about_the_rest);
  RUN_TEST(test_when_every_probe_has_run_there_is_no_next_test);
  RUN_TEST(test_every_probe_group_has_a_test_that_asks_it);
  RUN_TEST(test_the_expansion_interface_is_asked_by_its_own_check);
  RUN_TEST(test_faults_only_the_interface_check_sees_make_it_the_next_test);
  RUN_TEST(test_the_dictionary_fits_the_verdicts);
  RUN_TEST(test_a_healthy_rev_g_clears_every_fault_a_probe_sees);
  RUN_TEST(test_one_dead_dram_is_the_only_suspect_and_the_rest_is_tested_good);
  RUN_TEST(test_a_data_line_held_low_leaves_the_parts_on_it_and_clears_the_memories);
  RUN_TEST(test_two_faults_at_once_are_two_suspects_each_for_its_own_failure);
  RUN_TEST(test_a_fault_that_goes_away_keeps_its_suspect);
  RUN_TEST(test_a_machine_that_does_not_answer_is_told_from_one_with_a_fault);
  RUN_TEST(test_the_machine_without_a_fault_has_no_suspect);
  RUN_TEST(test_a_sample_of_all_faults_leads_back_to_the_part);
  RUN_TEST(test_a_sample_of_the_interface_faults_leads_back_to_the_part);
  return UNITY_END();
}
