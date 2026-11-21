// How long a note of a song sounds and how long it is silent
// (M1TestHarness/SongTiming.h).
//
// The song player plays the notes itself, so that it can show progress and
// be stopped. It must keep the rhythm of the library's own player, which
// these numbers are taken from: a whole note is four beats, a note sounds
// for nine tenths of its time and is silent for one, a rest is all silence.
#include <stdint.h>
#include <unity.h>

#include "SongTiming.h"

void setUp() {}
void tearDown() {}

void test_a_note_lasts_its_fraction_of_four_beats() {
  // 120 beats per minute: a beat is 500 ms, a whole note 2000 ms.
  TEST_ASSERT_EQUAL_UINT32(2000, SongTiming::noteMs(120, 1.0f));
  TEST_ASSERT_EQUAL_UINT32(500, SongTiming::noteMs(120, 0.25f));
  TEST_ASSERT_EQUAL_UINT32(250, SongTiming::noteMs(120, 0.125f));
  // 180: a whole note is 1333.3 ms, and the fraction of a millisecond is
  // dropped, as the library drops it.
  TEST_ASSERT_EQUAL_UINT32(1333, SongTiming::noteMs(180, 1.0f));
  TEST_ASSERT_EQUAL_UINT32(333, SongTiming::noteMs(180, 0.25f));
  // A dotted quarter at 100.
  TEST_ASSERT_EQUAL_UINT32(900, SongTiming::noteMs(100, 0.375f));
}

void test_a_note_sounds_for_nine_tenths_of_its_time() {
  TEST_ASSERT_EQUAL_UINT32(450, SongTiming::soundMs(500));
  TEST_ASSERT_EQUAL_UINT32(50, SongTiming::silenceMs(500));
  TEST_ASSERT_EQUAL_UINT32(1800, SongTiming::soundMs(2000));
  TEST_ASSERT_EQUAL_UINT32(200, SongTiming::silenceMs(2000));
  // Rounded down, both of them, as the library's own conversions do.
  TEST_ASSERT_EQUAL_UINT32(299, SongTiming::soundMs(333));
  TEST_ASSERT_EQUAL_UINT32(33, SongTiming::silenceMs(333));
  TEST_ASSERT_EQUAL_UINT32(0, SongTiming::soundMs(1));
}

void test_progress_reaches_100_only_with_the_last_note() {
  TEST_ASSERT_EQUAL_UINT8(0, SongTiming::percentDone(0, 680));
  TEST_ASSERT_EQUAL_UINT8(50, SongTiming::percentDone(340, 680));
  TEST_ASSERT_EQUAL_UINT8(99, SongTiming::percentDone(679, 680));
  TEST_ASSERT_EQUAL_UINT8(100, SongTiming::percentDone(680, 680));
  // An empty song is over before it begins, and does not divide by zero.
  TEST_ASSERT_EQUAL_UINT8(100, SongTiming::percentDone(0, 0));
  // The notes of the longest song times 100 do not fit 16 bits.
  TEST_ASSERT_EQUAL_UINT8(96, SongTiming::percentDone(656, 680));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_note_lasts_its_fraction_of_four_beats);
  RUN_TEST(test_a_note_sounds_for_nine_tenths_of_its_time);
  RUN_TEST(test_progress_reaches_100_only_with_the_last_note);
  return UNITY_END();
}
