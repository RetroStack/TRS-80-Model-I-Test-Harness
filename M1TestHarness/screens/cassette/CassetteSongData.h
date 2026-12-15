#ifndef CASSETTE_SONG_DATA_H
#define CASSETTE_SONG_DATA_H

#include <Arduino.h>

// The songs of the song player.
namespace CassetteSongData {

// A song is a flash table of notes, each its pitch and how long it is held
// (SongNotes.h), and a tempo in beats per minute.
struct Song {
  char name[16];         // as the menu and the log show it
  const uint8_t* notes;  // in flash: see songNoteHz() and songNoteSixteenths()
  uint16_t length;       // notes
  uint8_t tempo;         // beats per minute
};

const uint8_t SONG_COUNT = 8;

// A copy of one song's entry.
Song songAt(uint8_t index);

// How long note `note` of a song is held, in sixteenths of a whole note.
uint8_t songNoteSixteenths(const Song& song, uint16_t note);

// The frequency of note `note` of a song, in Hz; REST for a rest.
uint16_t songNoteHz(const Song& song, uint16_t note);

// A song's name as a flash string.
const __FlashStringHelper* songName(uint8_t index);

}  // namespace CassetteSongData

#endif  // CASSETTE_SONG_DATA_H
