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
// minute, and a beat is a quarter note. `sixteenths` is the note's length in
// sixteenths of a whole note: 4 for a quarter.
//
// The library works this out in floats, (60000.0 * 4 / tempo) * fraction,
// and drops what is left of a millisecond. In whole numbers it is 15000 *
// sixteenths / tempo, rounded down the same way: for every tempo and every
// length the songs use the result is the same (test/test_song_timing), and
// the firmware needs no floating point.
inline uint32_t noteMs(uint8_t tempo, uint8_t sixteenths) {
  return (uint32_t)15000 * sixteenths / tempo;
}

// A note sounds for nine tenths of its time and is silent for the rest, so
// that two notes of the same pitch can be told apart. A rest is all silence.
// The library's noteMs * 0.9 and * 0.1, rounded down, in whole numbers.
inline uint32_t soundMs(uint32_t noteMs) {
  return noteMs * 9 / 10;
}
inline uint32_t silenceMs(uint32_t noteMs) {
  return noteMs / 10;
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
