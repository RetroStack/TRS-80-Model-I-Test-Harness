#ifndef SONG_NOTES_H
#define SONG_NOTES_H

// The melodies of the song player, a byte a note: its pitch in the low five
// bits, and in the top three its length, as an index into SONG_SIXTEENTHS.
// Written note(E5, 4): E5 for four sixteenths of a whole note, a quarter. Two
// tables, a 16-bit frequency and a length a note, took three times the
// flash.
//
// Where the melodies come from: THIRD_PARTY_NOTICES.md, "Melodies of the song
// player". All eight are in the public domain: folk tunes, and works of
// composers who died long ago, written out here as notes - no arrangement of
// anyone's was copied.
//
// No Arduino dependency: test/test_song_timing reads the tables. The
// pitches' frequencies are the library's NOTE_* (CassetteSongData.cpp).

#include <stdint.h>

#include "./FlashData.h"

// A note's length in sixteenths of a whole note: dotted quarter, quarter,
// eighth, half, dotted half, whole, sixteenth.
constexpr uint8_t SONG_SIXTEENTHS[] PROGMEM = {6, 4, 2, 8, 12, 16, 1};
const uint8_t SONG_LENGTH_COUNT = (uint8_t)sizeof(SONG_SIXTEENTHS);

namespace Songs {

// The pitches the melodies use, and silence: a rest.
enum Pitch : uint8_t {
  SILENCE,
  C4,
  E4,
  FS4,
  G4,
  GS4,
  A4,
  B4,
  C5,
  CS5,
  D5,
  DS5,
  E5,
  F5,
  FS5,
  G5,
  A5,
  B5,
  PITCH_COUNT
};

// A non-constant expression: a length that is not one of SONG_SIXTEENTHS
// makes a melody fail to compile.
inline uint8_t unknownLength() {
  return 0;
}

// The place of a length in SONG_SIXTEENTHS, searched from `from` on. At
// compile time only: SONG_SIXTEENTHS is in flash.
constexpr uint8_t lengthIndex(uint8_t sixteenths, uint8_t from = 0) {
  return from == SONG_LENGTH_COUNT             ? unknownLength()
         : SONG_SIXTEENTHS[from] == sixteenths ? from
                                               : lengthIndex(sixteenths, (uint8_t)(from + 1));
}

constexpr uint8_t note(Pitch pitch, uint8_t sixteenths) {
  return (uint8_t)(pitch | lengthIndex(sixteenths) << 5);
}

inline uint8_t pitchOf(uint8_t note) {
  return (uint8_t)(note & 0x1F);
}

inline uint8_t sixteenthsOf(uint8_t note) {
  return pgm_read_byte(&SONG_SIXTEENTHS[note >> 5]);
}

// Korobeiniki, a Russian folk song: the two phrases of its tune.
constexpr uint8_t KOROBEINIKI[] PROGMEM = {
    note(E5, 4), note(B4, 2), note(C5, 2),      note(D5, 4),     note(C5, 2), note(B4, 2),
    note(A4, 4), note(A4, 2), note(C5, 2),      note(E5, 4),     note(D5, 2), note(C5, 2),
    note(B4, 4), note(B4, 2), note(C5, 2),      note(D5, 4),     note(E5, 4), note(C5, 4),
    note(A4, 4), note(A4, 4), note(SILENCE, 4), note(D5, 6),     note(F5, 2), note(A5, 4),
    note(G5, 2), note(F5, 2), note(E5, 6),      note(C5, 2),     note(E5, 4), note(D5, 2),
    note(C5, 2), note(B4, 4), note(B4, 2),      note(C5, 2),     note(D5, 4), note(E5, 4),
    note(C5, 4), note(A4, 4), note(A4, 4),      note(SILENCE, 4)};

// Beethoven, Symphony No. 9 in D minor, Op. 125, last movement (1824).
constexpr uint8_t ODE[] PROGMEM = {
    note(E5, 4), note(E5, 4), note(F5, 4), note(G5, 4), note(G5, 4), note(F5, 4), note(E5, 4),
    note(D5, 4), note(C5, 4), note(C5, 4), note(D5, 4), note(E5, 4), note(E5, 6), note(D5, 2),
    note(D5, 8), note(E5, 4), note(E5, 4), note(F5, 4), note(G5, 4), note(G5, 4), note(F5, 4),
    note(E5, 4), note(D5, 4), note(C5, 4), note(C5, 4), note(D5, 4), note(E5, 4), note(D5, 6),
    note(C5, 2), note(C5, 8), note(D5, 4), note(D5, 4), note(E5, 4), note(C5, 4), note(D5, 4),
    note(E5, 2), note(F5, 2), note(E5, 4), note(C5, 4), note(D5, 4), note(E5, 2), note(F5, 2),
    note(E5, 4), note(D5, 4), note(C5, 4), note(D5, 4), note(G4, 8), note(E5, 4), note(E5, 4),
    note(F5, 4), note(G5, 4), note(G5, 4), note(F5, 4), note(E5, 4), note(D5, 4), note(C5, 4),
    note(C5, 4), note(D5, 4), note(E5, 4), note(D5, 6), note(C5, 2), note(C5, 8)};

// Beethoven, Bagatelle in A minor, WoO 59, "Fur Elise" (1810), its first theme.
constexpr uint8_t FUR_ELISE[] PROGMEM = {
    note(E5, 1),      note(DS5, 1), note(E5, 1),  note(DS5, 1), note(E5, 1),
    note(B4, 1),      note(D5, 1),  note(C5, 1),  note(A4, 2),  note(SILENCE, 1),
    note(C4, 1),      note(E4, 1),  note(A4, 1),  note(B4, 2),  note(SILENCE, 1),
    note(E4, 1),      note(GS4, 1), note(B4, 1),  note(C5, 2),  note(SILENCE, 1),
    note(E4, 1),      note(E5, 1),  note(DS5, 1), note(E5, 1),  note(DS5, 1),
    note(E5, 1),      note(B4, 1),  note(D5, 1),  note(C5, 1),  note(A4, 2),
    note(SILENCE, 1), note(C4, 1),  note(E4, 1),  note(A4, 1),  note(B4, 2),
    note(SILENCE, 1), note(E4, 1),  note(C5, 1),  note(B4, 1),  note(A4, 6)};

// Frere Jacques, a French folk round (18th century).
constexpr uint8_t FRERE_JACQUES[] PROGMEM = {
    note(C5, 4), note(D5, 4), note(E5, 4), note(C5, 4), note(C5, 4), note(D5, 4), note(E5, 4),
    note(C5, 4), note(E5, 4), note(F5, 4), note(G5, 8), note(E5, 4), note(F5, 4), note(G5, 8),
    note(G5, 2), note(A5, 2), note(G5, 2), note(F5, 2), note(E5, 4), note(C5, 4), note(G5, 2),
    note(A5, 2), note(G5, 2), note(F5, 2), note(E5, 4), note(C5, 4), note(C5, 4), note(G4, 4),
    note(C5, 8), note(C5, 4), note(G4, 4), note(C5, 8)};

// Grieg, Peer Gynt, Op. 23 (1875), "In the Hall of the Mountain King", its theme.
constexpr uint8_t MOUNTAIN_KING[] PROGMEM = {
    note(B4, 2),  note(CS5, 2), note(D5, 2),  note(E5, 2),  note(FS5, 2), note(D5, 2),
    note(FS5, 4), note(F5, 2),  note(CS5, 2), note(F5, 4),  note(E5, 2),  note(C5, 2),
    note(E5, 4),  note(B4, 2),  note(CS5, 2), note(D5, 2),  note(E5, 2),  note(FS5, 2),
    note(D5, 2),  note(FS5, 2), note(B5, 2),  note(A5, 2),  note(FS5, 2), note(D5, 2),
    note(FS5, 2), note(A5, 8),  note(B4, 2),  note(CS5, 2), note(D5, 2),  note(E5, 2),
    note(FS5, 2), note(D5, 2),  note(FS5, 4), note(F5, 2),  note(CS5, 2), note(F5, 4),
    note(E5, 2),  note(C5, 2),  note(E5, 4),  note(B4, 2),  note(CS5, 2), note(D5, 2),
    note(E5, 2),  note(FS5, 2), note(D5, 2),  note(FS5, 2), note(B5, 2),  note(A5, 2),
    note(FS5, 2), note(D5, 2),  note(FS5, 2), note(A5, 8)};

// "Ah! vous dirai-je, maman", a French folk melody (1761), sung as "Twinkle, Twinkle, Little Star".
constexpr uint8_t TWINKLE[] PROGMEM = {
    note(C5, 4), note(C5, 4), note(G5, 4), note(G5, 4), note(A5, 4), note(A5, 4), note(G5, 8),
    note(F5, 4), note(F5, 4), note(E5, 4), note(E5, 4), note(D5, 4), note(D5, 4), note(C5, 8),
    note(G5, 4), note(G5, 4), note(F5, 4), note(F5, 4), note(E5, 4), note(E5, 4), note(D5, 8),
    note(G5, 4), note(G5, 4), note(F5, 4), note(F5, 4), note(E5, 4), note(E5, 4), note(D5, 8),
    note(C5, 4), note(C5, 4), note(G5, 4), note(G5, 4), note(A5, 4), note(A5, 4), note(G5, 8),
    note(F5, 4), note(F5, 4), note(E5, 4), note(E5, 4), note(D5, 4), note(D5, 4), note(C5, 8)};

// Greensleeves, an English folk song (16th century).
constexpr uint8_t GREENSLEEVES[] PROGMEM = {
    note(A4, 4),  note(C5, 8), note(D5, 4), note(E5, 6),  note(F5, 2), note(E5, 4),  note(D5, 8),
    note(B4, 4),  note(G4, 6), note(A4, 2), note(B4, 4),  note(C5, 8), note(A4, 4),  note(A4, 6),
    note(GS4, 2), note(A4, 4), note(B4, 8), note(GS4, 4), note(E4, 8), note(A4, 4),  note(C5, 8),
    note(D5, 4),  note(E5, 6), note(F5, 2), note(E5, 4),  note(D5, 8), note(B4, 4),  note(G4, 6),
    note(A4, 2),  note(B4, 4), note(C5, 6), note(B4, 2),  note(A4, 4), note(GS4, 6), note(FS4, 2),
    note(GS4, 4), note(A4, 12)};

// Stephen Foster, "Oh! Susanna" (1848).
constexpr uint8_t SUSANNA[] PROGMEM = {
    note(C5, 2), note(D5, 2), note(E5, 4),  note(G5, 4), note(G5, 6), note(A5, 2),
    note(G5, 4), note(E5, 4), note(C5, 6),  note(D5, 2), note(E5, 4), note(E5, 4),
    note(D5, 4), note(C5, 4), note(D5, 12), note(C5, 2), note(D5, 2), note(E5, 4),
    note(G5, 4), note(G5, 6), note(A5, 2),  note(G5, 4), note(E5, 4), note(C5, 6),
    note(D5, 2), note(E5, 4), note(E5, 4),  note(D5, 4), note(D5, 4), note(C5, 16)};

}  // namespace Songs

#endif  // SONG_NOTES_H
