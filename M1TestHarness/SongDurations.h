#ifndef SONG_DURATIONS_H
#define SONG_DURATIONS_H

// How long each note of each song is: an index into SONG_SIXTEENTHS, one
// byte a note, where four bytes of float a note took 4.4 KB of the flash that
// 16-bit reads can reach.
//
// No Arduino dependency: test/test_song_timing reads the tables.

#include <stdint.h>

#include "./FlashData.h"

// A note's length in sixteenths of a whole note: dotted quarter, quarter,
// eighth, half, dotted half, whole, sixteenth.
const uint8_t SONG_SIXTEENTHS[] PROGMEM = {6, 4, 2, 8, 12, 16, 1};
const uint8_t SONG_LENGTH_COUNT = (uint8_t)sizeof(SONG_SIXTEENTHS);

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

// The length of note `index` of a song's table, in sixteenths.
inline uint8_t songSixteenths(const uint8_t* durations, uint16_t index) {
  return pgm_read_byte(&SONG_SIXTEENTHS[pgm_read_byte(&durations[index])]);
}

#endif  // SONG_DURATIONS_H
