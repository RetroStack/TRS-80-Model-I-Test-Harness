// What the tests found, kept in EEPROM across a reset of the harness
// (M1TestHarness/StoredResults.h).
//
// After a reset Diagnosis offers what was stored. RIGHT keeps it: added to
// what the session has found since the start, as if the session had found
// it too - into a session that found nothing, exactly what was stored, so
// that the ledger says what it said before the reset. What the session has
// found itself stays: its probes stay passed or failed, its results, a
// swap it entered and what its own Bus Check and HW Detection found stand.
// The offer is made only where it would add something, and only on the
// boards the results were found on: a swap names parts by their numbers in
// the table of those boards.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "StoredResults.h"

using SettingsStore::Status;
using StoredResults::Results;

void setUp() {}
void tearDown() {}

namespace {

const uint32_t HASH = SettingsStore::TABLES_HASH;

// What a session that has found nothing keeps: as Globals starts.
Results empty() {
  Results results;
  memset(&results, 0, sizeof(results));
  results.evidence.clear();
  results.ramSuites.clear();
  results.swap.clear();
  results.bridged = BridgedLines::notRun();
  results.picture = Picture::NOT_JUDGED;
  return results;
}

// A Rev G with one DRAM bit stuck, as a session leaves it: the bus check
// and HW Detection ran, a DRAM suite failed, a swap is being judged.
Results found() {
  Results results = empty();
  results.evidence.passed.add(3);
  results.evidence.passed.add(40);
  results.evidence.failed.add(60);
  results.evidence.machineRan = true;
  results.ramSuites.failed.add(3);
  results.areasRecorded = 0x0007;
  results.areasFailed = 0x0004;
  results.lastOutcome[(uint8_t)TestArea::BUS_CHECK] = keptOf(TestOutcome::PASS);
  results.lastOutcome[(uint8_t)TestArea::DRAM] = keptOf(TestOutcome::FAIL);
  results.lastOutcome[(uint8_t)TestArea::CASSETTE] = keptOf(NoVerdict::ABORTED);
  results.swap.pending = true;
  results.swap.from = 12;
  results.swap.with = 13;
  results.swap.failedBefore.add(60);
  results.bridged.count = 1;
  results.bridged.first[0].a = 3;
  results.bridged.first[0].b = 4;
  results.picture = Picture::WRONG;
  results.fittingBoards = 0x08;
  results.detectedDRAMSizeKB = 16;
  return results;
}

bool same(const Results& a, const Results& b) {
  return memcmp(&a, &b, sizeof(Results)) == 0;
}

const uint8_t REV_G = StoredResults::boardOf(BoardRevision::REV_G, Target::Kind::MODEL_I, false);

}  // namespace

// Stored and read back, the results are the ones written, with the board
// they were found on.
void test_the_results_come_back_as_they_were_stored() {
  const Results stored = found();
  StoredResults::Block block;
  StoredResults::encode(stored, REV_G, HASH, block);
  Results back = empty();
  uint8_t board = 0;
  TEST_ASSERT_EQUAL_INT((int)Status::VALID, (int)StoredResults::decode(block, HASH, back, board));
  TEST_ASSERT_TRUE(same(stored, back));
  TEST_ASSERT_EQUAL_HEX8(REV_G, board);
  TEST_ASSERT_EQUAL_UINT8('M', block[0]);
  TEST_ASSERT_EQUAL_UINT8('E', block[1]);
}

// Results of other tables, a block of another layout or one damaged are not
// read: what the caller had stays.
void test_results_that_do_not_check_out_are_not_read() {
  StoredResults::Block block;
  StoredResults::encode(found(), REV_G, HASH, block);
  Results back = empty();
  uint8_t board = 0x55;
  TEST_ASSERT_EQUAL_INT((int)Status::LAYOUT,
                        (int)StoredResults::decode(block, HASH + 1, back, board));
  block[StoredResults::AT_RESULTS + 5] ^= 0x01;
  TEST_ASSERT_EQUAL_INT((int)Status::CRC, (int)StoredResults::decode(block, HASH, back, board));
  block[2] = StoredResults::VERSION + 1;
  block[StoredResults::SIZE - 1] = SettingsStore::crc8(block, StoredResults::SIZE - 1);
  TEST_ASSERT_EQUAL_INT((int)Status::VERSION, (int)StoredResults::decode(block, HASH, back, board));
  TEST_ASSERT_TRUE(same(empty(), back));
  TEST_ASSERT_EQUAL_HEX8(0x55, board);
  memset(block, 0xFF, sizeof(block));
  TEST_ASSERT_EQUAL_INT((int)Status::ABSENT, (int)StoredResults::decode(block, HASH, back, board));
}

// Into a session that has found nothing - the start's checks skipped - RIGHT
// puts exactly what was stored: the ledger reads as it did before the reset.
void test_a_session_that_found_nothing_gets_exactly_what_was_stored() {
  Results session = empty();
  const Results stored = found();
  StoredResults::restore(session, stored);
  TEST_ASSERT_TRUE(same(stored, session));
}

// The probes found in either count: one the session passed and the stored
// one failed comes and goes, as it would in one session.
void test_the_probes_of_both_are_kept() {
  Results session = empty();
  session.evidence.passed.add(60);
  session.evidence.passed.add(70);
  session.ramSuites.passed.add(5);
  session.areasRecorded = 0x0010;
  StoredResults::restore(session, found());
  TEST_ASSERT_TRUE(session.evidence.passed.has(3) && session.evidence.passed.has(40) &&
                   session.evidence.passed.has(60) && session.evidence.passed.has(70));
  TEST_ASSERT_TRUE(session.evidence.failed.has(60));
  TEST_ASSERT_TRUE(session.evidence.machineRan);
  TEST_ASSERT_TRUE(session.ramSuites.passed.has(5) && session.ramSuites.failed.has(3));
  TEST_ASSERT_EQUAL_HEX16(0x0017, session.areasRecorded);
  TEST_ASSERT_EQUAL_HEX16(0x0004, session.areasFailed);
}

// What the session found itself stands: its result of a test, a swap it
// has entered, its own Bus Check's pairs, its answer on Test Screens, what
// its HW Detection saw. Where it has none, the stored one.
void test_what_the_session_found_itself_stands() {
  Results session = empty();
  session.lastOutcome[(uint8_t)TestArea::BUS_CHECK] = keptOf(TestOutcome::FAIL);
  session.lastOutcome[(uint8_t)TestArea::ROM] = keptOf(NoVerdict::SKIPPED);
  session.swap.pending = true;
  session.swap.from = 20;
  session.swap.with = 21;
  session.bridged.count = 0;
  session.picture = Picture::RIGHT;
  session.fittingBoards = 0x01;
  session.detectedDRAMSizeKB = 48;
  StoredResults::restore(session, found());
  TEST_ASSERT_EQUAL_UINT8(keptOf(TestOutcome::FAIL),
                          session.lastOutcome[(uint8_t)TestArea::BUS_CHECK]);
  TEST_ASSERT_EQUAL_UINT8(keptOf(NoVerdict::SKIPPED), session.lastOutcome[(uint8_t)TestArea::ROM]);
  TEST_ASSERT_EQUAL_UINT8(keptOf(TestOutcome::FAIL), session.lastOutcome[(uint8_t)TestArea::DRAM]);
  TEST_ASSERT_EQUAL_UINT8(keptOf(NoVerdict::ABORTED),
                          session.lastOutcome[(uint8_t)TestArea::CASSETTE]);
  TEST_ASSERT_EQUAL_UINT8(KEPT_NONE, session.lastOutcome[(uint8_t)TestArea::KEYBOARD]);
  TEST_ASSERT_TRUE(session.swap.pending && session.swap.from == 20 && session.swap.with == 21);
  TEST_ASSERT_EQUAL_UINT8(0, session.bridged.count);
  TEST_ASSERT_TRUE(session.picture == Picture::RIGHT);
  TEST_ASSERT_EQUAL_HEX8(0x01, session.fittingBoards);
  TEST_ASSERT_EQUAL_UINT16(48, session.detectedDRAMSizeKB);

  // A session with no swap of its own gets the stored one, what it had
  // found before included.
  Results other = empty();
  StoredResults::restore(other, found());
  TEST_ASSERT_TRUE(other.swap.pending && other.swap.from == 12 && other.swap.with == 13 &&
                   other.swap.failedBefore.has(60));
}

// Kept twice is kept once.
void test_keeping_them_again_changes_nothing() {
  Results session = empty();
  session.evidence.failed.add(9);
  StoredResults::restore(session, found());
  const Results once = session;
  StoredResults::restore(session, found());
  TEST_ASSERT_TRUE(same(once, session));
}

// Offered where they add something: a probe, a result the session does not
// have. Not where the session has found all of it again - the start's
// checks on the same machine - nor where nothing was stored.
void test_they_are_offered_only_where_they_add_something() {
  TEST_ASSERT_TRUE(StoredResults::offers(empty(), found(), REV_G, REV_G));
  TEST_ASSERT_FALSE(StoredResults::offers(found(), found(), REV_G, REV_G));
  TEST_ASSERT_FALSE(StoredResults::offers(found(), empty(), REV_G, REV_G));
  TEST_ASSERT_FALSE(StoredResults::offers(empty(), empty(), REV_G, REV_G));

  Results stored = empty();
  stored.evidence.failed.add(77);
  Results session = found();
  TEST_ASSERT_TRUE(StoredResults::offers(session, stored, REV_G, REV_G));
  stored = empty();
  stored.lastOutcome[(uint8_t)TestArea::KEYBOARD] = keptOf(TestOutcome::PASS);
  TEST_ASSERT_TRUE(StoredResults::offers(session, stored, REV_G, REV_G));
}

// Found on other boards, they are not offered: another revision, another
// family, the lower-case chip, an interface beside the Model I or alone.
// A target not set counts as a Model I, as everywhere.
void test_they_are_offered_only_on_the_boards_they_were_found_on() {
  const uint8_t others[] = {
      StoredResults::boardOf(BoardRevision::REV_A, Target::Kind::MODEL_I, false),
      StoredResults::boardOf(BoardRevision::REV_TEC_20, Target::Kind::MODEL_I, false),
      StoredResults::boardOf(BoardRevision::REV_G, Target::Kind::MODEL_I, true),
      StoredResults::boardOf(BoardRevision::REV_G, Target::Kind::MODEL_I_WITH_EI, false),
      StoredResults::boardOf(BoardRevision::REV_G, Target::Kind::EI_ALONE, false)};
  for (uint8_t i = 0; i < sizeof(others); i++) {
    TEST_ASSERT_NOT_EQUAL(REV_G, others[i]);
    TEST_ASSERT_FALSE(StoredResults::offers(empty(), found(), others[i], REV_G));
    for (uint8_t j = 0; j < i; j++) {
      TEST_ASSERT_NOT_EQUAL(others[j], others[i]);
    }
  }
  TEST_ASSERT_EQUAL_HEX8(
      REV_G, StoredResults::boardOf(BoardRevision::REV_G, Target::Kind::UNKNOWN, false));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_results_come_back_as_they_were_stored);
  RUN_TEST(test_results_that_do_not_check_out_are_not_read);
  RUN_TEST(test_a_session_that_found_nothing_gets_exactly_what_was_stored);
  RUN_TEST(test_the_probes_of_both_are_kept);
  RUN_TEST(test_what_the_session_found_itself_stands);
  RUN_TEST(test_keeping_them_again_changes_nothing);
  RUN_TEST(test_they_are_offered_only_where_they_add_something);
  RUN_TEST(test_they_are_offered_only_on_the_boards_they_were_found_on);
  return UNITY_END();
}
