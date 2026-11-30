#include "./CassetteSongData.h"

#include <Arduino.h>
#include <Cassette.h>  // NOTE_* and REST

#include "../../SongDurations.h"

// Where the melodies come from: THIRD_PARTY_NOTICES.md, "Melodies of the song
// player". All eight are in the public domain: folk tunes, and works of
// composers who died long ago, written out here as notes - no arrangement of
// anyone's was copied.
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

// Korobeiniki, a Russian folk song: the two phrases of its tune.
static const int korobeinikiMelody[] PROGMEM = {
    NOTE_E5, NOTE_B4, NOTE_C5, NOTE_D5, NOTE_C5, NOTE_B4, NOTE_A4, NOTE_A4, NOTE_C5, NOTE_E5,
    NOTE_D5, NOTE_C5, NOTE_B4, NOTE_B4, NOTE_C5, NOTE_D5, NOTE_E5, NOTE_C5, NOTE_A4, NOTE_A4,
    REST,

    NOTE_D5, NOTE_F5, NOTE_A5, NOTE_G5, NOTE_F5, NOTE_E5, NOTE_C5, NOTE_E5, NOTE_D5, NOTE_C5,
    NOTE_B4, NOTE_B4, NOTE_C5, NOTE_D5, NOTE_E5, NOTE_C5, NOTE_A4, NOTE_A4, REST};

SONG_TABLES_MATCH(korobeinikiMelody, korobeinikiDurations);

// Beethoven, Symphony No. 9 in D minor, Op. 125, last movement (1824).
static const int odeMelody[] PROGMEM = {
    NOTE_E5, NOTE_E5, NOTE_F5, NOTE_G5, NOTE_G5, NOTE_F5, NOTE_E5, NOTE_D5, NOTE_C5,
    NOTE_C5, NOTE_D5, NOTE_E5, NOTE_E5, NOTE_D5, NOTE_D5, NOTE_E5, NOTE_E5, NOTE_F5,
    NOTE_G5, NOTE_G5, NOTE_F5, NOTE_E5, NOTE_D5, NOTE_C5, NOTE_C5, NOTE_D5, NOTE_E5,
    NOTE_D5, NOTE_C5, NOTE_C5, NOTE_D5, NOTE_D5, NOTE_E5, NOTE_C5, NOTE_D5, NOTE_E5,
    NOTE_F5, NOTE_E5, NOTE_C5, NOTE_D5, NOTE_E5, NOTE_F5, NOTE_E5, NOTE_D5, NOTE_C5,
    NOTE_D5, NOTE_G4, NOTE_E5, NOTE_E5, NOTE_F5, NOTE_G5, NOTE_G5, NOTE_F5, NOTE_E5,
    NOTE_D5, NOTE_C5, NOTE_C5, NOTE_D5, NOTE_E5, NOTE_D5, NOTE_C5, NOTE_C5};

SONG_TABLES_MATCH(odeMelody, odeDurations);

// Beethoven, Bagatelle in A minor, WoO 59, "Fur Elise" (1810), its first theme.
static const int furEliseMelody[] PROGMEM = {
    NOTE_E5, NOTE_DS5, NOTE_E5,  NOTE_DS5, NOTE_E5,  NOTE_B4, NOTE_D5,  NOTE_C5, NOTE_A4, REST,
    NOTE_C4, NOTE_E4,  NOTE_A4,  NOTE_B4,  REST,     NOTE_E4, NOTE_GS4, NOTE_B4, NOTE_C5, REST,
    NOTE_E4, NOTE_E5,  NOTE_DS5, NOTE_E5,  NOTE_DS5, NOTE_E5, NOTE_B4,  NOTE_D5, NOTE_C5, NOTE_A4,
    REST,    NOTE_C4,  NOTE_E4,  NOTE_A4,  NOTE_B4,  REST,    NOTE_E4,  NOTE_C5, NOTE_B4, NOTE_A4};

SONG_TABLES_MATCH(furEliseMelody, furEliseDurations);

// Frere Jacques, a French folk round (18th century).
static const int frereJacquesMelody[] PROGMEM = {
    NOTE_C5, NOTE_D5, NOTE_E5, NOTE_C5, NOTE_C5, NOTE_D5, NOTE_E5, NOTE_C5,
    NOTE_E5, NOTE_F5, NOTE_G5, NOTE_E5, NOTE_F5, NOTE_G5, NOTE_G5, NOTE_A5,
    NOTE_G5, NOTE_F5, NOTE_E5, NOTE_C5, NOTE_G5, NOTE_A5, NOTE_G5, NOTE_F5,
    NOTE_E5, NOTE_C5, NOTE_C5, NOTE_G4, NOTE_C5, NOTE_C5, NOTE_G4, NOTE_C5};

SONG_TABLES_MATCH(frereJacquesMelody, frereJacquesDurations);

// Grieg, Peer Gynt, Op. 23 (1875), "In the Hall of the Mountain King", its theme.
static const int mountainKingMelody[] PROGMEM = {
    NOTE_B4,  NOTE_CS5, NOTE_D5, NOTE_E5,  NOTE_FS5, NOTE_D5,  NOTE_FS5, NOTE_F5,  NOTE_CS5,
    NOTE_F5,  NOTE_E5,  NOTE_C5, NOTE_E5,  NOTE_B4,  NOTE_CS5, NOTE_D5,  NOTE_E5,  NOTE_FS5,
    NOTE_D5,  NOTE_FS5, NOTE_B5, NOTE_A5,  NOTE_FS5, NOTE_D5,  NOTE_FS5, NOTE_A5,  NOTE_B4,
    NOTE_CS5, NOTE_D5,  NOTE_E5, NOTE_FS5, NOTE_D5,  NOTE_FS5, NOTE_F5,  NOTE_CS5, NOTE_F5,
    NOTE_E5,  NOTE_C5,  NOTE_E5, NOTE_B4,  NOTE_CS5, NOTE_D5,  NOTE_E5,  NOTE_FS5, NOTE_D5,
    NOTE_FS5, NOTE_B5,  NOTE_A5, NOTE_FS5, NOTE_D5,  NOTE_FS5, NOTE_A5};

SONG_TABLES_MATCH(mountainKingMelody, mountainKingDurations);

// "Ah! vous dirai-je, maman", a French folk melody (1761), sung as "Twinkle, Twinkle, Little Star".
static const int twinkleMelody[] PROGMEM = {
    NOTE_C5, NOTE_C5, NOTE_G5, NOTE_G5, NOTE_A5, NOTE_A5, NOTE_G5, NOTE_F5, NOTE_F5,
    NOTE_E5, NOTE_E5, NOTE_D5, NOTE_D5, NOTE_C5, NOTE_G5, NOTE_G5, NOTE_F5, NOTE_F5,
    NOTE_E5, NOTE_E5, NOTE_D5, NOTE_G5, NOTE_G5, NOTE_F5, NOTE_F5, NOTE_E5, NOTE_E5,
    NOTE_D5, NOTE_C5, NOTE_C5, NOTE_G5, NOTE_G5, NOTE_A5, NOTE_A5, NOTE_G5, NOTE_F5,
    NOTE_F5, NOTE_E5, NOTE_E5, NOTE_D5, NOTE_D5, NOTE_C5};

SONG_TABLES_MATCH(twinkleMelody, twinkleDurations);

// Greensleeves, an English folk song (16th century).
static const int greensleevesMelody[] PROGMEM = {
    NOTE_A4, NOTE_C5, NOTE_D5, NOTE_E5,  NOTE_F5,  NOTE_E5,  NOTE_D5, NOTE_B4,  NOTE_G4, NOTE_A4,
    NOTE_B4, NOTE_C5, NOTE_A4, NOTE_A4,  NOTE_GS4, NOTE_A4,  NOTE_B4, NOTE_GS4, NOTE_E4, NOTE_A4,
    NOTE_C5, NOTE_D5, NOTE_E5, NOTE_F5,  NOTE_E5,  NOTE_D5,  NOTE_B4, NOTE_G4,  NOTE_A4, NOTE_B4,
    NOTE_C5, NOTE_B4, NOTE_A4, NOTE_GS4, NOTE_FS4, NOTE_GS4, NOTE_A4};

SONG_TABLES_MATCH(greensleevesMelody, greensleevesDurations);

// Stephen Foster, "Oh! Susanna" (1848).
static const int susannaMelody[] PROGMEM = {
    NOTE_C5, NOTE_D5, NOTE_E5, NOTE_G5, NOTE_G5, NOTE_A5, NOTE_G5, NOTE_E5, NOTE_C5, NOTE_D5,
    NOTE_E5, NOTE_E5, NOTE_D5, NOTE_C5, NOTE_D5, NOTE_C5, NOTE_D5, NOTE_E5, NOTE_G5, NOTE_G5,
    NOTE_A5, NOTE_G5, NOTE_E5, NOTE_C5, NOTE_D5, NOTE_E5, NOTE_E5, NOTE_D5, NOTE_D5, NOTE_C5};

SONG_TABLES_MATCH(susannaMelody, susannaDurations);

// The macro ends here, so that no file compiled after this one sees it.
#undef SONG_TABLES_MATCH

// One line per song: its name, tables, number of notes and tempo.
#define SONG_ENTRY(name, melody, durations, tempo) \
  {name, melody, durations, (uint16_t)(sizeof(melody) / sizeof(melody[0])), tempo}

// The table itself, in flash and read only here: an entry with songAt().
const Song SONGS[SONG_COUNT] PROGMEM = {
    SONG_ENTRY("Ode to Joy", odeMelody, odeDurations, 120),
    SONG_ENTRY("Korobeiniki", korobeinikiMelody, korobeinikiDurations, 140),
    SONG_ENTRY("Fur Elise", furEliseMelody, furEliseDurations, 110),
    SONG_ENTRY("Frere Jacques", frereJacquesMelody, frereJacquesDurations, 120),
    SONG_ENTRY("Mountain King", mountainKingMelody, mountainKingDurations, 150),
    SONG_ENTRY("Twinkle Twinkle", twinkleMelody, twinkleDurations, 120),
    SONG_ENTRY("Greensleeves", greensleevesMelody, greensleevesDurations, 120),
    SONG_ENTRY("Oh! Susanna", susannaMelody, susannaDurations, 130),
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
