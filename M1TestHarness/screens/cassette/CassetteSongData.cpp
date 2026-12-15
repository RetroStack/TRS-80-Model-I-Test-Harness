#include "./CassetteSongData.h"

#include <Arduino.h>
#include <Cassette.h>  // NOTE_* and REST

#include "../../SongNotes.h"

// The melodies are in SongNotes.h, a byte a note; THIRD_PARTY_NOTICES.md says
// where they come from.

namespace CassetteSongData {

// The frequency of each pitch of Songs::Pitch, in its order: the library's
// NOTE_*, and REST for silence.
static const uint16_t SONG_HZ[] PROGMEM = {REST,    NOTE_C4, NOTE_E4,  NOTE_FS4, NOTE_G4, NOTE_GS4,
                                           NOTE_A4, NOTE_B4, NOTE_C5,  NOTE_CS5, NOTE_D5, NOTE_DS5,
                                           NOTE_E5, NOTE_F5, NOTE_FS5, NOTE_G5,  NOTE_A5, NOTE_B5};
static_assert(sizeof(SONG_HZ) / sizeof(SONG_HZ[0]) == Songs::PITCH_COUNT,
              "a frequency for every pitch");

// One line per song: its name, notes, number of notes and tempo. A song's
// length is its table's, never typed in.
#define SONG_ENTRY(name, notes, tempo) {name, notes, (uint16_t)sizeof(notes), tempo}

// The table itself, in flash and read only here: an entry with songAt().
const Song SONGS[SONG_COUNT] PROGMEM = {
    SONG_ENTRY("Ode to Joy", Songs::ODE, 120),
    SONG_ENTRY("Korobeiniki", Songs::KOROBEINIKI, 140),
    SONG_ENTRY("Fur Elise", Songs::FUR_ELISE, 110),
    SONG_ENTRY("Frere Jacques", Songs::FRERE_JACQUES, 120),
    SONG_ENTRY("Mountain King", Songs::MOUNTAIN_KING, 150),
    SONG_ENTRY("Twinkle Twinkle", Songs::TWINKLE, 120),
    SONG_ENTRY("Greensleeves", Songs::GREENSLEEVES, 120),
    SONG_ENTRY("Oh! Susanna", Songs::SUSANNA, 130),
};

// The macro ends here, so that no file compiled after this one sees it.
#undef SONG_ENTRY

Song songAt(uint8_t index) {
  Song song;
  memcpy_P(&song, &SONGS[index], sizeof(song));
  return song;
}

uint8_t songNoteSixteenths(const Song& song, uint16_t note) {
  return Songs::sixteenthsOf(pgm_read_byte(&song.notes[note]));
}

uint16_t songNoteHz(const Song& song, uint16_t note) {
  return pgm_read_word(&SONG_HZ[Songs::pitchOf(pgm_read_byte(&song.notes[note]))]);
}

const __FlashStringHelper* songName(uint8_t index) {
  return (const __FlashStringHelper*)SONGS[index].name;
}

}  // namespace CassetteSongData
