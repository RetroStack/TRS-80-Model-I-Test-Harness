// The parts ledger (LedgerRead.h) on the Rev G table, with evidence from the
// board model: what a reader is told and in which order. The suspects come
// the most telling first, twelve by name and the rest as a count; a swap is
// offered only when no test is left that would decide, or that test has
// run; a failure that has passed as well is told as coming and going; and a
// board without a table gets its failures and nothing else.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "LedgerRead.h"
#include "boardsim/FaultCheck.h"
#include "boardsim/ProbeRun.h"
#include "dictionaries/DictionaryRevG.h"

using Diagnosis::PartState;
using Diagnosis::Test;
using FaultDictionary::Dictionary;
using Ledger::Failure;

void setUp() {}
void tearDown() {}

namespace {

const Dictionary REV_G = DictionaryRevG::dictionary();

// A reader that keeps what it is told.
struct Told : Ledger::Reader {
  static const uint8_t MAX = 40;
  char kinds[64];  // one letter per call, in order: see the members below
  uint8_t calls;
  bool noTableSeen;
  uint8_t byState[(uint8_t)PartState::COUNT];
  char suspects[MAX][12];
  bool alone[MAX];
  uint8_t suspectCount;
  uint8_t more;
  bool offered;
  char offerPart[12];
  char offerWith[12];
  uint8_t notExplained;
  uint8_t comesAndGoes;
  uint8_t withoutTable;
  char comesAndGoesText[40];
  Test nextTest;

  Told() : calls(0), noTableSeen(false), suspectCount(0), more(0), offered(false) {
    memset(kinds, 0, sizeof(kinds));
    memset(byState, 0, sizeof(byState));
    notExplained = comesAndGoes = withoutTable = 0;
    comesAndGoesText[0] = '\0';
    nextTest = Test::NONE;
  }
  void kind(char k) {
    if (calls < sizeof(kinds) - 1) {
      kinds[calls++] = k;
    }
  }

  void noTable() override {
    kind('T');
    noTableSeen = true;
  }
  void counts(const uint8_t* states) override {
    kind('C');
    memcpy(byState, states, sizeof(byState));
  }
  void nothingAnswers() override {
    kind('N');
  }
  void interfaceSilent() override {
    kind('I');
  }
  void swapPending(const char*, const char*, SwapCheck::Outcome, uint8_t) override {
    kind('P');
  }
  void swapOffer(const char* part, const char* with, const char*, uint8_t, uint8_t) override {
    kind('O');
    offered = true;
    strncpy(offerPart, part, sizeof(offerPart) - 1);
    offerPart[sizeof(offerPart) - 1] = '\0';
    strncpy(offerWith, with, sizeof(offerWith) - 1);
    offerWith[sizeof(offerWith) - 1] = '\0';
  }
  void suspect(const char* part, const char*, const char*, bool isAlone) override {
    kind('S');
    if (suspectCount < MAX) {
      strncpy(suspects[suspectCount], part, sizeof(suspects[0]) - 1);
      suspects[suspectCount][sizeof(suspects[0]) - 1] = '\0';
      alone[suspectCount] = isAlone;
      suspectCount++;
    }
  }
  void moreSuspects(uint8_t count) override {
    kind('M');
    more = count;
  }
  void failure(const char* what, Failure failure) override {
    kind('F');
    if (failure == Failure::NOT_EXPLAINED) {
      notExplained++;
    } else if (failure == Failure::COMES_AND_GOES) {
      comesAndGoes++;
      strncpy(comesAndGoesText, what, sizeof(comesAndGoesText) - 1);
      comesAndGoesText[sizeof(comesAndGoesText) - 1] = '\0';
    } else {
      withoutTable++;
    }
  }
  void next(Test test, uint16_t) override {
    kind('X');
    nextTest = test;
  }
  void stateBegin(PartState, uint8_t) override {
    kind('B');
  }
  void word(const char*) override {}
  void stateEnd() override {
    kind('E');
  }

  int indexOf(const char* part) const {
    for (uint8_t i = 0; i < suspectCount; i++) {
      if (strcmp(suspects[i], part) == 0) {
        return i;
      }
    }
    return -1;
  }
};

bool noResult(TestArea) {
  return false;
}
bool everyResult(TestArea) {
  return true;
}

SwapCheck::Swap noSwap() {
  SwapCheck::Swap swap;
  swap.clear();
  return swap;
}

Diagnosis::Evidence evidenceOf(BoardSim::RevGMachine& machine) {
  Diagnosis::Evidence evidence;
  evidence.clear();
  evidence.record(BoardSim::runProbes(machine));
  return evidence;
}

void read(Told& told, const Diagnosis::Evidence& evidence, bool (*hasResult)(TestArea),
          const Dictionary* table = &REV_G) {
  Ledger::readLedger(told, table, evidence, noSwap(), 0, hasResult);
}

}  // namespace

// D7 held low leaves six suspects, each of which explains all five of its
// failures; a dead DRAM beside it adds suspects that explain fewer. The six
// come before the DRAM.
void test_the_suspects_come_the_most_telling_first() {
  BoardSim::RevGMachine machine;
  machine.board.stickNet(machine.bus.netOfData(7), BoardSim::L0);
  machine.board.faultPin(machine.part("Z19"), 14, BoardSim::PinFault::OPEN);
  Told told;
  read(told, evidenceOf(machine), noResult);

  const int dram = told.indexOf("Z19");
  TEST_ASSERT_TRUE_MESSAGE(dram >= 0, "the dead DRAM is a suspect");
  static const char* const onD7[] = {"J4", "Z44", "Z60", "Z67", "Z75", "kb.Z4"};
  for (uint8_t i = 0; i < sizeof(onD7) / sizeof(onD7[0]); i++) {
    const int at = told.indexOf(onD7[i]);
    TEST_ASSERT_TRUE_MESSAGE(at >= 0 && at < dram, onD7[i]);
  }
}

// One failure that many parts could have caused: twelve are named, and the
// rest are counted, so that the screen and the log stay within bounds.
void test_twelve_suspects_are_named_and_the_rest_counted() {
  uint8_t probe = 0;
  uint8_t most = 0;
  for (uint8_t p = 0; p < Probes::COUNT; p++) {
    Diagnosis::Evidence evidence;
    evidence.clear();
    Probes::Findings findings;
    findings.clear();
    findings.note(p, false);
    evidence.record(findings);
    Told told;
    read(told, evidence, noResult);
    if (told.byState[(uint8_t)PartState::SUSPECT] > most) {
      most = told.byState[(uint8_t)PartState::SUSPECT];
      probe = p;
    }
  }
  TEST_ASSERT_TRUE_MESSAGE(most > Ledger::SUSPECTS_LISTED,
                           "some single failure has more than twelve suspects");

  Diagnosis::Evidence evidence;
  evidence.clear();
  Probes::Findings findings;
  findings.clear();
  findings.note(probe, false);
  evidence.record(findings);
  Told told;
  read(told, evidence, noResult);
  TEST_ASSERT_EQUAL_UINT8(Ledger::SUSPECTS_LISTED, told.suspectCount);
  TEST_ASSERT_EQUAL_UINT8(most - Ledger::SUSPECTS_LISTED, told.more);
  // Named before counted.
  TEST_ASSERT_TRUE(strchr(told.kinds, 'M') > strrchr(told.kinds, 'S'));
}

// A dead DRAM with every probe run: no test is left that would decide, and
// its swap with a 4116 that is tested good is offered. Without the ROM's
// probes ROM Detection is the next test, and the swap waits until it has a
// result.
void test_a_swap_is_offered_only_when_no_test_is_left_or_it_has_run() {
  BoardSim::RevGMachine machine;
  machine.board.faultPin(machine.part("Z19"), 14, BoardSim::PinFault::OPEN);
  const Diagnosis::Evidence all = evidenceOf(machine);
  Told everything;
  read(everything, all, noResult);
  TEST_ASSERT_EQUAL((int)Test::NONE, (int)everything.nextTest);
  TEST_ASSERT_TRUE(everything.offered);
  TEST_ASSERT_EQUAL_STRING("Z19", everything.offerPart);
  TEST_ASSERT_EQUAL_STRING("Z18", everything.offerWith);

  Diagnosis::Evidence withoutRom;
  withoutRom.clear();
  const Probes::Findings asked = BoardSim::runProbes(machine);
  Probes::Findings findings;
  findings.clear();
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    uint8_t index = 0;
    if (asked.ran.has(probe) && Probes::groupOf(probe, index) != Probes::ROM_AREA) {
      findings.note(probe, !asked.failed.has(probe));
    }
  }
  withoutRom.record(findings);
  Told waiting;
  read(waiting, withoutRom, noResult);
  TEST_ASSERT_EQUAL((int)Test::ROM_DETECTION, (int)waiting.nextTest);
  TEST_ASSERT_FALSE(waiting.offered);
  Told ran;
  read(ran, withoutRom, everyResult);
  TEST_ASSERT_TRUE(ran.offered);
}

// Failed on one run and passed on the next: told as coming and going, and
// the part stays a suspect.
void test_a_failure_that_has_passed_as_well_comes_and_goes() {
  BoardSim::RevGMachine machine;
  machine.board.faultPin(machine.part("Z19"), 14, BoardSim::PinFault::OPEN);
  Diagnosis::Evidence evidence = evidenceOf(machine);
  machine.board.clearFaults();
  evidence.record(BoardSim::runProbes(machine));
  Told told;
  read(told, evidence, noResult);
  TEST_ASSERT_EQUAL_UINT8(1, told.comesAndGoes);
  TEST_ASSERT_NOT_NULL(strstr(told.comesAndGoesText, "bit 3"));
  TEST_ASSERT_TRUE(told.indexOf("Z19") >= 0);
}

// The order the header promises: counts, offer, suspects, failures, next
// test, parts by state.
void test_the_reader_is_told_in_one_order() {
  BoardSim::RevGMachine machine;
  machine.board.faultPin(machine.part("Z19"), 14, BoardSim::PinFault::OPEN);
  Diagnosis::Evidence evidence = evidenceOf(machine);
  machine.board.clearFaults();
  evidence.record(BoardSim::runProbes(machine));
  Told told;
  read(told, evidence, everyResult);
  const char* order = "COSFXB";
  const char* previous = told.kinds;
  for (const char* k = order; *k != '\0'; k++) {
    const char* at = strchr(told.kinds, *k);
    TEST_ASSERT_NOT_NULL_MESSAGE(at, told.kinds);
    TEST_ASSERT_TRUE_MESSAGE(at >= previous, told.kinds);
    previous = at;
  }
}

// A board without a table: the failures, as such, and no counts.
void test_without_a_table_only_the_failures_are_told() {
  BoardSim::RevGMachine machine;
  machine.board.faultPin(machine.part("Z19"), 14, BoardSim::PinFault::OPEN);
  const Diagnosis::Evidence evidence = evidenceOf(machine);
  Told told;
  read(told, evidence, noResult, nullptr);
  TEST_ASSERT_TRUE(told.noTableSeen);
  TEST_ASSERT_EQUAL_CHAR('T', told.kinds[0]);
  TEST_ASSERT_NULL(strchr(told.kinds, 'C'));
  TEST_ASSERT_NULL(strchr(told.kinds, 'S'));
  TEST_ASSERT_TRUE(told.withoutTable > 0);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_suspects_come_the_most_telling_first);
  RUN_TEST(test_twelve_suspects_are_named_and_the_rest_counted);
  RUN_TEST(test_a_swap_is_offered_only_when_no_test_is_left_or_it_has_run);
  RUN_TEST(test_a_failure_that_has_passed_as_well_comes_and_goes);
  RUN_TEST(test_the_reader_is_told_in_one_order);
  RUN_TEST(test_without_a_table_only_the_failures_are_told);
  return UNITY_END();
}
