#ifndef PROBE_EVIDENCE_H
#define PROBE_EVIDENCE_H

// What the existing tests find, said as probes (Probes.h): the step from a
// test's own result to the evidence the diagnosis works on.
//
// A test says here only what it has judged. A line the bus check does not
// judge, a bit a RAM test left out, a ROM nobody knows: no probe is noted
// for them, neither passed nor failed.
//
// No Arduino dependency: test/test_probe_evidence.

#include <stdint.h>

#include "./BoardRevision.h"
#include "./ControlLine.h"
#include "./FlashData.h"
#include "./Probes.h"
#include "./test_types.h"

namespace ProbeEvidence {

// ---------------------------------------------------------------------------
// The bus check
// ---------------------------------------------------------------------------

// The bits of the lines in a mask of control lines (ControlLine.h).
const uint8_t BUS_CONTROL_LINES = ControlLines::BUS_CONTROL_COUNT;  // RAS* to OUT*
const uint8_t TEST_BIT = (uint8_t)ControlLine::TEST;
const uint8_t WAIT_BIT = (uint8_t)ControlLine::WAIT;

// What the bus check found, as it has it. A set bit is a line held there.
struct BusCheck {
  uint8_t dataHigh;
  uint8_t dataLow;
  uint16_t addressHigh;
  uint16_t addressLow;
  uint16_t controlHigh;  // by ControlLine
  uint16_t controlLow;
  bool intLow;        // INT* read low when let go
  bool intAckLow;     // INT_ACK* read low
  bool intAckJudged;  // false where nothing drives INT_ACK*: no main board
};

// TEST* before the harness drives it: the first thing the bus check asks,
// and when it is low the last.
inline void ofTestAtRest(bool low, Probes::Findings& findings) {
  findings.note(Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_LOW), !low);
}

// TEST* once a run that took the bus has let go of it (the bus check's
// release, outcomeOfReleasedLine()): the line at rest as this run saw it.
// LOW every time is the line held LOW, HIGH every time a line at rest; one
// that read both floats, and shows neither.
inline void ofTestReleased(TestOutcome release, Probes::Findings& findings) {
  if (release != TestOutcome::INCONCLUSIVE) {
    ofTestAtRest(release == TestOutcome::FAIL, findings);
  }
}

// The reset-button step: SYS_RES* low from the start is a line held low,
// whatever else the step says about the button.
inline void ofSysRes(bool low, Probes::Findings& findings) {
  findings.note(Probes::id(Probes::OTHER_LINE, Probes::SYS_RES_NOT_LOW), !low);
}

// The stuck-line tests, which ran with TEST* held.
//
// INT* low is noted as a failure only when the caller says it is one
// (intLowIsAFault): with an Expansion Interface on the bus the line is low
// most of the time, and that is the interface asking, not a fault.
inline void ofBusCheck(const BusCheck& found, bool intLowIsAFault, Probes::Findings& findings) {
  findings.noteBits(Probes::DATA_NOT_HIGH, 0, 0xFF, found.dataHigh);
  findings.noteBits(Probes::DATA_NOT_LOW, 0, 0xFF, found.dataLow);
  findings.noteBits(Probes::ADDRESS_NOT_HIGH, 0, 0xFF, (uint8_t)found.addressHigh);
  findings.noteBits(Probes::ADDRESS_NOT_HIGH, 8, 0xFF, (uint8_t)(found.addressHigh >> 8));
  findings.noteBits(Probes::ADDRESS_NOT_LOW, 0, 0xFF, (uint8_t)found.addressLow);
  findings.noteBits(Probes::ADDRESS_NOT_LOW, 8, 0xFF, (uint8_t)(found.addressLow >> 8));
  const uint8_t busControl = (uint8_t)((1 << BUS_CONTROL_LINES) - 1);
  findings.noteBits(Probes::CONTROL_NOT_HIGH, 0, busControl, (uint8_t)found.controlHigh);
  findings.noteBits(Probes::CONTROL_NOT_LOW, 0, busControl, (uint8_t)found.controlLow);

  findings.note(Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_HIGH),
                (found.controlHigh & (1U << TEST_BIT)) == 0);
  findings.note(Probes::id(Probes::OTHER_LINE, Probes::WAIT_NOT_LOW),
                (found.controlLow & (1U << WAIT_BIT)) == 0);
  if (found.intAckJudged) {
    findings.note(Probes::id(Probes::OTHER_LINE, Probes::INT_ACK_NOT_LOW), !found.intAckLow);
  }
  if (!found.intLow || intLowIsAFault) {
    findings.note(Probes::id(Probes::OTHER_LINE, Probes::INT_NOT_LOW), !found.intLow);
  }
}

// ---------------------------------------------------------------------------
// The RAM tests
// ---------------------------------------------------------------------------

// One bank of a RAM test: group is VIDEO_BIT (bank 0) or DRAM_BIT.
//
// A bit with errors has failed, whichever test found them. A bit without
// errors has passed only when the whole suite ran: one algorithm alone does
// not find everything the probe stands for - a checkerboard passes over an
// address line that is stuck - and a pass clears parts.
inline void ofRamBank(Probes::Group group, uint8_t bank, uint8_t testedBits, uint8_t wrongBits,
                      bool wholeSuite, Probes::Findings& findings) {
  findings.noteBits(group, (uint8_t)(bank * 8),
                    (uint8_t)(testedBits & (wholeSuite ? 0xFF : wrongBits)), wrongBits);
}

// ---------------------------------------------------------------------------
// The ROMs
// ---------------------------------------------------------------------------

// The sums of the three 4K areas of every ROM set the library knows
// (TRS-80-Model-I-Arduino-Library, src/ROMSignatures.h, at the commit
// platformio.ini pins). 0: the set has nothing there, and the area is not
// judged. The library's table means the same by a 0 for B, C or D - any
// checksum - so a 4K set is known by area A alone, and ROM Detection and the
// ledger agree.
const uint8_t ROM_AREAS = 3;
const uint16_t KNOWN_ROMS[][ROM_AREAS] PROGMEM = {
    {0xA74E, 0xDA67, 0x40BA},  // System-80 ROM 4 and 5
    {0xA94F, 0xDA67, 0x40BA},  // System-80 ROM 1 to 3
    {0xAB79, 0xDA56, 0x40BA},  // LNW-80 ROM 2
    {0xAB79, 0xDA45, 0x40BA},  // LNW-80 ROM 1
    {0xC437, 0xDA30, 0x40BA},  // HT-1080Z
    {0xA1CA, 0xDA45, 0x3DC0},  // Level II 1.3, TEC
    {0xB77B, 0xDA45, 0x3DF9},  // Level II 1.3, hard disk patch
    {0xB058, 0xDA45, 0x4006},  // Level II 1.3, lower-case patch
    {0xB078, 0xDA45, 0x4006},  // Level II 1.3
    {0xAD8C, 0xDA45, 0x40BA},  // Level II 1.2, delay patch
    {0xAE60, 0xDA45, 0x40BA},  // Level II 1.2
    {0xAE60, 0xDA45, 0x3E3E},  // Level II 1.1b
    {0xAE60, 0xDA45, 0x40E0},  // Level II 1.1a
    {0xAE5D, 0xDA84, 0x4002},  // Level II 1.0
    {0x5D0C, 0x99C2, 0x0000},  // Level I 1.2
    {0x5A51, 0x9F9A, 0x0000},  // Level I 1.1
    {0xF6CE, 0x0000, 0x0000},  // Level I 1.0
    {0xAE31, 0x0000, 0x0000},  // diagnostic ROM
};
const uint8_t KNOWN_ROM_COUNT = sizeof(KNOWN_ROMS) / sizeof(KNOWN_ROMS[0]);

inline uint16_t knownRomSum(uint8_t set, uint8_t area) {
  uint16_t sum;
  memcpy_P(&sum, &KNOWN_ROMS[set][area], sizeof(sum));
  return sum;
}

// How many areas of a known set the sums match.
inline uint8_t romMatches(uint8_t set, const uint16_t* sums) {
  uint8_t matches = 0;
  for (uint8_t area = 0; area < ROM_AREAS; area++) {
    const uint16_t known = knownRomSum(set, area);
    matches = (uint8_t)(matches + (known != 0 && known == sums[area] ? 1 : 0));
  }
  return matches;
}

// The three ROM areas, each against the known sets.
//
// The sets that fit best - the most areas matching - say what the others
// should read. An area passes when it matches in one of them and fails when
// it matches in none: with two areas of Level II 1.3 there, the third is a
// bad or missing ROM. When no area matches any set nothing is noted: these
// ROMs are not known, and "unknown" is not "faulty".
//
// One thing reads the same as a bad ROM and is not: a version the table
// lacks that shares its other areas with one it has.
inline void ofRom(const uint16_t* sums, Probes::Findings& findings) {
  uint8_t best = 0;
  for (uint8_t set = 0; set < KNOWN_ROM_COUNT; set++) {
    const uint8_t matches = romMatches(set, sums);
    best = matches > best ? matches : best;
  }
  if (best == 0) {
    return;
  }
  for (uint8_t area = 0; area < ROM_AREAS; area++) {
    bool judged = false;
    bool matched = false;
    for (uint8_t set = 0; set < KNOWN_ROM_COUNT; set++) {
      const uint16_t known = knownRomSum(set, area);
      if (known != 0 && romMatches(set, sums) == best) {
        judged = true;
        matched = matched || known == sums[area];
      }
    }
    if (judged) {
      findings.note(Probes::id(Probes::ROM_AREA, area), matched);
    }
  }
}

// ---------------------------------------------------------------------------
// What a table of parts can take on this board
// ---------------------------------------------------------------------------

// A probe taken out of a set. Here and not Probes::Set::remove(): Probes.h
// is a source of the fault tables (scripts/diagnosis/gen_dictionary.py).
inline void drop(Probes::Set& set, uint8_t probe) {
  set.bits[probe >> 3] = (uint8_t)(set.bits[probe >> 3] & ~(1 << (probe & 7)));
}

// A probe taken out of two sets: what ran and what failed of a test's
// findings, or what passed and what failed of the evidence kept. True when
// either had it.
inline bool forget(Probes::Set& first, Probes::Set& second, uint8_t probe) {
  const uint8_t mask = (uint8_t)(1 << (probe & 7));
  const bool had = ((first.bits[probe >> 3] | second.bits[probe >> 3]) & mask) != 0;
  drop(first, probe);
  drop(second, probe);
  return had;
}

inline void forget(Probes::Findings& findings, uint8_t probe) {
  forget(findings.ran, findings.failed, probe);
}

// The probes were made on the US boards, and some of their facts are not
// facts of every board. What a test found is handed to the ledger without
// them where they do not hold (keepForBoard), and what was kept under
// another setting goes when the board is set (forgetForBoard):
//  - Nothing answers at 3000-37DF (GAP_3000). On a Japanese board ROM
//    socket D is at 3000; the quick probes ask GAP_3400 there instead
//    (Probes::probeDecoding), and GAP_3000 is never kept.
//  - The data lines are not held high (DATA_NOT_HIGH), and the pull-ups
//    tell a driven line from one that is not (ROM_DRIVEN, GAP_3400). A
//    Japanese board holds D0-D7 high through a 4.7k pack (RP1): the bus
//    check finds all eight held high, and every line reads as driven, the
//    ROM's place and the gap alike. None of the three is kept there
//    (docs/constraints.md, section 20).
//  - Bit 6 of video RAM is made by a gate from bits 5 and 7, and the tables
//    are computed so. With the lower-case modification it is a chip that no
//    table has, and a bad one would put the gate under suspicion. (A
//    Japanese board stores the bit too, but has no table: its failures are
//    listed as they are.)
//
// first, second: the two sets, as forget() takes them. Returns how many
// probes either had.
inline uint8_t forgetForBoard(BoardRevision revision, bool hasLowerCaseMod, Probes::Set& first,
                              Probes::Set& second) {
  uint8_t dropped = 0;
  if (familyOf(revision) == BoardFamily::JAPANESE) {
    dropped = (uint8_t)(dropped + forget(first, second, Probes::id(Probes::GAP_3000)));
    dropped = (uint8_t)(dropped + forget(first, second, Probes::id(Probes::GAP_3400)));
    dropped = (uint8_t)(dropped + forget(first, second, Probes::id(Probes::ROM_DRIVEN)));
    for (uint8_t line = 0; line < 8; line++) {
      dropped = (uint8_t)(dropped + forget(first, second, Probes::id(Probes::DATA_NOT_HIGH, line)));
    }
  } else if (hasLowerCaseMod) {
    dropped = (uint8_t)(dropped + forget(first, second, Probes::id(Probes::VIDEO_BIT, 6)));
  }
  return dropped;
}

inline void keepForBoard(BoardRevision revision, bool hasLowerCaseMod, Probes::Findings& findings) {
  forgetForBoard(revision, hasLowerCaseMod, findings.ran, findings.failed);
}

// ---------------------------------------------------------------------------
// A machine that does not answer
// ---------------------------------------------------------------------------

// Whether everything every machine answers has failed: the ROM's place is
// not driven, no bit of video RAM or of the first bank of DRAM keeps
// anything, port FF does not answer. `orSince`: failed at least once,
// whatever passed after; otherwise each of them failed and never passed.
//
// Two signs are not kept on every board (keepForBoard): bit 6 of video RAM
// on a US board with the lower-case modification, the ROM's place on a
// Japanese one. Where one of the two never ran it is not asked for. The
// others are kept on every board, and the quick probes that ask them ask
// those two as well: on the evidence of a board set one way, one of the two
// that never ran is one this board does not keep.
inline bool everySignFailed(const Probes::Set& passed, const Probes::Set& failed, bool orSince) {
  uint8_t signs[18];
  signs[0] = Probes::id(Probes::ROM_DRIVEN);
  signs[1] = Probes::id(Probes::MODE_LATCH);
  for (uint8_t bit = 0; bit < 8; bit++) {
    signs[2 + bit] = Probes::id(Probes::VIDEO_BIT, bit);
    signs[10 + bit] = Probes::id(Probes::DRAM_BIT, bit);
  }
  for (uint8_t i = 0; i < sizeof(signs); i++) {
    const bool mayBeLeftOut = i == 0 || i == 2 + 6;
    if (mayBeLeftOut && !passed.has(signs[i]) && !failed.has(signs[i])) {
      continue;
    }
    if (!failed.has(signs[i]) || (!orSince && passed.has(signs[i]))) {
      return false;
    }
  }
  return true;
}

// Nothing answers, and nothing ever has: a machine that is off, or a cable
// that is not on it, far more often than a board on which all of that is
// broken - and whoever reads the list of suspects has to be told so first.
inline bool nothingAnswers(const Probes::Set& passed, const Probes::Set& failed) {
  return everySignFailed(passed, failed, false);
}

// Everything failed once and has answered since: the machine was off then,
// or the cable loose. What failed then is still evidence, and says little.
inline bool answeredSince(const Probes::Set& passed, const Probes::Set& failed) {
  return everySignFailed(passed, failed, true) && !nothingAnswers(passed, failed);
}

// ---------------------------------------------------------------------------
// One bad cell
// ---------------------------------------------------------------------------

// The bits of memory a probe asks, as one number: video RAM bit n is n,
// DRAM bit n of bank b is 8 + 8b + n. False for any other probe.
inline bool ramBitOf(uint8_t probe, uint8_t& bit) {
  uint8_t index = 0;
  const Probes::Group group = Probes::groupOf(probe, index);
  if (group == Probes::VIDEO_BIT) {
    bit = index;
    return true;
  }
  bit = (uint8_t)(8 + index);
  return group == Probes::DRAM_BIT && index < 24;
}

// A set of those 32 bits.
struct RamBits {
  uint8_t bits[4];

  void clear() {
    bits[0] = bits[1] = bits[2] = bits[3] = 0;
  }
  void add(uint8_t bit) {
    bits[bit >> 3] = (uint8_t)(bits[bit >> 3] | (1 << (bit & 7)));
  }
  bool has(uint8_t bit) const {
    return (bits[bit >> 3] & (1 << (bit & 7))) != 0;
  }
};

// What the RAM suites have found of each bit of memory, beside the evidence.
struct RamSuites {
  RamBits passed;
  RamBits failed;

  void clear() {
    passed.clear();
    failed.clear();
  }
};

// Before a test's findings are recorded (`bySuite`: a RAM suite's). HW
// Detection's quick probe asks fifteen cells of a bank, a suite every cell:
// a bit the quick probe passes and a suite fails has one bad cell, which is
// one finding - a failure, not a fault that comes and goes. So a suite's
// failure of a bit takes back a pass that only quick probes gave, and later
// quick probes of that bit are not noted. A pass and a failure that are
// both a suite's are kept: that bit does come and go. `passed`: the
// evidence's.
inline void supersedeQuickPasses(bool bySuite, Probes::Findings& findings, Probes::Set& passed,
                                 RamSuites& suites) {
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    uint8_t bit = 0;
    if (!findings.ran.has(probe) || !ramBitOf(probe, bit)) {
      continue;
    }
    const bool fails = findings.failed.has(probe);
    if (bySuite && fails) {
      if (!suites.passed.has(bit)) {
        drop(passed, probe);
      }
      suites.failed.add(bit);
    } else if (bySuite) {
      suites.passed.add(bit);
    } else if (!fails && suites.failed.has(bit)) {
      forget(findings, probe);
    }
  }
}

// ---------------------------------------------------------------------------
// The Expansion Interface
// ---------------------------------------------------------------------------

// Whether an Expansion Interface that was asked gave no sign of itself:
// the clock's bit neither clears nor comes, INT* never asks, and not one
// bit of its memory kept what was written. That is an interface that is
// not there, or has no power, far more often than one on which all of that
// is broken - and whoever reads a list of suspects has to be told so first.
//
// passed, failed: the probes so far, as Diagnosis::Evidence has them.
inline bool failedAndNeverPassed(const Probes::Set& passed, const Probes::Set& failed,
                                 Probes::EiProbe probe) {
  const uint8_t number = Probes::id(Probes::EI_CHECK, probe);
  return failed.has(number) && !passed.has(number);
}

inline bool interfaceSilent(const Probes::Set& passed, const Probes::Set& failed) {
  if (!failedAndNeverPassed(passed, failed, Probes::EI_TIMER_CLEARS) ||
      !failedAndNeverPassed(passed, failed, Probes::EI_TIMER_SETS) ||
      !failedAndNeverPassed(passed, failed, Probes::EI_INT_FOLLOWS) ||
      !failedAndNeverPassed(passed, failed, Probes::EI_TIMER_RATE)) {
    return false;
  }
  // Its two banks follow the main board's one.
  for (uint8_t bit = 8; bit < Probes::DRAM_BANKS * 8; bit++) {
    if (passed.has(Probes::id(Probes::DRAM_BIT, bit))) {
      return false;
    }
  }
  return true;
}

}  // namespace ProbeEvidence

#endif  // PROBE_EVIDENCE_H
