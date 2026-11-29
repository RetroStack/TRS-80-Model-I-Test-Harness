#include "./CassetteSongData.h"

#include <Arduino.h>
#include <Cassette.h>  // NOTE_* and REST

#include "../../SongDurations.h"

// Where the melodies come from: THIRD_PARTY_NOTICES.md, "Melodies of the song
// player". Tetris Theme is Korobeiniki, a Russian folk song in the public
// domain; the seven others are themes still under copyright, with no licence
// recorded, and are replaced with public-domain melodies.
//
// Song data format.
//
// A song is two parallel flash tables: a melody of note frequencies in Hz
// (NOTE_* or REST), here, and for each note its length as a fraction of a
// whole note (0.25 = quarter, 0.125 = eighth), in SongDurations.h as an index
// into SONG_FRACTIONS. Playback reads durations[i] for every melody[i], so the
// two tables MUST have the same number of entries: a short durations table is
// a read past the end of the array, and the song is played with the bus held.
// SONG_TABLES_MATCH checks that at compile time for every song, and each
// length is derived from its table, never typed in.
#define SONG_TABLES_MATCH(melody, durations)                                                    \
  static_assert(sizeof(melody) / sizeof(melody[0]) == sizeof(durations) / sizeof(durations[0]), \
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

SONG_TABLES_MATCH(marioMelody, marioDurations);

static const int tetrisMelody[] PROGMEM = {
    NOTE_E5, NOTE_B4, NOTE_C5, NOTE_D5, NOTE_C5, NOTE_B4, NOTE_A4, NOTE_A4, NOTE_C5, NOTE_E5,
    NOTE_D5, NOTE_C5, NOTE_B4, NOTE_B4, NOTE_C5, NOTE_D5, NOTE_E5, NOTE_C5, NOTE_A4, NOTE_A4,
    REST,

    NOTE_D5, NOTE_F5, NOTE_A5, NOTE_G5, NOTE_F5, NOTE_E5, NOTE_C5, NOTE_E5, NOTE_D5, NOTE_C5,
    NOTE_B4, NOTE_B4, NOTE_C5, NOTE_D5, NOTE_E5, NOTE_C5, NOTE_A4, NOTE_A4, REST};

SONG_TABLES_MATCH(tetrisMelody, tetrisDurations);

static const int pacmanMelody[] PROGMEM = {
    NOTE_B4, NOTE_B5, NOTE_FS5, NOTE_DS5, NOTE_B5, NOTE_FS5, NOTE_DS5, NOTE_C5,  NOTE_C6,
    NOTE_G6, NOTE_E6, NOTE_C6,  NOTE_G6,  NOTE_E6,

    NOTE_B4, NOTE_B5, NOTE_FS5, NOTE_DS5, NOTE_B5, NOTE_FS5, NOTE_DS5, NOTE_DS5, NOTE_E5,
    NOTE_F5, NOTE_F5, NOTE_FS5, NOTE_G5,  NOTE_G5, NOTE_GS5, NOTE_A5,  NOTE_B5};

SONG_TABLES_MATCH(pacmanMelody, pacmanDurations);

static const int underworldMelody[] PROGMEM = {
    NOTE_C4,  NOTE_C5,  NOTE_A3,  NOTE_A4,  NOTE_AS3, NOTE_AS4, REST,     REST,
    NOTE_C4,  NOTE_C5,  NOTE_A3,  NOTE_A4,  NOTE_AS3, NOTE_AS4, REST,     REST,
    NOTE_F3,  NOTE_F4,  NOTE_D3,  NOTE_D4,  NOTE_DS3, NOTE_DS4, REST,     REST,
    NOTE_F3,  NOTE_F4,  NOTE_D3,  NOTE_D4,  NOTE_DS3, NOTE_DS4, REST,     REST,
    NOTE_DS4, NOTE_CS4, NOTE_D4,  NOTE_CS4, NOTE_DS4, NOTE_DS4, NOTE_GS3, NOTE_G3,
    NOTE_CS4, NOTE_C4,  NOTE_FS4, NOTE_F4,  NOTE_E3,  NOTE_AS4, NOTE_A4,  NOTE_GS4,
    NOTE_DS4, NOTE_B3,  NOTE_AS3, NOTE_A3,  NOTE_GS3, REST,     REST,     REST};

SONG_TABLES_MATCH(underworldMelody, underworldDurations);

static const int simpsonsMelody[] PROGMEM = {
    NOTE_C4, NOTE_E4, NOTE_FS4, NOTE_A4,  NOTE_G4,  NOTE_E4,
    NOTE_C4, NOTE_G3, NOTE_FS3, NOTE_FS3, NOTE_FS3, NOTE_G3,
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

SONG_TABLES_MATCH(doomMelody, doomDurations);

// The macro ends here, so that no file compiled after this one sees it.
#undef SONG_TABLES_MATCH

// One line per song: its name, tables, number of notes and tempo.
#define SONG_ENTRY(name, melody, durations, tempo) \
  {name, melody, durations, (uint16_t)(sizeof(melody) / sizeof(melody[0])), tempo}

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

float songNoteFraction(const Song& song, uint16_t note) {
  return songFraction(song.durations, note);
}

const __FlashStringHelper* songName(uint8_t index) {
  return (const __FlashStringHelper*)SONGS[index].name;
}
