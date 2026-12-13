// The fault dictionary of a Rev G with its Expansion Interface: the table
// the firmware reads when both are on the cable (Ledger.cpp).
//
// It is a table of its own and not the two boards' tables side by side.
// The last test here shows why: a fault that makes one board answer where
// the other's memory is passes a probe it fails when its board is alone.
//
// The machine is the Rev G model with the interface's model on its
// connector, asked what the firmware asks there: the bus check, hardware
// detection's quick probes with 48K, and the EI Check's clock.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "Diagnosis.h"
#include "DiagnosisKit.h"
#include "PartLookup.h"
#include "boardsim/FaultCheck.h"
#include "boardsim/ProbeRun.h"
#include "dictionaries/DictionaryEi.h"
#include "dictionaries/DictionaryRevGEi.h"

using BoardSim::RevGWithEiMachine;
using Diagnosis::PartState;
using FaultDictionary::Dictionary;
using PartLookup::checkedEiPart;
using PartLookup::checkedPart;

void setUp() {}
void tearDown() {}

namespace {

using DiagnosisKit::PAIR;
const Dictionary& EI_ALONE = DiagnosisKit::EI;

struct Judged {
  Diagnosis::Evidence evidence;
  Diagnosis::Verdicts verdicts;
};

Judged judge(RevGWithEiMachine& machine) {
  Judged judged;
  judged.evidence.clear();
  judged.evidence.record(BoardSim::allProbes(machine));
  Diagnosis::judge(PAIR, judged.evidence, judged.verdicts);
  return judged;
}

PartState stateOf(const Judged& judged, const char* ref, uint8_t board) {
  return Diagnosis::stateOf(PAIR, judged.verdicts, judged.evidence,
                            DiagnosisKit::partIndex(PAIR, ref, board));
}

PartState ofInterface(const Judged& judged, const char* ref) {
  return stateOf(judged, ref, FaultDictionary::EXPANSION_INTERFACE);
}

PartState ofMainBoard(const Judged& judged, const char* ref) {
  return stateOf(judged, ref, FaultDictionary::MAIN_BOARD);
}

// The parts suspected on one board.
uint8_t suspectsOn(const Judged& judged, uint8_t board) {
  uint8_t count = 0;
  for (uint8_t i = 0; i < PAIR.partCount; i++) {
    FaultDictionary::Part part;
    FaultDictionary::partAt(PAIR, i, part);
    if (part.board == board && Diagnosis::tallyOf(PAIR, judged.verdicts, i).suspect != 0) {
      count++;
    }
  }
  return count;
}

}  // namespace

void test_the_table_has_the_parts_of_all_three_boards() {
  TEST_ASSERT_TRUE(BoardSim::dictionaryPart(PAIR, "Z19", FaultDictionary::MAIN_BOARD) >= 0);
  TEST_ASSERT_TRUE(BoardSim::dictionaryPart(PAIR, "Z4", FaultDictionary::KEYBOARD) >= 0);
  TEST_ASSERT_TRUE(BoardSim::dictionaryPart(PAIR, "Z19", FaultDictionary::EXPANSION_INTERFACE) >=
                   0);
  // The cable is on the main board's connector; the interface's is the
  // same wires and is not listed a second time.
  TEST_ASSERT_TRUE(BoardSim::dictionaryPart(PAIR, "J4", FaultDictionary::MAIN_BOARD) >= 0);
  TEST_ASSERT_EQUAL(-1, BoardSim::dictionaryPart(PAIR, "J2", FaultDictionary::EXPANSION_INTERFACE));
  // "Clock" is a sheet of both schematics. Only the main board's is seen
  // working when the machine runs its ROM.
  FaultDictionary::Part part;
  FaultDictionary::partAt(PAIR, DiagnosisKit::partIndex(PAIR, "Y1"), part);
  TEST_ASSERT_EQUAL_UINT8(FaultDictionary::SEEN_WORKING, part.evidence);
  FaultDictionary::partAt(
      PAIR, DiagnosisKit::partIndex(PAIR, "Y1", FaultDictionary::EXPANSION_INTERFACE), part);
  TEST_ASSERT_EQUAL_UINT8(FaultDictionary::NOT_REACHED, part.evidence);
}

void test_a_healthy_pair_has_no_suspect_on_either_board() {
  RevGWithEiMachine machine(false);
  const Judged judged = judge(machine);
  TEST_ASSERT_TRUE(judged.evidence.failed.empty());
  TEST_ASSERT_EQUAL_UINT8(0, suspectsOn(judged, FaultDictionary::MAIN_BOARD));
  TEST_ASSERT_EQUAL_UINT8(0, suspectsOn(judged, FaultDictionary::EXPANSION_INTERFACE));
  TEST_ASSERT_EQUAL((int)PartState::TESTED_GOOD, (int)ofInterface(judged, "Z13"));
  // Z24 is a 4518, CMOS: an open input of it floats and may read right, and
  // no probe clears that. Partly tested is as far as it goes.
  TEST_ASSERT_EQUAL((int)PartState::PARTLY_TESTED, (int)ofInterface(judged, "Z24"));
  TEST_ASSERT_EQUAL((int)PartState::TESTED_GOOD, (int)ofMainBoard(judged, "Z19"));
}

void test_a_ram_chip_of_the_interface_is_named_there_and_the_main_board_is_left_alone() {
  RevGWithEiMachine machine(false);
  machine.board.removePart(checkedEiPart(machine, "Z13"));  // 8000, bit 3
  const Judged judged = judge(machine);
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)ofInterface(judged, "Z13"));
  TEST_ASSERT_EQUAL((int)PartState::TESTED_GOOD, (int)ofInterface(judged, "Z12"));
  TEST_ASSERT_EQUAL_UINT8(0, suspectsOn(judged, FaultDictionary::MAIN_BOARD));
  // The chip of the same bit on the main board is another chip.
  TEST_ASSERT_EQUAL((int)PartState::TESTED_GOOD, (int)ofMainBoard(judged, "Z19"));
}

void test_a_ram_chip_of_the_main_board_is_named_there_and_the_interface_is_left_alone() {
  RevGWithEiMachine machine(false);
  machine.board.faultPin(checkedPart(machine, "Z19"), 14, BoardSim::PinFault::OPEN);  // 4000, bit 3
  const Judged judged = judge(machine);
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)ofMainBoard(judged, "Z19"));
  TEST_ASSERT_EQUAL_UINT8(0, suspectsOn(judged, FaultDictionary::EXPANSION_INTERFACE));
  TEST_ASSERT_EQUAL((int)PartState::TESTED_GOOD, (int)ofInterface(judged, "Z13"));
}

void test_a_line_both_boards_share_makes_suspects_on_both() {
  // D7 held low by the interface's status buffer. Everything on D7 fails,
  // on both boards, and what can hold the line is on both.
  RevGWithEiMachine machine(false);
  machine.board.faultPin(checkedEiPart(machine, "Z49"), 11, BoardSim::PinFault::STUCK_LOW);
  const Judged judged = judge(machine);
  TEST_ASSERT_TRUE(judged.evidence.failed.has(Probes::id(Probes::DATA_NOT_LOW, 7)));
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)ofInterface(judged, "Z49"));
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)ofMainBoard(judged, "J4"));
  TEST_ASSERT_TRUE(suspectsOn(judged, FaultDictionary::MAIN_BOARD) > 0);
}

void test_a_sample_of_the_pairs_faults_leads_back_to_the_part() {
  // Every 743rd of them here; all of them when the table is written.
  RevGWithEiMachine first(false);
  const std::vector<BoardSim::Fault> faults = BoardSim::allFaults(first);
  const size_t count = faults.size();
  TEST_ASSERT_TRUE(count > 3500);
  for (size_t index = 1; index < count; index += 743) {
    const BoardSim::FaultOutcome outcome = BoardSim::checkFault<RevGWithEiMachine>(PAIR, index);
    // The fault by its number and in words: "fault 1247: Main board Z19 pin 14 low".
    BoardSim::FaultText text;
    BoardSim::describe(first, faults[index], text);
    char message[112];
    snprintf(message, sizeof(message), "fault %u: %s %s %s", (unsigned)index, text.board, text.part,
             text.what);
    TEST_ASSERT_TRUE_MESSAGE(outcome.right(), message);
  }
}

void test_why_the_interfaces_own_table_is_not_used_next_to_a_model_i() {
  // A15 shorted to ground on the connector. With the interface alone
  // nothing answers at C000 then: the access goes to 4000, where it has no
  // memory. Its own table knows the fault by that. With a Model I on the
  // cable the main board's memory is at 4000 and answers: the probes of the
  // upper bank pass, and that table would clear the connector.
  BoardSim::EiMachine alone(false);
  alone.board.stickNet(alone.board.connectorNet(alone.ei, "J2", 7), BoardSim::L0);
  const Probes::Findings foundAlone = BoardSim::runEiProbes(alone);
  const uint8_t upperBit0 = Probes::id(Probes::DRAM_BIT, 16);
  TEST_ASSERT_TRUE(foundAlone.failed.has(upperBit0));

  RevGWithEiMachine pair(false);
  pair.board.stickNet(pair.board.connectorNet(pair.main, "J4", 7), BoardSim::L0);
  const Judged judged = judge(pair);
  TEST_ASSERT_TRUE(judged.evidence.passed.has(upperBit0));
  TEST_ASSERT_FALSE(judged.evidence.failed.has(upperBit0));

  // The table of the pair was computed with both boards there, and names
  // the connector.
  TEST_ASSERT_EQUAL((int)PartState::SUSPECT, (int)ofMainBoard(judged, "J4"));

  // The interface's own table knows the fault by exactly what it failed
  // alone. Given the findings of the pair, it clears it.
  int ownClass = -1;
  for (uint16_t c = 0; c < EI_ALONE.classCount; c++) {
    Probes::Set fails;
    FaultDictionary::probesOf(EI_ALONE, c, fails);
    if (memcmp(fails.bits, foundAlone.failed.bits, Probes::Set::BYTES) == 0) {
      ownClass = c;
    }
  }
  TEST_ASSERT_TRUE(ownClass >= 0);
  Diagnosis::Verdicts wrong;
  Diagnosis::judge(EI_ALONE, judged.evidence, wrong);
  TEST_ASSERT_EQUAL((int)Diagnosis::Verdict::CLEARED, (int)wrong.of((uint16_t)ownClass));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_table_has_the_parts_of_all_three_boards);
  RUN_TEST(test_a_healthy_pair_has_no_suspect_on_either_board);
  RUN_TEST(test_a_ram_chip_of_the_interface_is_named_there_and_the_main_board_is_left_alone);
  RUN_TEST(test_a_ram_chip_of_the_main_board_is_named_there_and_the_interface_is_left_alone);
  RUN_TEST(test_a_line_both_boards_share_makes_suspects_on_both);
  RUN_TEST(test_a_sample_of_the_pairs_faults_leads_back_to_the_part);
  RUN_TEST(test_why_the_interfaces_own_table_is_not_used_next_to_a_model_i);
  return UNITY_END();
}
