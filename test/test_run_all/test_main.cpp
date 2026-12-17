// Run all from Diagnosis (M1TestHarness/RunAll.h): what a run does at each
// visit of Diagnosis, and what the EEPROM keeps of it.
//
// A run opens the test the ledger names, one after the other, for as long
// as nobody needs to be there: it stops at the first FAIL - the operator
// sees it before anything else runs - on MENU, before the Keyboard tester
// and EI Writes, before a test it has had a verdict from already (or an
// INCONCLUSIVE the ledger asks for again would run for ever), and when the
// ledger has nothing left to ask. A reset cuts it short: what it had done is
// kept, and the start offers to go on with it; a run that ended offers
// nothing, and a block that does not check out is no run.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "RunAll.h"

using RunAll::Phase;
using RunAll::Run;
using RunAll::Step;
using SettingsStore::Status;

void setUp() {}
void tearDown() {}

namespace {

const uint8_t NONE = RunAll::NO_AREA;

uint8_t area(TestArea which) {
  return (uint8_t)which;
}

// The last result of each area, as Globals keeps them: none at all.
struct Kept {
  uint8_t of[TEST_AREA_COUNT];
  Kept() {
    memset(of, KEPT_NONE, sizeof(of));
  }
  Kept& with(TestArea which, uint8_t kept) {
    of[(uint8_t)which] = kept;
    return *this;
  }
};

Run running(uint8_t done = 0) {
  return {Phase::RUNNING, done};
}

void assertStep(Phase phase, uint8_t at, const Step& step) {
  TEST_ASSERT_EQUAL_UINT8((uint8_t)phase, (uint8_t)step.phase);
  TEST_ASSERT_EQUAL_UINT8(at, step.area);
}

// What a test that Diagnosis opened leaves of a run: its verdict landed.
void landed(Run& run, Kept& kept, TestArea which, uint8_t verdict) {
  kept.with(which, verdict);
  RunAll::land(run, area(which));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Phase::LANDED, (uint8_t)run.phase);
  run.phase = Phase::RUNNING;  // its countdown has begun (Globals.takeRunLanded())
}

}  // namespace

// Every test that runs by itself is opened as the ledger names it.
void test_a_run_opens_the_test_the_ledger_names() {
  const Kept kept;
  for (uint8_t next = 0; next < RunAll::AREAS; next++) {
    assertStep(Phase::RUNNING, next, RunAll::decide(running(), next, kept.of));
  }
}

// The Keyboard tester and EI Writes need the operator: the run stops before
// them, and names them.
void test_a_run_stops_before_a_test_that_needs_the_operator() {
  const Kept kept;
  assertStep(Phase::OPERATOR, area(TestArea::KEYBOARD),
             RunAll::decide(running(), area(TestArea::KEYBOARD), kept.of));
  assertStep(Phase::OPERATOR, area(TestArea::EI_WRITES),
             RunAll::decide(running(), area(TestArea::EI_WRITES), kept.of));
}

void test_a_run_is_done_when_nothing_is_left_to_ask() {
  const Kept kept;
  assertStep(Phase::DONE, NONE, RunAll::decide(running(0x7F), NONE, kept.of));
}

// The first FAIL stops the run at the test that failed, whatever the ledger
// names next: nothing runs before the operator has seen it.
void test_the_first_fail_stops_the_run_at_that_test() {
  Kept kept;
  Run run = running();
  landed(run, kept, TestArea::ROM, keptOf(TestOutcome::INCONCLUSIVE));
  assertStep(Phase::RUNNING, area(TestArea::DRAM),
             RunAll::decide(run, area(TestArea::DRAM), kept.of));
  landed(run, kept, TestArea::DRAM, keptOf(TestOutcome::FAIL));
  assertStep(Phase::FAIL, area(TestArea::DRAM), RunAll::decide(run, area(TestArea::VRAM), kept.of));
  assertStep(Phase::FAIL, area(TestArea::DRAM), RunAll::decide(run, NONE, kept.of));
}

// A FAIL found before the run - at the start's Bus Check - is no stop: the
// run was started with it on the page.
void test_a_fail_from_before_the_run_does_not_stop_it() {
  Kept kept;
  kept.with(TestArea::BUS_CHECK, keptOf(TestOutcome::FAIL));
  assertStep(Phase::RUNNING, area(TestArea::ROM),
             RunAll::decide(running(), area(TestArea::ROM), kept.of));
}

// A held MENU that stopped a test (ABORTED) stops the run there; MENU on a
// test's page, its countdown included, stops it before the next.
void test_menu_stops_the_run() {
  Kept kept;
  Run run = running();
  landed(run, kept, TestArea::VRAM, keptOf(NoVerdict::ABORTED));
  assertStep(Phase::MENU, area(TestArea::VRAM), RunAll::decide(run, area(TestArea::ROM), kept.of));

  Kept passed;
  Run counting = running();
  landed(counting, passed, TestArea::ROM, keptOf(TestOutcome::PASS));
  RunAll::menu(counting);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Phase::STOPPING, (uint8_t)counting.phase);
  assertStep(Phase::MENU, area(TestArea::DRAM),
             RunAll::decide(counting, area(TestArea::DRAM), passed.of));
  // MENU after the last test: the run is done all the same.
  assertStep(Phase::DONE, NONE, RunAll::decide(counting, NONE, passed.of));
}

// MENU outside a run, or after one, changes nothing.
void test_menu_outside_a_run_changes_nothing() {
  const Phase phases[] = {Phase::IDLE, Phase::OFFERED, Phase::DONE, Phase::OPERATOR,
                          Phase::HELD, Phase::FAIL,    Phase::MENU, Phase::AGAIN};
  for (Phase phase : phases) {
    Run run = {phase, 0x05};
    RunAll::menu(run);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)phase, (uint8_t)run.phase);
  }
}

// An INCONCLUSIVE, or a SKIPPED, that the ledger asks for again would loop:
// the run never opens a test twice.
void test_a_run_never_opens_a_test_twice() {
  Kept kept;
  Run run = running();
  landed(run, kept, TestArea::ROM, keptOf(TestOutcome::INCONCLUSIVE));
  assertStep(Phase::AGAIN, area(TestArea::ROM), RunAll::decide(run, area(TestArea::ROM), kept.of));

  Kept skipped;
  Run refused = running();
  landed(refused, skipped, TestArea::DETECTION, keptOf(NoVerdict::SKIPPED));
  assertStep(Phase::AGAIN, area(TestArea::DETECTION),
             RunAll::decide(refused, area(TestArea::DETECTION), skipped.of));
}

// A ledger that names ROM Detection, DRAM Tests and ROM Detection again:
// two tests run, the third stops the run.
void test_a_ledger_that_asks_round_and_round_stops_the_run() {
  Kept kept;
  Run run = running();
  const TestArea asked[] = {TestArea::ROM, TestArea::DRAM, TestArea::ROM};
  uint8_t opened = 0;
  for (TestArea next : asked) {
    const Step step = RunAll::decide(run, area(next), kept.of);
    if (step.phase != Phase::RUNNING) {
      assertStep(Phase::AGAIN, area(TestArea::ROM), step);
      break;
    }
    opened++;
    landed(run, kept, next, keptOf(TestOutcome::INCONCLUSIVE));
  }
  TEST_ASSERT_EQUAL_UINT8(2, opened);
}

// The healthy Rev G of the bench: the start ran Bus Check and HW Detection;
// the run takes ROM Detection, the DRAM and VRAM tests, and stops at the
// Keyboard tester.
void test_a_healthy_board_runs_to_the_keyboard() {
  Kept kept;
  kept.with(TestArea::BUS_CHECK, keptOf(TestOutcome::INCONCLUSIVE))
      .with(TestArea::DETECTION, keptOf(TestOutcome::PASS));
  Run run = running();
  const TestArea asked[] = {TestArea::ROM, TestArea::DRAM, TestArea::VRAM, TestArea::KEYBOARD};
  for (TestArea next : asked) {
    const Step step = RunAll::decide(run, area(next), kept.of);
    if (next == TestArea::KEYBOARD) {
      assertStep(Phase::OPERATOR, area(TestArea::KEYBOARD), step);
      break;
    }
    assertStep(Phase::RUNNING, area(next), step);
    landed(run, kept, next, keptOf(TestOutcome::PASS));
  }
  TEST_ASSERT_EQUAL_HEX8(RunAll::bitOf(area(TestArea::ROM)) | RunAll::bitOf(area(TestArea::DRAM)) |
                             RunAll::bitOf(area(TestArea::VRAM)),
                         run.done);
}

// A verdict counts for a run only while one runs, and only of a test it
// opens by itself.
void test_a_verdict_lands_only_in_a_run() {
  Run idle = {Phase::IDLE, 0};
  RunAll::land(idle, area(TestArea::DRAM));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Phase::IDLE, (uint8_t)idle.phase);
  TEST_ASSERT_EQUAL_HEX8(0, idle.done);

  Run stopped = {Phase::OPERATOR, 0x10};
  RunAll::land(stopped, area(TestArea::KEYBOARD));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Phase::OPERATOR, (uint8_t)stopped.phase);
  TEST_ASSERT_EQUAL_HEX8(0x10, stopped.done);

  Run run = running();
  RunAll::land(run, area(TestArea::EI_WRITES));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Phase::RUNNING, (uint8_t)run.phase);
  TEST_ASSERT_EQUAL_HEX8(0, run.done);
}

void test_the_report_says_where_a_run_is() {
  const struct {
    Phase phase;
    const char* word;
    bool stopped;
  } cases[] = {
      {Phase::IDLE, "idle", false},        {Phase::OFFERED, "idle", false},
      {Phase::RUNNING, "running", false},  {Phase::LANDED, "running", false},
      {Phase::STOPPING, "running", false}, {Phase::DONE, "done", false},
      {Phase::OPERATOR, "operator", true}, {Phase::HELD, "held", true},
      {Phase::FAIL, "fail", true},         {Phase::MENU, "menu", true},
      {Phase::AGAIN, "again", true},
  };
  TEST_ASSERT_EQUAL_UINT8(RunAll::PHASE_COUNT, sizeof(cases) / sizeof(cases[0]));
  for (const auto& each : cases) {
    TEST_ASSERT_EQUAL_STRING(each.word, RunAll::wordOf(each.phase));
    TEST_ASSERT_EQUAL(each.stopped, RunAll::stopped(each.phase));
    TEST_ASSERT_EQUAL(each.phase >= Phase::RUNNING && each.phase < Phase::DONE,
                      RunAll::goesOn(each.phase));
  }
}

// ---------------------------------------------------------------------------
// In the EEPROM
// ---------------------------------------------------------------------------

typedef uint8_t Block[RunAll::BLOCK_SIZE];

// A run cut short by a reset is offered at the next start, with what it had
// done; landed, stopping or offered and not answered are the same run.
void test_a_run_cut_short_is_offered_with_what_it_had_done() {
  const Phase going[] = {Phase::RUNNING, Phase::LANDED, Phase::STOPPING, Phase::OFFERED};
  for (Phase phase : going) {
    Block block;
    RunAll::encode({phase, 0x15}, block);
    Run started = {Phase::FAIL, 0xFF};
    TEST_ASSERT_EQUAL_UINT8((uint8_t)Status::VALID, (uint8_t)RunAll::decode(block, started));
    TEST_ASSERT_EQUAL_UINT8((uint8_t)Phase::OFFERED, (uint8_t)started.phase);
    TEST_ASSERT_EQUAL_HEX8(0x15, started.done);
  }
}

// A run that was done, or stopped, offers nothing: the start has no run.
void test_a_run_that_ended_offers_nothing() {
  const Phase ended[] = {Phase::IDLE, Phase::DONE, Phase::OPERATOR, Phase::HELD,
                         Phase::FAIL, Phase::MENU, Phase::AGAIN};
  for (Phase phase : ended) {
    Block block;
    RunAll::encode({phase, 0x03}, block);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)phase, block[RunAll::BLOCK_PHASE]);
    Run started = {Phase::RUNNING, 0x7F};
    TEST_ASSERT_EQUAL_UINT8((uint8_t)Status::VALID, (uint8_t)RunAll::decode(block, started));
    TEST_ASSERT_EQUAL_UINT8((uint8_t)Phase::IDLE, (uint8_t)started.phase);
    TEST_ASSERT_EQUAL_HEX8(0, started.done);
  }
}

void test_the_block_is_laid_out_as_the_store_has_its_blocks() {
  Block block;
  RunAll::encode({Phase::RUNNING, 0x41}, block);
  TEST_ASSERT_EQUAL_HEX8('M', block[0]);
  TEST_ASSERT_EQUAL_HEX8('R', block[1]);
  TEST_ASSERT_EQUAL_UINT8(RunAll::VERSION, block[2]);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Phase::RUNNING, block[RunAll::BLOCK_PHASE]);
  TEST_ASSERT_EQUAL_HEX8(0x41, block[RunAll::BLOCK_DONE]);
  TEST_ASSERT_EQUAL_HEX8(SettingsStore::crc8(block, RunAll::BLOCK_SIZE - 1),
                         block[RunAll::BLOCK_CRC]);
  // Between the settings and the results (roles-and-modes.md, 0x0040+).
  TEST_ASSERT_TRUE(SettingsStore::RUN_AT >=
                   SettingsStore::SETTINGS_AT + SettingsStore::SETTINGS_SIZE);
  TEST_ASSERT_TRUE(SettingsStore::RUN_AT + RunAll::BLOCK_SIZE <= SettingsStore::RESULTS_AT);
  TEST_ASSERT_EQUAL_HEX16(0x0040, SettingsStore::RUN_AT);
}

// A blank EEPROM, or a block erased by its first byte: no run, and nothing
// to say.
void test_a_blank_eeprom_has_no_run() {
  Block block;
  memset(block, 0xFF, sizeof(block));
  Run started = {Phase::RUNNING, 0x01};
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Status::ABSENT, (uint8_t)RunAll::decode(block, started));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Phase::IDLE, (uint8_t)started.phase);
  RunAll::encode({Phase::RUNNING, 0x01}, block);
  block[0] = 0xFF;
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Status::ABSENT, (uint8_t)RunAll::decode(block, started));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Phase::IDLE, (uint8_t)started.phase);
}

// A block that does not check out - a bit changed anywhere, another magic,
// another version - is no run, and says why.
void test_a_corrupt_block_is_no_run_and_says_so() {
  Block good;
  RunAll::encode({Phase::RUNNING, 0x07}, good);
  for (uint8_t byte = 0; byte < RunAll::BLOCK_SIZE; byte++) {
    for (uint8_t bit = 0; bit < 8; bit++) {
      Block block;
      memcpy(block, good, sizeof(block));
      block[byte] = (uint8_t)(block[byte] ^ (1u << bit));
      Run started = {Phase::RUNNING, 0x07};
      const Status status = RunAll::decode(block, started);
      TEST_ASSERT_NOT_EQUAL((int)Status::VALID, (int)status);
      TEST_ASSERT_NOT_EQUAL((int)Status::ABSENT, (int)status);
      TEST_ASSERT_EQUAL_UINT8((uint8_t)Phase::IDLE, (uint8_t)started.phase);
    }
  }
  Block other;
  memcpy(other, good, sizeof(other));
  other[1] = '1';  // the settings' kind
  other[RunAll::BLOCK_CRC] = SettingsStore::crc8(other, RunAll::BLOCK_SIZE - 1);
  Run started;
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Status::MAGIC, (uint8_t)RunAll::decode(other, started));
  memcpy(other, good, sizeof(other));
  other[2] = RunAll::VERSION + 1;
  other[RunAll::BLOCK_CRC] = SettingsStore::crc8(other, RunAll::BLOCK_SIZE - 1);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Status::VERSION, (uint8_t)RunAll::decode(other, started));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Phase::IDLE, (uint8_t)started.phase);
}

// The areas done are those of the tests a run opens by itself, and nothing
// else comes back, whatever a block that checks out holds.
void test_only_the_areas_a_run_opens_come_back() {
  Block block;
  RunAll::encode({Phase::RUNNING, 0xFF}, block);
  Run started;
  TEST_ASSERT_EQUAL_UINT8((uint8_t)Status::VALID, (uint8_t)RunAll::decode(block, started));
  TEST_ASSERT_EQUAL_HEX8(RunAll::ALL_AREAS, started.done);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_run_opens_the_test_the_ledger_names);
  RUN_TEST(test_a_run_stops_before_a_test_that_needs_the_operator);
  RUN_TEST(test_a_run_is_done_when_nothing_is_left_to_ask);
  RUN_TEST(test_the_first_fail_stops_the_run_at_that_test);
  RUN_TEST(test_a_fail_from_before_the_run_does_not_stop_it);
  RUN_TEST(test_menu_stops_the_run);
  RUN_TEST(test_menu_outside_a_run_changes_nothing);
  RUN_TEST(test_a_run_never_opens_a_test_twice);
  RUN_TEST(test_a_ledger_that_asks_round_and_round_stops_the_run);
  RUN_TEST(test_a_healthy_board_runs_to_the_keyboard);
  RUN_TEST(test_a_verdict_lands_only_in_a_run);
  RUN_TEST(test_the_report_says_where_a_run_is);
  RUN_TEST(test_a_run_cut_short_is_offered_with_what_it_had_done);
  RUN_TEST(test_a_run_that_ended_offers_nothing);
  RUN_TEST(test_the_block_is_laid_out_as_the_store_has_its_blocks);
  RUN_TEST(test_a_blank_eeprom_has_no_run);
  RUN_TEST(test_a_corrupt_block_is_no_run_and_says_so);
  RUN_TEST(test_only_the_areas_a_run_opens_come_back);
  return UNITY_END();
}
