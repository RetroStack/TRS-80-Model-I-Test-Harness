#ifndef BOARD_REVISION_H
#define BOARD_REVISION_H

// The main board the harness is plugged into, and what follows from it.
//
// No Arduino dependency: the host tests in test/test_board_revision run this
// as it is.

#include <stdint.h>

// The operator chooses the board (Board Rev in the main menu): the
// connector does not name it. What it shows narrows it down - pin 39, what
// the board holds under TEST*, bit 6 of video RAM - and HW Detection says
// which revisions fit (RevisionHints.h); it sets nothing.
//
// REV_A to REV_G are the US boards. The REV_TEC entries are the boards of the
// Japanese Model I, which carry the name TEC; the number is that series'
// revision counter.
//
// The numeric values are also the positions in the Board Rev menu.
enum class BoardRevision : uint8_t {
  UNKNOWN = 0,

  REV_A = 1,
  REV_D = 2,
  REV_E = 3,
  REV_G = 4,
  REV_TEC_10 = 5,
  REV_TEC_20 = 6,
  REV_TEC_30 = 7,
  REV_TEC_40 = 8,
  REV_TEC_50 = 9,
};
const uint8_t BOARD_REVISION_COUNT = 10;
static_assert((uint8_t)BoardRevision::REV_TEC_50 + 1 == BOARD_REVISION_COUNT,
              "a count of every revision");

// The two families of main board. Their IC designators are unrelated - Z48
// is a video RAM chip on a US board and the Z80 on a Japanese one - so a
// fault report names a chip only together with the family.
//
// The schematics the harness's tables are from: Rev A, D, E and G for the US
// boards, which agree on every designator the harness uses; TEC 20 and 50
// for the Japanese ones, which are electrically the same board. Nothing is
// known here about TEC 10, 30 and 40: they get the Japanese tables.
enum class BoardFamily : uint8_t { US, JAPANESE };

// A revision that is not set is taken for a US board. (A comparison, no
// switch: a switch that maps values becomes a table in RAM on the Mega.) Not
// inlined: one copy for its many callers.
__attribute__((noinline)) inline BoardFamily familyOf(BoardRevision revision) {
  return revision >= BoardRevision::REV_TEC_10 && revision <= BoardRevision::REV_TEC_50
             ? BoardFamily::JAPANESE
             : BoardFamily::US;
}

// Whether bit 6 of a video RAM byte is memory on this machine.
//
// A US board has seven video RAM chips and makes bit 6 from bits 5 and 7 on
// a read; only the lower-case modification adds the eighth chip. A Japanese
// board has two four-bit chips and stores all eight bits, with or without
// anything the operator has set.
inline bool storesVideoBit6(BoardRevision revision, bool hasLowerCaseMod) {
  return familyOf(revision) == BoardFamily::JAPANESE || hasLowerCaseMod;
}

#endif  // BOARD_REVISION_H
