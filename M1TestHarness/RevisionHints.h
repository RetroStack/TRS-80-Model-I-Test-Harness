#ifndef REVISION_HINTS_H
#define REVISION_HINTS_H

// Which main board this could be, from what the harness has seen of it.
//
// The board revision cannot be read from the expansion connector, and it is
// not set from here: the operator sets it (BoardRevision.h). But three
// things the harness sees anyway narrow it down, and are shown as a hint -
// and as a warning when they do not fit what is set.
//
//   pin 39     ground on a Rev G and on the Japanese boards, +5 V on a
//              Rev A, D and E (docs/constraints.md, section 21). It says
//              which only while a main board is powered and answering: off,
//              the +5 V of an older board reads as ground too.
//   RAS*, CAS* a Rev A keeps driving them with TEST* held (section 19):
//              the bus check finds them held high on a Rev A, and on no
//              other board unless the lines are shorted.
//   video RAM  the Japanese boards store all eight bits. A US board that
//              does not store bit 6 is not one of them. One that does may
//              be Japanese or carry the lower-case modification.
//
// Each of them has another explanation, which the screen names. A hint is a
// reason to look, not a finding.
//
// Two patterns of the bus check are a board's own and no fault, once the
// board is set: what a Rev A holds on its control lines, and what a Japanese
// board's pull-up pack holds on its data lines (below).
//
// No Arduino dependency: test/test_revision_hints.

#include <stdint.h>

#include "./Bits.h"
#include "./BoardRevision.h"
#include "./ControlLine.h"
#include "./FlashData.h"
#include "./TextBuilder.h"

namespace RevisionHints {

// A set of boards.
const uint8_t REV_A = 1;
const uint8_t REV_D = 2;
const uint8_t REV_E = 4;
const uint8_t REV_G = 8;
const uint8_t JAPANESE = 16;
const uint8_t ALL = 31;

struct Signs {
  bool modelIAnswers;   // a powered main board answered a read
  bool pin39Low;        // read while it answered
  bool busChecked;      // the bus check judged RAS* and CAS* with TEST* held
  bool rasCasHeldHigh;  // and found both held high
  bool videoKnown;      // hardware detection got an answer from video RAM
  bool storesBit6;      // which keeps bit 6
};

// The boards that fit. ALL when nothing was seen; 0 when the signs do not
// fit any board together - ground on pin 39 and RAS* held, say: then
// something is wrong with a line, and that is worth more than a revision.
inline uint8_t fitting(const Signs& signs) {
  if (!signs.modelIAnswers) {
    return ALL;  // nothing here says anything about a board that is off
  }
  uint8_t boards = signs.pin39Low ? (uint8_t)(REV_G | JAPANESE) : (uint8_t)(REV_A | REV_D | REV_E);
  if (signs.busChecked) {
    boards = (uint8_t)(boards & (signs.rasCasHeldHigh ? REV_A : (uint8_t)(ALL & ~REV_A)));
  }
  if (signs.videoKnown && !signs.storesBit6) {
    boards = (uint8_t)(boards & ~JAPANESE);
  }
  return boards;
}

// What a Rev A holds with TEST* low, as masks of control lines
// (ControlLine.h): RAS* and CAS* high, MUX low. On that board it is no
// fault. On any other it is three stuck lines.
const uint16_t REV_A_HOLDS_HIGH =
    ControlLines::maskOf(ControlLine::RAS) | ControlLines::maskOf(ControlLine::CAS);
const uint16_t REV_A_HOLDS_LOW = ControlLines::maskOf(ControlLine::MUX);

// Whether the stuck control lines include a Rev A's three, all of them.
inline bool showsRevAPattern(uint16_t stuckHigh, uint16_t stuckLow) {
  return (stuckHigh & REV_A_HOLDS_HIGH) == REV_A_HOLDS_HIGH &&
         (stuckLow & REV_A_HOLDS_LOW) == REV_A_HOLDS_LOW;
}

// Takes out of the stuck lines what a Rev A holds by design. True when
// anything was taken out. Only for a board that is set to Rev A: whatever
// else is stuck stays, and so does one of the three held the wrong way.
inline bool forgiveRevA(uint16_t& stuckHigh, uint16_t& stuckLow) {
  const bool any = (stuckHigh & REV_A_HOLDS_HIGH) != 0 || (stuckLow & REV_A_HOLDS_LOW) != 0;
  stuckHigh = (uint16_t)(stuckHigh & ~REV_A_HOLDS_HIGH);
  stuckLow = (uint16_t)(stuckLow & ~REV_A_HOLDS_LOW);
  return any;
}

// What a Japanese board holds with TEST* low: D0-D7 high, through the 4.7k
// pack on the connector's data lines (RP1 in the TEC 20 and 50 netlists),
// which nothing else drives then. The bus check finds all eight held high.
// Driven LOW alone for a moment, a line that a resistor holds gives way - but
// so does one that a TTL output drives HIGH, which the LOW drive overcomes as
// well. Giving way proves no resistor: the lines are not counted only on a
// board set to a Japanese one. On any other, all eight giving way is a reason
// to ask whether the setting is right.
const uint8_t PULL_UP_PACK = 0xFF;

// Takes out of the data lines held high (stuckHigh) those that gave way when
// driven LOW (gaveWay), on a board set to a Japanese one. True when anything
// was taken out. A line that did not give way is held by more than a
// resistor, and stays.
inline bool forgivePullUpPack(BoardRevision set, uint16_t& stuckHigh, uint8_t gaveWay) {
  if (familyOf(set) != BoardFamily::JAPANESE) {
    return false;
  }
  const uint16_t taken = (uint16_t)(stuckHigh & gaveWay);
  stuckHigh = (uint16_t)(stuckHigh & ~taken);
  return taken != 0;
}

// Whether the data lines show what the pack holds: all eight held high, and
// all eight gave way.
inline bool showsPullUpPack(uint16_t stuckHigh, uint8_t gaveWay) {
  return (stuckHigh & gaveWay & PULL_UP_PACK) == PULL_UP_PACK;
}

// The set a revision is in. Unknown is in none: nothing is set. Rev A to G
// are 1 to 4, and their sets 1 << (revision - 1). (Comparisons and a shift,
// no switch: a switch that maps values becomes a table in RAM on the Mega.)
static_assert((uint8_t)BoardRevision::REV_A == 1 && (uint8_t)BoardRevision::REV_D == 2 &&
                  (uint8_t)BoardRevision::REV_E == 3 && (uint8_t)BoardRevision::REV_G == 4 &&
                  REV_A == 1 && REV_D == 2 && REV_E == 4 && REV_G == 8,
              "setOf() shifts by the revision");
inline uint8_t setOf(BoardRevision revision) {
  if (revision == BoardRevision::UNKNOWN) {
    return 0;
  }
  if (revision <= BoardRevision::REV_G) {
    return (uint8_t)(1u << ((uint8_t)revision - 1));
  }
  return JAPANESE;
}

// Whether what is set does not fit what was seen. Never for "not set", and
// never when the signs contradict each other: that is not the setting's
// fault.
inline bool contradicts(BoardRevision set, uint8_t boards) {
  return set != BoardRevision::UNKNOWN && boards != 0 && (setOf(set) & boards) == 0;
}

// Whether the hint is worth a line: it rules something out.
inline bool narrows(uint8_t boards) {
  return boards != ALL;
}

// Whether a revision is among the boards that fit, where that says
// something: not where every board fits (nothing was seen) or none does (the
// signs contradict each other, or HW Detection has not run). The Board Rev
// menu marks those rows "fits". A comparison of masks, no switch.
inline bool fits(BoardRevision revision, uint8_t boards) {
  return narrows(boards) && (setOf(revision) & boards) != 0;
}

// The set in words: "Rev G", "Rev A, D or E", "Rev G or Japanese". At most
// 27 characters.
const uint8_t TEXT_SIZE = 28;

const char BOARD_LETTERS[] PROGMEM = "ADEG";
const char JAPANESE_TEXT[] PROGMEM = "Japanese";
const char REV_TEXT[] PROGMEM = "Rev ";
const char OR_TEXT[] PROGMEM = " or ";
const char COMMA_TEXT[] PROGMEM = ", ";

inline void describe(uint8_t boards, char* out, uint8_t size) {
  TextBuilder text(out, size);
  uint8_t left = bitCount((uint8_t)(boards & 0x1F));

  bool first = true;
  bool revSaid = false;
  for (uint8_t bit = 0; bit < 5; bit++) {
    if (((boards >> bit) & 1) == 0) {
      continue;
    }
    left--;
    if (!first && left == 0) {
      text.addFlash(OR_TEXT);
    } else if (!first) {
      text.addFlash(COMMA_TEXT);
    }
    if (bit < 4) {
      if (!revSaid) {
        text.addFlash(REV_TEXT);
        revSaid = true;
      }
      text.add((char)pgm_read_byte(&BOARD_LETTERS[bit]));
    } else {
      text.addFlash(JAPANESE_TEXT);
    }
    first = false;
  }
}

}  // namespace RevisionHints

#endif  // REVISION_HINTS_H
