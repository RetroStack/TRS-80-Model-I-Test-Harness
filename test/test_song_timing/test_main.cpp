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

namespace {

// FNV-1a over the bytes of a song's note lengths, decoded to floats.
uint32_t checksumOf(const uint8_t* durations, uint16_t notes) {
  uint32_t hash = 2166136261u;
  for (uint16_t i = 0; i < notes; i++) {
    const float fraction = songFraction(durations, i);
    uint8_t bytes[sizeof(float)];
    memcpy(bytes, &fraction, sizeof(bytes));
    for (uint8_t b = 0; b < sizeof(bytes); b++) {
      hash = (hash ^ bytes[b]) * 16777619u;
    }
  }
  return hash;
}

}  // namespace

// The note lengths were float tables, 4.4 KB of the flash that 16-bit reads
// reach; they are a byte a note now (SongDurations.h). Every note decodes to
// the float the old table held: the checksums were taken from the old tables
// when they were converted, and each song keeps its number of notes.
void test_every_note_keeps_the_length_it_had_as_a_float() {
  static const struct {
    const uint8_t* durations;
    uint16_t notes;
    uint16_t expectedNotes;
    uint32_t expectedChecksum;
    const char* name;
  } songs[] = {
      {imperialDurations, sizeof(imperialDurations), 70, 0x052A9D95, "Imperial March"},
      {marioDurations, sizeof(marioDurations), 78, 0xA917AA8D, "Super Mario"},
      {tetrisDurations, sizeof(tetrisDurations), 40, 0x86776545, "Tetris Theme"},
      {pacmanDurations, sizeof(pacmanDurations), 31, 0x014489FE, "Pac-Man"},
      {underworldDurations, sizeof(underworldDurations), 56, 0x3F60A3A1, "Underworld"},
      {simpsonsDurations, sizeof(simpsonsDurations), 12, 0x4C6FCB85, "Simpsons Theme"},
      {gameOfThronesDurations, sizeof(gameOfThronesDurations), 130, 0xEBE4C28F, "Game of Thrones"},
      {doomDurations, sizeof(doomDurations), 680, 0x0D8EEA45, "Doom Theme"},
  };
  for (size_t i = 0; i < sizeof(songs) / sizeof(songs[0]); i++) {
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(songs[i].expectedNotes, songs[i].notes, songs[i].name);
    TEST_ASSERT_EQUAL_HEX32_MESSAGE(songs[i].expectedChecksum,
                                    checksumOf(songs[i].durations, songs[i].notes), songs[i].name);
  }
}

void test_every_index_names_a_fraction_of_a_whole_note() {
  const uint8_t* const tables[] = {imperialDurations,      marioDurations,      tetrisDurations,
                                   pacmanDurations,        underworldDurations, simpsonsDurations,
                                   gameOfThronesDurations, doomDurations};
  const uint16_t sizes[] = {sizeof(imperialDurations),      sizeof(marioDurations),
                            sizeof(tetrisDurations),        sizeof(pacmanDurations),
                            sizeof(underworldDurations),    sizeof(simpsonsDurations),
                            sizeof(gameOfThronesDurations), sizeof(doomDurations)};
  for (size_t t = 0; t < sizeof(tables) / sizeof(tables[0]); t++) {
    for (uint16_t i = 0; i < sizes[t]; i++) {
      TEST_ASSERT_LESS_THAN_UINT8(SONG_FRACTION_COUNT, tables[t][i]);
      const float fraction = songFraction(tables[t], i);
      TEST_ASSERT_TRUE(fraction > 0.0f && fraction <= 1.0f);
    }
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_note_lasts_its_fraction_of_four_beats);
  RUN_TEST(test_a_note_sounds_for_nine_tenths_of_its_time);
  RUN_TEST(test_progress_reaches_100_only_with_the_last_note);
  RUN_TEST(test_every_note_keeps_the_length_it_had_as_a_float);
  RUN_TEST(test_every_index_names_a_fraction_of_a_whole_note);
  return UNITY_END();
}
