// HW Detection's soak (ProbeSoak.h): what the laps of the quick probes
// gather probe by probe, the first failure of each told once, the laps
// counted, and the two records the ledger takes at the end - judged by the
// ledger's own evidence (Diagnosis.h), which tells a probe that came and went
// from one that always failed.
#include <stdint.h>
#include <unity.h>

#include "Diagnosis.h"
#include "ProbeSoak.h"
#include "Probes.h"

void setUp() {}
void tearDown() {}

namespace {

const uint8_t BIT3 = Probes::id(Probes::DRAM_BIT, 3);
const uint8_t BIT6 = Probes::id(Probes::VIDEO_BIT, 6);
const uint8_t LATCH = Probes::id(Probes::MODE_LATCH);
const uint8_t KEYS = Probes::id(Probes::KEYBOARD_REST, 0);  // never asked below

// A lap taken in: what it leaves in its `failed`, the probes that failed for
// the first time.
Probes::Set added(ProbeSoak::Gathered& gathered, Probes::Findings lap) {
  gathered.add(lap);
  return lap.failed;
}

// A lap of three probes: the bit of DRAM, the bit of video RAM and the
// latch, each passed or failed as given.
Probes::Findings lap(bool bit3, bool bit6, bool latch) {
  Probes::Findings findings;
  findings.clear();
  findings.note(BIT3, bit3);
  findings.note(BIT6, bit6);
  findings.note(LATCH, latch);
  return findings;
}

// The ledger's evidence after the soak's two records.
Diagnosis::Evidence recorded(const ProbeSoak::Gathered& gathered) {
  Diagnosis::Evidence evidence;
  evidence.clear();
  Probes::Findings record;
  gathered.passes(record);
  evidence.record(record);
  gathered.failures(record);
  evidence.record(record);
  return evidence;
}

}  // namespace

// A probe that failed in one lap and passed in another came and went, in
// whichever order; one that passed every lap counts as a pass.
void test_mixed_laps_gather_passed_once_and_failed_once() {
  ProbeSoak::Gathered gathered;
  gathered.clear();
  added(gathered, lap(true, false, true));
  added(gathered, lap(false, true, true));
  added(gathered, lap(true, false, true));

  TEST_ASSERT_TRUE(gathered.passed.has(BIT3));
  TEST_ASSERT_TRUE(gathered.passed.has(BIT6));
  TEST_ASSERT_TRUE(gathered.passed.has(LATCH));
  TEST_ASSERT_TRUE(gathered.failed.has(BIT3));
  TEST_ASSERT_TRUE(gathered.failed.has(BIT6));
  TEST_ASSERT_FALSE(gathered.failed.has(LATCH));

  const Diagnosis::Evidence evidence = recorded(gathered);
  TEST_ASSERT_TRUE(evidence.comesAndGoes(BIT3));
  TEST_ASSERT_TRUE(evidence.comesAndGoes(BIT6));
  TEST_ASSERT_TRUE(evidence.clears(LATCH));
}

// A fault that fails every lap is a failure, and never a pass: it does not
// come and go.
void test_a_probe_failing_every_lap_is_recorded_failed_only() {
  ProbeSoak::Gathered gathered;
  gathered.clear();
  for (uint8_t i = 0; i < 50; i++) {
    added(gathered, lap(false, true, true));
  }
  const Diagnosis::Evidence evidence = recorded(gathered);
  TEST_ASSERT_TRUE(evidence.failed.has(BIT3));
  TEST_ASSERT_FALSE(evidence.passed.has(BIT3));
  TEST_ASSERT_FALSE(evidence.comesAndGoes(BIT3));
  TEST_ASSERT_TRUE(evidence.clears(BIT6));
}

// The log tells a probe the first time it fails, not in every lap it fails
// again - a fault that fails every lap would write a line a lap for hours.
void test_a_probe_is_fresh_the_first_time_it_fails_only() {
  ProbeSoak::Gathered gathered;
  gathered.clear();
  TEST_ASSERT_TRUE(added(gathered, lap(true, true, true)).empty());
  Probes::Set fresh = added(gathered, lap(false, true, true));
  TEST_ASSERT_TRUE(fresh.has(BIT3));
  TEST_ASSERT_EQUAL_UINT8(1, fresh.count());
  TEST_ASSERT_TRUE(added(gathered, lap(false, true, true)).empty());
  TEST_ASSERT_TRUE(added(gathered, lap(true, true, true)).empty());
  // Failing again after a pass is not new either: it came and went.
  fresh = added(gathered, lap(false, false, true));
  TEST_ASSERT_TRUE(fresh.has(BIT6));
  TEST_ASSERT_FALSE(fresh.has(BIT3));
}

// What the laps never asked is in neither record.
void test_nothing_is_recorded_for_a_probe_that_never_ran() {
  ProbeSoak::Gathered gathered;
  gathered.clear();
  added(gathered, lap(true, true, true));
  TEST_ASSERT_FALSE(gathered.passed.has(KEYS));
  TEST_ASSERT_FALSE(gathered.failed.has(KEYS));

  Probes::Findings record;
  gathered.failures(record);
  TEST_ASSERT_TRUE(record.ran.empty());  // no failures: the second record has nothing
  const Diagnosis::Evidence evidence = recorded(gathered);
  TEST_ASSERT_FALSE(evidence.ran(KEYS));
  TEST_ASSERT_EQUAL_UINT8(3, evidence.passed.count());
}

// The laps of a soak: each counted, a lap failing where any probe failed in
// it, and the lap left with its first failures (Run::lapEnded()).
void test_a_run_counts_its_laps_and_the_failing_ones() {
  ProbeSoak::Run run;
  run.clear();
  run.lap = lap(true, true, true);
  run.lapEnded(1000);
  run.lap = lap(false, true, true);
  run.lapEnded(Soak::MS_PER_MINUTE * 3);
  TEST_ASSERT_TRUE(run.lap.failed.has(BIT3));
  run.lap = lap(false, true, true);
  run.lapEnded(Soak::MS_PER_MINUTE * 7);
  TEST_ASSERT_TRUE(run.lap.failed.empty());  // failing again: nothing new to tell
  TEST_ASSERT_EQUAL_UINT16(3, run.laps.done);
  TEST_ASSERT_EQUAL_UINT16(2, run.laps.failing);
  TEST_ASSERT_EQUAL_UINT16(3, run.laps.firstMinute);
  TEST_ASSERT_EQUAL_UINT16(7, run.laps.lastMinute);
  TEST_ASSERT_EQUAL_UINT8(1, run.gathered.failed.count());
}

// A soak with no lap behind it records nothing at all.
void test_no_lap_records_nothing() {
  ProbeSoak::Gathered gathered;
  gathered.clear();
  Probes::Findings record;
  gathered.passes(record);
  TEST_ASSERT_TRUE(record.ran.empty());
  gathered.failures(record);
  TEST_ASSERT_TRUE(record.ran.empty());
  TEST_ASSERT_TRUE(record.failed.empty());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_mixed_laps_gather_passed_once_and_failed_once);
  RUN_TEST(test_a_probe_failing_every_lap_is_recorded_failed_only);
  RUN_TEST(test_a_probe_is_fresh_the_first_time_it_fails_only);
  RUN_TEST(test_nothing_is_recorded_for_a_probe_that_never_ran);
  RUN_TEST(test_a_run_counts_its_laps_and_the_failing_ones);
  RUN_TEST(test_no_lap_records_nothing);
  return UNITY_END();
}
