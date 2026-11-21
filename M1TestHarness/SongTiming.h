#ifndef SONG_TIMING_H
#define SONG_TIMING_H

// How long a note of a song sounds, and how far a song has got.
//
// The song player plays the notes one by one, so that it can show progress
// and be stopped between two of them. The arithmetic is the library's
// (Cassette::playSongPGM), down to where it drops a fraction: the songs must
// sound as they did.
//
// No Arduino dependency: the host tests in test/test_song_timing run this.

#include <stdint.h>

namespace SongTiming {

// The time a note takes, sound and silence together. `tempo` is in beats per
// minute, and a beat is a quarter note. `fraction` is the note's length as a
// part of a whole note: 0.25 for a quarter.
inline uint32_t noteMs(uint8_t tempo, float fraction) {
  const float wholeNoteMs = (60000.0f * 4) / tempo;
  return (uint32_t)(wholeNoteMs * fraction);
}

// A note sounds for nine tenths of its time and is silent for the rest, so
// that two notes of the same pitch can be told apart. A rest is all silence.
inline uint32_t soundMs(uint32_t noteMs) {
  return (uint32_t)(noteMs * 0.9f);
}
inline uint32_t silenceMs(uint32_t noteMs) {
  return (uint32_t)(noteMs * 0.1f);
}

// How much of a song is over when `played` of its `total` notes are, in
// percent.
inline uint8_t percentDone(uint16_t played, uint16_t total) {
  if (total == 0 || played >= total) {
    return 100;
  }
  return (uint8_t)(((uint32_t)played * 100) / total);
}

}  // namespace SongTiming

#endif  // SONG_TIMING_H
