#ifndef CASSETTE_SONG_DATA_H
#define CASSETTE_SONG_DATA_H

#include <Arduino.h>

// The songs of the song player.
//
// A song is two flash tables of the same length - the notes and how long
// each is held, as a fraction of a whole note - and a tempo in beats per
// minute. The lengths are checked at compile time where the tables are
// defined: a duration table shorter than its melody would be read past its
// end, with the bus held.
struct Song {
  char name[16];             // as the menu and the log show it
  const int* melody;         // NOTE_* frequencies and REST, in flash
  const uint8_t* durations;  // one per note, in flash: see songNoteFraction()
  uint16_t length;           // notes
  uint8_t tempo;             // beats per minute
};

const uint8_t SONG_COUNT = 8;

// The table itself is in flash. Read an entry with songAt(), never directly.
extern const Song SONGS[SONG_COUNT];

// A copy of one song's entry.
Song songAt(uint8_t index);

// How long note `note` of a song is held, as a fraction of a whole note.
float songNoteFraction(const Song& song, uint16_t note);

// A song's name as a flash string.
const __FlashStringHelper* songName(uint8_t index);

#endif  // CASSETTE_SONG_DATA_H
