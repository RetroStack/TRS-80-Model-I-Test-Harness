#ifndef SONG_DURATIONS_H
#define SONG_DURATIONS_H

// How long each note of each song is: an index into SONG_FRACTIONS, one byte
// a note, where four bytes of float a note took 4.4 KB of the flash that
// 16-bit reads can reach.
//
// No Arduino dependency: test/test_song_timing reads the tables.

#include <stdint.h>

#include "./FlashData.h"

// A note's length as a part of a whole note: dotted quarter, quarter,
// eighth, half, dotted half, whole, sixteenth.
const float SONG_FRACTIONS[] PROGMEM = {0.375, 0.25, 0.125, 0.5, 0.75, 1.0, 0.0625};
const uint8_t SONG_FRACTION_COUNT = (uint8_t)(sizeof(SONG_FRACTIONS) / sizeof(SONG_FRACTIONS[0]));

static const uint8_t korobeinikiDurations[] PROGMEM = {1, 2, 2, 1, 2, 2, 1, 2, 2, 1, 2, 2, 1, 2,
                                                       2, 1, 1, 1, 1, 1, 1, 0, 2, 1, 2, 2, 0, 2,
                                                       1, 2, 2, 1, 2, 2, 1, 1, 1, 1, 1, 1};

static const uint8_t odeDurations[] PROGMEM = {
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 2, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 2, 3, 1,
    1, 1, 1, 1, 2, 2, 1, 1, 1, 2, 2, 1, 1, 1, 1, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 2, 3};

static const uint8_t furEliseDurations[] PROGMEM = {6, 6, 6, 6, 6, 6, 6, 6, 2, 6, 6, 6, 6, 2,
                                                    6, 6, 6, 6, 2, 6, 6, 6, 6, 6, 6, 6, 6, 6,
                                                    6, 2, 6, 6, 6, 6, 2, 6, 6, 6, 6, 0};

static const uint8_t frereJacquesDurations[] PROGMEM = {
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 1, 1, 3, 2, 2, 2, 2, 1, 1, 2, 2, 2, 2, 1, 1, 1, 1, 3, 1, 1, 3};

static const uint8_t mountainKingDurations[] PROGMEM = {
    2, 2, 2, 2, 2, 2, 1, 2, 2, 1, 2, 2, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3,
    2, 2, 2, 2, 2, 2, 1, 2, 2, 1, 2, 2, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3};

static const uint8_t twinkleDurations[] PROGMEM = {1, 1, 1, 1, 1, 1, 3, 1, 1, 1, 1, 1, 1, 3,
                                                   1, 1, 1, 1, 1, 1, 3, 1, 1, 1, 1, 1, 1, 3,
                                                   1, 1, 1, 1, 1, 1, 3, 1, 1, 1, 1, 1, 1, 3};

static const uint8_t greensleevesDurations[] PROGMEM = {1, 3, 1, 0, 2, 1, 3, 1, 0, 2, 1, 3, 1,
                                                        0, 2, 1, 3, 1, 3, 1, 3, 1, 0, 2, 1, 3,
                                                        1, 0, 2, 1, 0, 2, 1, 0, 2, 1, 4};

static const uint8_t susannaDurations[] PROGMEM = {2, 2, 1, 1, 0, 2, 1, 1, 0, 2, 1, 1, 1, 1, 4,
                                                   2, 2, 1, 1, 0, 2, 1, 1, 0, 2, 1, 1, 1, 1, 5};

// The length of note `index` of a song's table, as a fraction.
inline float songFraction(const uint8_t* durations, uint16_t index) {
  float fraction;
  memcpy_P(&fraction, &SONG_FRACTIONS[pgm_read_byte(&durations[index])], sizeof(fraction));
  return fraction;
}

#endif  // SONG_DURATIONS_H
