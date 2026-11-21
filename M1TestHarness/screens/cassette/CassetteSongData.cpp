#include "./CassetteSongData.h"

#include <Arduino.h>
#include <Cassette.h>  // NOTE_* and REST

// Song data format.
//
// A song is two parallel flash tables: a melody of note frequencies in Hz
// (NOTE_* or REST) and, for each note, its length as a fraction of a whole
// note (0.25 = quarter, 0.125 = eighth). Playback reads durations[i] for every
// melody[i], so the two tables MUST have the same number of entries: a short
// durations table is a read past the end of the array, and the song is played
// with the bus held. SONG_TABLES_MATCH checks that at compile time for every
// song, and each length is derived from its table, never typed in.
#define SONG_TABLES_MATCH(melody, durations)                                    \
  static_assert(sizeof(melody) / sizeof(melody[0]) ==                           \
                    sizeof(durations) / sizeof(durations[0]),                   \
                #melody " and " #durations " must have the same number of entries")

// Imperial March melody stored in PROGMEM
static const int imperialMelody[] PROGMEM = {
    NOTE_A4, NOTE_A4,  NOTE_A4,  NOTE_F4, NOTE_C5,  NOTE_A4,  NOTE_F4,  NOTE_C5, NOTE_A4,
    NOTE_E5, NOTE_E5,  NOTE_E5,  NOTE_F5, NOTE_C5,  NOTE_GS4, NOTE_F4,  NOTE_C5, NOTE_A4,

    NOTE_A5, NOTE_A4,  NOTE_A4,  NOTE_A5, NOTE_GS5, NOTE_G5,  NOTE_DS5, NOTE_D5, NOTE_DS5,
    REST,    NOTE_A4,  NOTE_DS5, NOTE_D5, NOTE_CS5, NOTE_C5,  NOTE_B4,  NOTE_C5, REST,
    NOTE_F4, NOTE_GS4, NOTE_F4,  NOTE_A4, NOTE_C5,  NOTE_A4,  NOTE_C5,  NOTE_E5,

    NOTE_A5, NOTE_A4,  NOTE_A4,  NOTE_A5, NOTE_GS5, NOTE_G5,  NOTE_DS5, NOTE_D5, NOTE_DS5,
    REST,    NOTE_A4,  NOTE_DS5, NOTE_D5, NOTE_CS5, NOTE_C5,  NOTE_B4,  NOTE_C5, REST,
    NOTE_F4, NOTE_GS4, NOTE_F4,  NOTE_A4, NOTE_A4,  NOTE_F4,  NOTE_C5,  NOTE_A4};

static const float imperialDurations[] PROGMEM = {
    0.375, 0.375,  0.375,  0.25,    0.125,  0.375,  0.25,   0.125,  0.5,
    0.375, 0.375,  0.375,  0.25,    0.125,  0.375,  0.25,   0.125,  0.5,

    0.25,  0.1875, 0.0625, 0.25,    0.1875, 0.0625, 0.0625, 0.0625, 0.125,
    0.125, 0.125,  0.25,   0.1875,  0.0625, 0.0625, 0.0625, 0.0625, 0.125,
    0.125, 0.25,   0.1875, 0.09375, 0.25,   0.1875, 0.0625, 0.5,

    0.25,  0.1875, 0.0625, 0.25,    0.1875, 0.0625, 0.0625, 0.0625, 0.125,
    0.125, 0.125,  0.25,   0.1875,  0.0625, 0.0625, 0.0625, 0.0625, 0.125,
    0.125, 0.25,   0.1875, 0.09375, 0.25,   0.1875, 0.0625, 0.5};

SONG_TABLES_MATCH(imperialMelody, imperialDurations);

static const int marioMelody[] PROGMEM = {
    NOTE_E5, NOTE_E5, REST,    NOTE_E5, REST,    NOTE_C5,  NOTE_E5, REST,
    NOTE_G5, REST,    REST,    REST,    NOTE_G4, REST,     REST,    REST,

    NOTE_C5, REST,    REST,    NOTE_G4, REST,    REST,     NOTE_E4, REST,
    REST,    NOTE_A4, REST,    NOTE_B4, REST,    NOTE_AS4, NOTE_A4, REST,

    NOTE_G4, NOTE_E5, NOTE_G5, NOTE_A5, REST,    NOTE_F5,  NOTE_G5, REST,
    NOTE_E5, REST,    NOTE_C5, NOTE_D5, NOTE_B4, REST,     REST,

    NOTE_C5, REST,    REST,    NOTE_G4, REST,    REST,     NOTE_E4, REST,
    REST,    NOTE_A4, REST,    NOTE_B4, REST,    NOTE_AS4, NOTE_A4, REST,

    NOTE_G4, NOTE_E5, NOTE_G5, NOTE_A5, REST,    NOTE_F5,  NOTE_G5, REST,
    NOTE_E5, REST,    NOTE_C5, NOTE_D5, NOTE_B4, REST,     REST};

static const float marioDurations[] PROGMEM = {
    0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333,
    0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333,

    0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333,
    0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333,

    0.1111111, 0.1111111, 0.1111111, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333,
    0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333,

    0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333,
    0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333,

    0.1111111, 0.1111111, 0.1111111, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333,
    0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333};

SONG_TABLES_MATCH(marioMelody, marioDurations);

static const int tetrisMelody[] PROGMEM = {
    NOTE_E5, NOTE_B4, NOTE_C5, NOTE_D5, NOTE_C5, NOTE_B4, NOTE_A4, NOTE_A4, NOTE_C5, NOTE_E5,
    NOTE_D5, NOTE_C5, NOTE_B4, NOTE_B4, NOTE_C5, NOTE_D5, NOTE_E5, NOTE_C5, NOTE_A4, NOTE_A4,
    REST,

    NOTE_D5, NOTE_F5, NOTE_A5, NOTE_G5, NOTE_F5, NOTE_E5, NOTE_C5, NOTE_E5, NOTE_D5, NOTE_C5,
    NOTE_B4, NOTE_B4, NOTE_C5, NOTE_D5, NOTE_E5, NOTE_C5, NOTE_A4, NOTE_A4, REST};

static const float tetrisDurations[] PROGMEM = {
    0.25,  0.125, 0.125, 0.25,  0.125, 0.125, 0.25,  0.125, 0.125, 0.25,  0.125,
    0.125, 0.25,  0.125, 0.125, 0.25,  0.25,  0.25,  0.25,  0.25,  0.25,

    0.375, 0.125, 0.25,  0.125, 0.125, 0.375, 0.125, 0.25,  0.125, 0.125, 0.25,
    0.125, 0.125, 0.25,  0.25,  0.25,  0.25,  0.25,  0.25};

SONG_TABLES_MATCH(tetrisMelody, tetrisDurations);

static const int pacmanMelody[] PROGMEM = {
    NOTE_B4, NOTE_B5, NOTE_FS5, NOTE_DS5, NOTE_B5, NOTE_FS5, NOTE_DS5, NOTE_C5,  NOTE_C6,
    NOTE_G6, NOTE_E6, NOTE_C6,  NOTE_G6,  NOTE_E6,

    NOTE_B4, NOTE_B5, NOTE_FS5, NOTE_DS5, NOTE_B5, NOTE_FS5, NOTE_DS5, NOTE_DS5, NOTE_E5,
    NOTE_F5, NOTE_F5, NOTE_FS5, NOTE_G5,  NOTE_G5, NOTE_GS5, NOTE_A5,  NOTE_B5};

static const float pacmanDurations[] PROGMEM = {
    0.0625,  0.0625,  0.0625,  0.0625,  0.03125, 0.0625,  0.125,  0.0625,  0.0625,
    0.0625,  0.0625,  0.03125, 0.0625,  0.125,

    0.0625,  0.0625,  0.0625,  0.0625,  0.03125, 0.0625,  0.125,  0.03125, 0.03125,
    0.03125, 0.03125, 0.03125, 0.03125, 0.03125, 0.03125, 0.0625, 0.125};

SONG_TABLES_MATCH(pacmanMelody, pacmanDurations);

static const int underworldMelody[] PROGMEM = {
    NOTE_C4,  NOTE_C5,  NOTE_A3,  NOTE_A4,  NOTE_AS3, NOTE_AS4, REST,     REST,
    NOTE_C4,  NOTE_C5,  NOTE_A3,  NOTE_A4,  NOTE_AS3, NOTE_AS4, REST,     REST,
    NOTE_F3,  NOTE_F4,  NOTE_D3,  NOTE_D4,  NOTE_DS3, NOTE_DS4, REST,     REST,
    NOTE_F3,  NOTE_F4,  NOTE_D3,  NOTE_D4,  NOTE_DS3, NOTE_DS4, REST,     REST,
    NOTE_DS4, NOTE_CS4, NOTE_D4,  NOTE_CS4, NOTE_DS4, NOTE_DS4, NOTE_GS3, NOTE_G3,
    NOTE_CS4, NOTE_C4,  NOTE_FS4, NOTE_F4,  NOTE_E3,  NOTE_AS4, NOTE_A4,  NOTE_GS4,
    NOTE_DS4, NOTE_B3,  NOTE_AS3, NOTE_A3,  NOTE_GS3, REST,     REST,     REST};

static const float underworldDurations[] PROGMEM = {
    0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.1666667, 0.3333333,
    0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.1666667, 0.3333333,
    0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.1666667, 0.3333333,
    0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.0833333, 0.1666667, 0.1666667,
    0.0555556, 0.0555556, 0.0555556, 0.1666667, 0.1666667, 0.1666667, 0.1666667, 0.1666667,
    0.1666667, 0.0555556, 0.0555556, 0.0555556, 0.0555556, 0.0555556, 0.0555556, 0.1,
    0.1,       0.1,       0.1,       0.1,       0.1,       0.3333333, 0.3333333, 0.3333333};

SONG_TABLES_MATCH(underworldMelody, underworldDurations);

static const int simpsonsMelody[] PROGMEM = {
    NOTE_C4, NOTE_E4, NOTE_FS4, NOTE_A4, NOTE_G4, NOTE_E4, NOTE_C4, NOTE_G3, NOTE_FS3, NOTE_FS3,
    NOTE_FS3, NOTE_G3,
};

static const float simpsonsDurations[] PROGMEM = {
    0.5,    // C4 (half)
    0.25,   // E4 (quarter)
    0.25,   // FS4 (quarter)
    0.125,  // A4 (eighth)
    0.5,    // G4 (half)
    0.25,   // E4 (quarter)
    0.25,   // C4 (quarter)
    0.25,   // G3 (quarter)
    0.125,  // FS3 (eighth)
    0.125,  // FS3 (eighth)
    0.125,  // FS3 (eighth)
    0.25    // G3 (quarter)
};

SONG_TABLES_MATCH(simpsonsMelody, simpsonsDurations);

static const int gameOfThronesMelody[] PROGMEM = {
    NOTE_G4,  NOTE_C4,  NOTE_DS4, NOTE_F4,  NOTE_G4,  NOTE_C4,  NOTE_DS4, NOTE_F4, NOTE_G4,
    NOTE_C4,  NOTE_DS4, NOTE_F4,  NOTE_G4,  NOTE_C4,  NOTE_DS4, NOTE_F4,  NOTE_G4, NOTE_C4,
    NOTE_E4,  NOTE_F4,  NOTE_G4,  NOTE_C4,  NOTE_E4,  NOTE_F4,  NOTE_G4,  NOTE_C4, NOTE_E4,
    NOTE_F4,  NOTE_G4,  NOTE_C4,  NOTE_E4,  NOTE_F4,  NOTE_G4,  NOTE_C4,

    NOTE_DS4, NOTE_F4,  NOTE_G4,  NOTE_C4,  NOTE_DS4, NOTE_F4,  NOTE_D4,  NOTE_F4, NOTE_AS3,
    NOTE_DS4, NOTE_D4,  NOTE_F4,  NOTE_AS3, NOTE_DS4, NOTE_D4,  NOTE_C4,

    NOTE_G4,  NOTE_C4,

    NOTE_DS4, NOTE_F4,  NOTE_G4,  NOTE_C4,  NOTE_DS4, NOTE_F4,  NOTE_D4,  NOTE_F4, NOTE_AS3,
    NOTE_DS4, NOTE_D4,  NOTE_F4,  NOTE_AS3, NOTE_DS4, NOTE_D4,  NOTE_C4,  NOTE_G4, NOTE_C4,
    NOTE_DS4, NOTE_F4,  NOTE_G4,  NOTE_C4,  NOTE_DS4, NOTE_F4,

    NOTE_D4,  NOTE_F4,  NOTE_AS3, NOTE_D4,  NOTE_DS4, NOTE_D4,  NOTE_AS3, NOTE_C4, NOTE_C5,
    NOTE_AS4, NOTE_C4,  NOTE_G4,  NOTE_DS4, NOTE_DS4, NOTE_F4,  NOTE_G4,

    NOTE_C5,  NOTE_AS4, NOTE_C4,  NOTE_G4,  NOTE_DS4, NOTE_DS4, NOTE_D4,  NOTE_C5, NOTE_G4,
    NOTE_GS4, NOTE_AS4, NOTE_C5,  NOTE_G4,  NOTE_GS4, NOTE_AS4, NOTE_C5,  NOTE_G4, NOTE_GS4,
    NOTE_AS4, NOTE_C5,  NOTE_G4,  NOTE_GS4, NOTE_AS4,

    REST,     NOTE_GS5, NOTE_AS5, NOTE_C6,  NOTE_G5,  NOTE_GS5, NOTE_AS5, NOTE_C6, NOTE_G5,
    NOTE_GS5, NOTE_AS5, NOTE_C6,  NOTE_G5,  NOTE_GS5, NOTE_AS5};

static const float gameOfThronesDurations[] PROGMEM = {
    0.125,  0.125,  0.0625, 0.0625, 0.125,  0.125,  0.0625, 0.0625, 0.125,  0.125,  0.0625, 0.0625,
    0.125,  0.125,  0.0625, 0.0625, 0.125,  0.125,  0.0625, 0.0625, 0.125,  0.125,  0.0625, 0.0625,
    0.125,  0.125,  0.0625, 0.0625, 0.125,  0.125,  0.0625, 0.0625, 0.25,   0.25,

    0.0625, 0.0625, 0.25,   0.25,   0.0625, 0.0625, 1.0,    0.25,   0.25,   0.0625, 0.0625, 0.25,
    0.25,   0.0625, 0.0625, 1.0,

    0.25,   0.25,

    0.0625, 0.0625, 0.25,   0.25,   0.0625, 0.0625, 1.0,    0.25,   0.25,   0.0625, 0.0625, 0.25,
    0.25,   0.0625, 0.0625, 1.0,    0.25,   0.25,   0.0625, 0.0625, 0.25,   0.25,   0.0625, 0.0625,

    0.5,    0.25,   0.25,   0.125,  0.125,  0.125,  0.125,  1.0,    0.5,    0.5,    0.5,    0.5,
    0.5,    0.25,   0.25,   1.0,

    0.5,    0.5,    0.5,    0.5,    0.5,    0.25,   0.25,   0.125,  0.125,  0.0625, 0.0625, 0.125,
    0.125,  0.0625, 0.0625, 0.125,  0.125,  0.0625, 0.0625, 0.125,  0.125,  0.0625, 0.0625,

    0.25,   0.0625, 0.0625, 0.125,  0.125,  0.0625, 0.0625, 0.125,  0.0625, 0.0625, 0.0625, 0.125,
    0.125,  0.0625, 0.0625};

SONG_TABLES_MATCH(gameOfThronesMelody, gameOfThronesDurations);

static const int doomMelody[] PROGMEM = {
    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_AS2,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_AS2,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_AS2,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_FS3, NOTE_D3,  NOTE_B2,
    NOTE_A3,  NOTE_FS3, NOTE_B2,  NOTE_D3,  NOTE_FS3, NOTE_A3,  NOTE_FS3, NOTE_D3,  NOTE_B2,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_AS2,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_B3,  NOTE_G3,  NOTE_E3,
    NOTE_G3,  NOTE_B3,  NOTE_E4,  NOTE_G3,  NOTE_B3,  NOTE_E4,  NOTE_B3,  NOTE_G4,  NOTE_B4,

    NOTE_A2,  NOTE_A2,  NOTE_A3,  NOTE_A2,  NOTE_A2,  NOTE_G3,  NOTE_A2,  NOTE_A2,  NOTE_F3,
    NOTE_A2,  NOTE_A2,  NOTE_DS3, NOTE_A2,  NOTE_A2,  NOTE_E3,  NOTE_F3,  NOTE_A2,  NOTE_A2,
    NOTE_A3,  NOTE_A2,  NOTE_A2,  NOTE_G3,  NOTE_A2,  NOTE_A2,  NOTE_F3,  NOTE_A2,  NOTE_A2,
    NOTE_DS3,

    NOTE_A2,  NOTE_A2,  NOTE_A3,  NOTE_A2,  NOTE_A2,  NOTE_G3,  NOTE_A2,  NOTE_A2,  NOTE_F3,
    NOTE_A2,  NOTE_A2,  NOTE_DS3, NOTE_A2,  NOTE_A2,  NOTE_E3,  NOTE_F3,  NOTE_A2,  NOTE_A2,
    NOTE_A3,  NOTE_A2,  NOTE_A2,  NOTE_G3,  NOTE_A2,  NOTE_A2,  NOTE_A3,  NOTE_F3,  NOTE_D3,
    NOTE_A3,  NOTE_F3,  NOTE_D3,  NOTE_C4,  NOTE_A3,  NOTE_F3,  NOTE_A3,  NOTE_F3,  NOTE_D3,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_AS2,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_AS2,

    NOTE_CS3, NOTE_CS3, NOTE_CS4, NOTE_CS3, NOTE_CS3, NOTE_B3,  NOTE_CS3, NOTE_CS3, NOTE_A3,
    NOTE_CS3, NOTE_CS3, NOTE_G3,  NOTE_CS3, NOTE_CS3, NOTE_GS3, NOTE_A3,  NOTE_B2,  NOTE_B2,
    NOTE_B3,  NOTE_B2,  NOTE_B2,  NOTE_A3,  NOTE_B2,  NOTE_B2,  NOTE_G3,  NOTE_B2,  NOTE_B2,
    NOTE_F3,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_B3,  NOTE_G3,  NOTE_E3,
    NOTE_G3,  NOTE_B3,  NOTE_E4,  NOTE_G3,  NOTE_B3,  NOTE_E4,  NOTE_B3,  NOTE_G4,  NOTE_B4,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_AS2,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_FS3, NOTE_DS3, NOTE_B2,
    NOTE_FS3, NOTE_DS3, NOTE_B2,  NOTE_G3,  NOTE_D3,  NOTE_B2,  NOTE_DS4, NOTE_DS3, NOTE_B2,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_AS2,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_E4,  NOTE_B3,  NOTE_G3,
    NOTE_G4,  NOTE_E4,  NOTE_G3,  NOTE_B3,  NOTE_D4,  NOTE_E4,  NOTE_G4,  NOTE_E4,  NOTE_G3,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_AS2,

    NOTE_A2,  NOTE_A2,  NOTE_A3,  NOTE_A2,  NOTE_A2,  NOTE_G3,  NOTE_A2,  NOTE_A2,  NOTE_F3,
    NOTE_A2,  NOTE_A2,  NOTE_DS3, NOTE_A2,  NOTE_A2,  NOTE_E3,  NOTE_F3,  NOTE_A2,  NOTE_A2,
    NOTE_A3,  NOTE_A2,  NOTE_A2,  NOTE_G3,  NOTE_A2,  NOTE_A2,  NOTE_A3,  NOTE_F3,  NOTE_D3,
    NOTE_A3,  NOTE_F3,  NOTE_D3,  NOTE_C4,  NOTE_A3,  NOTE_F3,  NOTE_A3,  NOTE_F3,  NOTE_D3,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_AS2,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_AS2,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_AS2,

    NOTE_E2,  NOTE_E2,  NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_C3,
    NOTE_E2,  NOTE_E2,  NOTE_AS2, NOTE_E2,  NOTE_E2,  NOTE_B2,  NOTE_C3,  NOTE_E2,  NOTE_E2,
    NOTE_E3,  NOTE_E2,  NOTE_E2,  NOTE_D3,  NOTE_E2,  NOTE_E2,  NOTE_B3,  NOTE_G3,  NOTE_E3,
    NOTE_B2,  NOTE_E3,  NOTE_G3,  NOTE_C4,  NOTE_B3,  NOTE_G3,  NOTE_B3,  NOTE_G3,  NOTE_E3};

// Doom durations. The melody above is 22 phrases of two kinds, and every
// phrase of a kind has the same rhythm:
//   riff (28 notes): 27 eighths and a closing half note
//   fill (36 notes): 24 eighths of riff, then a run of 12 sixteenths
// The table is written as that phrase sequence, in the melody's order, so
// the two stay in step: one entry below per four-row phrase above.
#define DOOM_8THS_12 \
  0.125, 0.125, 0.125, 0.125, 0.125, 0.125, 0.125, 0.125, 0.125, 0.125, 0.125, 0.125
#define DOOM_16THS_12 \
  0.0625, 0.0625, 0.0625, 0.0625, 0.0625, 0.0625, 0.0625, 0.0625, 0.0625, 0.0625, 0.0625, 0.0625
#define DOOM_RIFF DOOM_8THS_12, DOOM_8THS_12, 0.125, 0.125, 0.125, 0.5
#define DOOM_FILL DOOM_8THS_12, DOOM_8THS_12, DOOM_16THS_12

static const float doomDurations[] PROGMEM = {
    DOOM_RIFF, DOOM_RIFF, DOOM_RIFF, DOOM_FILL,
    DOOM_RIFF, DOOM_FILL, DOOM_RIFF, DOOM_FILL,
    DOOM_RIFF, DOOM_RIFF, DOOM_RIFF, DOOM_FILL,
    DOOM_RIFF, DOOM_FILL, DOOM_RIFF, DOOM_FILL,
    DOOM_RIFF, DOOM_FILL, DOOM_RIFF, DOOM_RIFF,
    DOOM_RIFF, DOOM_FILL};

#undef DOOM_8THS_12
#undef DOOM_16THS_12
#undef DOOM_RIFF
#undef DOOM_FILL

SONG_TABLES_MATCH(doomMelody, doomDurations);

// These macros build initialiser lists and cannot be constants. They end
// here, so that no file compiled after this one sees them.
#undef DOOM_8THS_12
#undef DOOM_16THS_12
#undef DOOM_RIFF
#undef DOOM_FILL
#undef SONG_TABLES_MATCH

// One line per song: its name, tables, number of notes and tempo.
#define SONG_ENTRY(name, melody, durations, tempo) \
  { name, melody, durations, (uint16_t)(sizeof(melody) / sizeof(melody[0])), tempo }

const Song SONGS[SONG_COUNT] PROGMEM = {
    SONG_ENTRY("Imperial March", imperialMelody, imperialDurations, 120),
    SONG_ENTRY("Tetris Theme", tetrisMelody, tetrisDurations, 140),
    SONG_ENTRY("Super Mario", marioMelody, marioDurations, 180),
    SONG_ENTRY("Pac-Man", pacmanMelody, pacmanDurations, 120),
    SONG_ENTRY("Underworld", underworldMelody, underworldDurations, 150),
    SONG_ENTRY("Simpsons Theme", simpsonsMelody, simpsonsDurations, 160),
    SONG_ENTRY("Game of Thrones", gameOfThronesMelody, gameOfThronesDurations, 100),
    SONG_ENTRY("Doom Theme", doomMelody, doomDurations, 120),
};

#undef SONG_ENTRY

Song songAt(uint8_t index) {
  Song song;
  memcpy_P(&song, &SONGS[index], sizeof(song));
  return song;
}

const __FlashStringHelper *songName(uint8_t index) {
  return (const __FlashStringHelper *)SONGS[index].name;
}
