// How long a note of a song sounds and how long it is silent
// (M1TestHarness/SongTiming.h).
//
// The song player plays the notes itself, so that it can show progress and
// be stopped. It must keep the rhythm of the library's own player, which
// these numbers are taken from: a whole note is four beats, a note sounds
// for nine tenths of its time and is silent for one, a rest is all silence.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "SongDurations.h"
#include "SongTiming.h"

void setUp() {}
void tearDown() {}

void test_a_note_lasts_its_sixteenths_of_four_beats() {
  // 120 beats per minute: a beat is 500 ms, a whole note 2000 ms.
  TEST_ASSERT_EQUAL_UINT32(2000, SongTiming::noteMs(120, 16));
  TEST_ASSERT_EQUAL_UINT32(500, SongTiming::noteMs(120, 4));
  TEST_ASSERT_EQUAL_UINT32(250, SongTiming::noteMs(120, 2));
  // 180: a whole note is 1333.3 ms, and the fraction of a millisecond is
  // dropped, as the library drops it.
  TEST_ASSERT_EQUAL_UINT32(1333, SongTiming::noteMs(180, 16));
  TEST_ASSERT_EQUAL_UINT32(333, SongTiming::noteMs(180, 4));
  // A dotted quarter at 100.
  TEST_ASSERT_EQUAL_UINT32(900, SongTiming::noteMs(100, 6));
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

// The library works in floats; the player in whole numbers. For every tempo
// a byte holds and every length a song has, and for every note time those
// give, the two agree to the millisecond.
void test_the_whole_numbers_give_what_the_librarys_floats_gave() {
  for (uint16_t tempo = 1; tempo <= 255; tempo++) {
    for (uint8_t i = 0; i < SONG_LENGTH_COUNT; i++) {
      const uint8_t sixteenths = pgm_read_byte(&SONG_SIXTEENTHS[i]);
      volatile float wholeNoteMs = (60000.0f * 4) / (float)tempo;
      volatile float fraction = (float)sixteenths / 16.0f;
      const uint32_t library = (uint32_t)(wholeNoteMs * fraction);
      TEST_ASSERT_EQUAL_UINT32(library, SongTiming::noteMs((uint8_t)tempo, sixteenths));
    }
  }
  // The longest note: a whole one at a tempo of 1.
  for (uint32_t noteMs = 0; noteMs <= 240000; noteMs++) {
    volatile float time = (float)noteMs;
    TEST_ASSERT_EQUAL_UINT32((uint32_t)(time * 0.9f), SongTiming::soundMs(noteMs));
    TEST_ASSERT_EQUAL_UINT32((uint32_t)(time * 0.1f), SongTiming::silenceMs(noteMs));
  }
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

namespace {

// FNV-1a over a song's note lengths, in sixteenths.
uint32_t checksumOf(const uint8_t* durations, uint16_t notes) {
  uint32_t hash = 2166136261u;
  for (uint16_t i = 0; i < notes; i++) {
    hash = (hash ^ songSixteenths(durations, i)) * 16777619u;
  }
  return hash;
}

const uint8_t* const TABLES[] = {korobeinikiDurations,  odeDurations,          furEliseDurations,
                                 frereJacquesDurations, mountainKingDurations, twinkleDurations,
                                 greensleevesDurations, susannaDurations};
const uint16_t SIZES[] = {sizeof(korobeinikiDurations),  sizeof(odeDurations),
                          sizeof(furEliseDurations),     sizeof(frereJacquesDurations),
                          sizeof(mountainKingDurations), sizeof(twinkleDurations),
                          sizeof(greensleevesDurations), sizeof(susannaDurations)};

}  // namespace

// Each song keeps the lengths it had: the checksums were taken from the
// tables of 1.6.0, whose lengths were fractions of a whole note.
void test_every_song_keeps_its_lengths() {
  const uint32_t expected[] = {0x146A125D, 0xD57C5D61, 0xB65FA063, 0xB24C4D15,
                               0xC65B4A85, 0x503762AD, 0xD57AB08B, 0x0D335AC1};
  const uint16_t notes[] = {40, 62, 40, 32, 52, 42, 37, 30};
  for (size_t t = 0; t < sizeof(TABLES) / sizeof(TABLES[0]); t++) {
    TEST_ASSERT_EQUAL_UINT16(notes[t], SIZES[t]);
    TEST_ASSERT_EQUAL_HEX32(expected[t], checksumOf(TABLES[t], SIZES[t]));
  }
}

// Every note of every song is one of the lengths there are.
void test_every_index_names_a_length() {
  for (size_t t = 0; t < sizeof(TABLES) / sizeof(TABLES[0]); t++) {
    for (uint16_t i = 0; i < SIZES[t]; i++) {
      TEST_ASSERT_LESS_THAN_UINT8(SONG_LENGTH_COUNT, TABLES[t][i]);
      const uint8_t sixteenths = songSixteenths(TABLES[t], i);
      TEST_ASSERT_TRUE(sixteenths >= 1 && sixteenths <= 16);
    }
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_note_lasts_its_sixteenths_of_four_beats);
  RUN_TEST(test_a_note_sounds_for_nine_tenths_of_its_time);
  RUN_TEST(test_the_whole_numbers_give_what_the_librarys_floats_gave);
  RUN_TEST(test_progress_reaches_100_only_with_the_last_note);
  RUN_TEST(test_every_song_keeps_its_lengths);
  RUN_TEST(test_every_index_names_a_length);
  return UNITY_END();
}
