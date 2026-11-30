#ifndef RAM_IC_NAMES_H
#define RAM_IC_NAMES_H

// The chip that holds each data bit of each bank of RAM, per family of main
// board (BoardRevision.h): what the RAM suites and EI Check name for a wrong
// bit. In flash; FlashData.h stands in for it on the host, where
// test_boardsim_faults and test_boardsim_ei take each chip named here out of
// the board models and check that its bit is the one that goes wrong.
// DRAMTestSuiteConsole.cpp and VRAMTestSuiteConsole.cpp hand the tables out.
// No Arduino dependency.

#include <stdint.h>

#include "./BoardRevision.h"
#include "./FlashData.h"
#include "./RamTests.h"

// The chips of one bank of memory: the board they are on and the IC that holds
// each data bit, bit 0 first. Tables of these are stored in flash (PROGMEM) and
// read from there; the array sizes make the compiler reject a ninth name or a
// name longer than three characters.
struct RamBankInfo {
  char board[16];
  char ics[8][4];
};

namespace RamIcNames {

// The IC that holds each data bit, bit 0 first, for each 16 KB bank from
// 0x4000. The first bank is on the main board. The second and third are in
// the Expansion Interface (designators of the Rev D board), so the same bit
// is a different chip there.
//
// A table per family of main board (BoardRevision.h). The US boards - Rev A,
// D, E and G - agree. A Japanese board has its eight 4116s at Z22 down to
// Z15, bit 0 first (netlists of the TEC 20 and 50 boards). Nothing is known
// here about an Expansion Interface of its own for the Japanese machine: its
// banks carry the names of the US one.
const RamBankInfo DRAM_US[] PROGMEM = {
    {"Main board", {"Z17", "Z16", "Z18", "Z19", "Z15", "Z20", "Z14", "Z13"}},
    {"Exp. Interface", {"Z16", "Z15", "Z14", "Z13", "Z12", "Z11", "Z10", "Z9"}},
    {"Exp. Interface", {"Z8", "Z7", "Z6", "Z5", "Z4", "Z3", "Z2", "Z1"}},
};
const RamBankInfo DRAM_JAPANESE[] PROGMEM = {
    {"Main board", {"Z22", "Z21", "Z20", "Z19", "Z18", "Z17", "Z16", "Z15"}},
    {"Exp. Interface", {"Z16", "Z15", "Z14", "Z13", "Z12", "Z11", "Z10", "Z9"}},
    {"Exp. Interface", {"Z8", "Z7", "Z6", "Z5", "Z4", "Z3", "Z2", "Z1"}},
};
// With Target "Model I", without an interface, memory above 16K is not the
// interface's: there are main boards with 48K on them (TargetMemory.h), and
// their chips are not in these tables. Bits, then, and no names.
const RamBankInfo DRAM_US_ALONE[] PROGMEM = {
    {"Main board", {"Z17", "Z16", "Z18", "Z19", "Z15", "Z20", "Z14", "Z13"}},
    {"Above 16K", {"-", "-", "-", "-", "-", "-", "-", "-"}},
    {"Above 16K", {"-", "-", "-", "-", "-", "-", "-", "-"}},
};
const RamBankInfo DRAM_JAPANESE_ALONE[] PROGMEM = {
    {"Main board", {"Z22", "Z21", "Z20", "Z19", "Z18", "Z17", "Z16", "Z15"}},
    {"Above 16K", {"-", "-", "-", "-", "-", "-", "-", "-"}},
    {"Above 16K", {"-", "-", "-", "-", "-", "-", "-", "-"}},
};
const uint8_t DRAM_BANK_COUNT = sizeof(DRAM_US) / sizeof(DRAM_US[0]);
static_assert(DRAM_BANK_COUNT == RamTests::MAX_BANKS, "one entry per 16 KB bank of DRAM");
static_assert(sizeof(DRAM_JAPANESE) == sizeof(DRAM_US) &&
                  sizeof(DRAM_US_ALONE) == sizeof(DRAM_US) &&
                  sizeof(DRAM_JAPANESE_ALONE) == sizeof(DRAM_US),
              "the same banks in every table");

// The DRAM table of a family. upperNamed: whether memory above 16K is the
// interface's - not where Target says there is none.
inline const RamBankInfo* dram(BoardFamily family, bool upperNamed) {
  const bool japanese = family == BoardFamily::JAPANESE;
  if (!upperNamed) {
    return japanese ? DRAM_JAPANESE_ALONE : DRAM_US_ALONE;
  }
  return japanese ? DRAM_JAPANESE : DRAM_US;
}

// The IC that holds each video RAM bit, bit 0 first, per family of main
// board (BoardRevision.h).
//
// A US board has a 1K x 1 chip for each bit it stores. Bit 6 has one only
// with the lower-case modification (LC), which has no designator.
const RamBankInfo VRAM_US[] PROGMEM = {
    {"Main board", {"Z48", "Z47", "Z46", "Z45", "Z61", "Z62", "LC", "Z63"}},
};

// A Japanese board has two 1K x 4 chips: Z10 holds bits 0 to 3 and Z9 bits 4
// to 7 (netlists of the TEC 20 and 50 boards). Z45 to Z48 and Z61 to Z63
// are logic and the CPU there.
const RamBankInfo VRAM_JAPANESE[] PROGMEM = {
    {"Main board", {"Z10", "Z10", "Z10", "Z10", "Z9", "Z9", "Z9", "Z9"}},
};

// The video RAM table of a family.
inline const RamBankInfo* vram(BoardFamily family) {
  return family == BoardFamily::JAPANESE ? VRAM_JAPANESE : VRAM_US;
}

}  // namespace RamIcNames

#endif  // RAM_IC_NAMES_H
