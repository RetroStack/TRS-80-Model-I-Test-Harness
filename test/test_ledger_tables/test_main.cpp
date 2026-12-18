// The table of parts the ledger judges by (LedgerTables.h), which the
// firmware's ledger and the replay of a log both choose with tableFor():
// for every board revision and every target, the table computed for those
// boards or none, and whether its boards have a map. A table of other
// boards would judge the findings wrongly. Then the Rev D/E table judged
// through the ledger (LedgerRead.h) on the Rev D model, as the firmware
// judges it.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "DiagnosisKit.h"
#include "LedgerRead.h"
#include "LedgerTables.h"
#include "PartLookup.h"
#include "boardsim/FaultCheck.h"
#include "boardsim/ProbeRun.h"

using Diagnosis::PartState;
using DiagnosisKit::evidenceOf;
using DiagnosisKit::partIndex;
using DiagnosisKit::REV_DE;
using FaultDictionary::Dictionary;
using PartLookup::checkedPart;
using Target::Kind;

void setUp() {}
void tearDown() {}

namespace {

static_assert((uint8_t)Kind::COUNT == 6, "a column of EXPECTED for each target");

// Which table a revision and a target are judged by, a row for each
// revision (BoardRevision's order) and a letter for each target
// (Target::Kind's: not looked at, nothing, Model I, Model I with an
// interface, an interface alone, the outward connector): G the Rev G's, P
// the Rev G's with an interface, E the interface's alone, D the Rev D/E's,
// '-' none.
const char* const EXPECTED[BOARD_REVISION_COUNT] = {
    "----E-",  // not set
    "----E-",  // Rev A: no table yet (TODO.md)
    "D-D-E-",  // Rev D: as a Model I, or a target not looked at yet; with an
               // interface the boards are not the table's
    "D-D-E-",  // Rev E: the same board to the model
    "GGGPEG",  // Rev G: as before 1.8.0
    "----E-",  // TEC 10 to 50: no table
    "----E-",
    "----E-",
    "----E-",
    "----E-",
};

// The letter of the table tableFor() gives, or '-'.
char tableOf(Kind target, BoardRevision revision) {
  Dictionary table;
  if (!Ledger::tableFor(target, revision, table)) {
    return '-';
  }
  const struct {
    char letter;
    Dictionary dictionary;
  } known[] = {{'G', DictionaryRevG::dictionary()},
               {'P', DictionaryRevGEi::dictionary()},
               {'E', DictionaryEi::dictionary()},
               {'D', DictionaryRevDE::dictionary()}};
  for (const auto& one : known) {
    if (table.parts == one.dictionary.parts) {
      TEST_ASSERT_EQUAL_UINT8(one.dictionary.partCount, table.partCount);
      TEST_ASSERT_EQUAL_UINT16(one.dictionary.classCount, table.classCount);
      return one.letter;
    }
  }
  TEST_FAIL_MESSAGE("a table that is none of the four");
  return '?';
}

// The ledger of `machine` judged by the table of `target` and `revision`.
template <typename Machine>
void judgedBy(Kind target, BoardRevision revision, Machine& machine, Ledger::Judged& judged,
              Dictionary& table) {
  TEST_ASSERT_TRUE(Ledger::tableFor(target, revision, table));
  Ledger::judgeLedger(table, evidenceOf(machine), judged);
}

}  // namespace

void test_every_revision_and_target_is_judged_by_its_own_boards_table_or_none() {
  for (uint8_t revision = 0; revision < BOARD_REVISION_COUNT; revision++) {
    char row[(uint8_t)Kind::COUNT + 1];
    for (uint8_t target = 0; target < (uint8_t)Kind::COUNT; target++) {
      row[target] = tableOf((Kind)target, (BoardRevision)revision);
    }
    row[(uint8_t)Kind::COUNT] = '\0';
    char message[24];
    snprintf(message, sizeof(message), "board revision %u", revision);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(EXPECTED[revision], row, message);
  }
}

// The site has maps of the Rev G main board, its keyboard and the
// interface (MapLink.h): a table of those has its map, the Rev D/E table
// none, and there is no map without a table.
void test_a_map_only_where_the_tables_boards_have_one() {
  for (uint8_t revision = 0; revision < BOARD_REVISION_COUNT; revision++) {
    for (uint8_t target = 0; target < (uint8_t)Kind::COUNT; target++) {
      const char table = EXPECTED[revision][target];
      char message[40];
      snprintf(message, sizeof(message), "board revision %u, target %u", revision, target);
      TEST_ASSERT_EQUAL_MESSAGE(table == 'G' || table == 'P' || table == 'E',
                                Ledger::hasMap((Kind)target, (BoardRevision)revision), message);
    }
  }
}

void test_a_healthy_rev_d_has_no_suspect_and_no_part_left_untested() {
  BoardSim::RevDMachine machine;
  Ledger::Judged judged;
  Dictionary table;
  judgedBy(Kind::MODEL_I, BoardRevision::REV_D, machine, judged, table);
  TEST_ASSERT_EQUAL_UINT8(0, judged.counts[(uint8_t)PartState::SUSPECT]);
  TEST_ASSERT_EQUAL_UINT8(0, judged.counts[(uint8_t)PartState::UNDECIDED]);
  TEST_ASSERT_EQUAL_UINT8(0, judged.counts[(uint8_t)PartState::NOT_TESTED]);
  TEST_ASSERT_EQUAL_UINT8(0, judged.counts[(uint8_t)PartState::PARTLY_TESTED]);
  // 125 tested good and the rest out of reach - the Z80, the video chain,
  // the power supply - as on a healthy Rev G (test_diagnosis).
  TEST_ASSERT_EQUAL_UINT8(125, judged.counts[(uint8_t)PartState::TESTED_GOOD]);
  TEST_ASSERT_EQUAL_UINT8(table.partCount - 125, judged.counts[(uint8_t)PartState::NOT_REACHED]);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)PartState::TESTED_GOOD, judged.states[partIndex(table, "Z19")]);
}

// The output of the DRAM of bit 3 open: that chip is the one suspect, on a
// Rev E as on a Rev D - the same table - and with the target not looked at
// yet as with a Model I.
void test_a_rev_d_or_e_dram_whose_output_is_open_is_the_one_suspect() {
  BoardSim::RevDMachine machine;
  machine.board.faultPin(checkedPart(machine, "Z19"), 14, BoardSim::PinFault::OPEN);
  Ledger::Judged judged;
  Dictionary table;
  judgedBy(Kind::UNKNOWN, BoardRevision::REV_E, machine, judged, table);
  TEST_ASSERT_TRUE(table.parts == REV_DE.parts);
  TEST_ASSERT_EQUAL_UINT8(1, judged.counts[(uint8_t)PartState::SUSPECT]);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)PartState::SUSPECT, judged.states[partIndex(table, "Z19")]);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)PartState::TESTED_GOOD, judged.states[partIndex(table, "Z20")]);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)PartState::TESTED_GOOD, judged.states[partIndex(table, "Z35")]);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_every_revision_and_target_is_judged_by_its_own_boards_table_or_none);
  RUN_TEST(test_a_map_only_where_the_tables_boards_have_one);
  RUN_TEST(test_a_healthy_rev_d_has_no_suspect_and_no_part_left_untested);
  RUN_TEST(test_a_rev_d_or_e_dram_whose_output_is_open_is_the_one_suspect);
  return UNITY_END();
}
