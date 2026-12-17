#ifndef STORED_RESULTS_H
#define STORED_RESULTS_H

// What the tests found, as the EEPROM keeps it beside the settings
// (SettingsStore.h, its results block): written as each test's verdict
// lands, so that a reset of the harness - its button, a terminal that opens
// the serial port, a crash - costs nothing that was found. After one,
// Diagnosis offers them before anything else: RIGHT keeps them, LEFT forgets
// them (DiagnosisConsole.h).
//
// They are kept as Globals keeps them, in one piece (Results): the
// evidence the ledger judges, the results beside the menu rows, a swap
// being judged, and what HW Detection and Bus Check found of the board. Not
// what is on the cable: Target is asked at every start and never stored. Nor
// the lines the last Bus Check found held, which gate the screens that drive
// them: the start's Bus Check says what holds now.
//
// No Arduino dependency: test/test_stored_results runs it.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "./BoardRevision.h"
#include "./BridgedLines.h"
#include "./Diagnosis.h"
#include "./ProbeEvidence.h"
#include "./SettingsStore.h"
#include "./SwapCheck.h"
#include "./Target.h"
#include "./test_types.h"

// The operator's answer on Video > Test Screens: none given since the
// evidence was last forgotten, Looks right, or Looks wrong.
enum class Picture : uint8_t { NOT_JUDGED, RIGHT, WRONG };

namespace StoredResults {

// In three runs restore() takes as runs of bytes: what is added up, what the
// session keeps where it has one, and the two records taken whole.
struct Results {
  // Added up: a bit, or a flag, set in either is set.
  Diagnosis::Evidence evidence;
  ProbeEvidence::RamSuites ramSuites;  // what the RAM suites found of each bit
  uint16_t areasRecorded;              // the tests that have recorded evidence, a bit each
  uint16_t areasFailed;                // and the ones that have recorded a failure
  // The session's where it is not 0, none: its own results, its answer on
  // Test Screens, what its own HW Detection saw.
  uint8_t lastOutcome[TEST_AREA_COUNT];  // keptOf(), test_types.h; KEPT_NONE is 0
  Picture picture;
  uint8_t fittingBoards;        // RevisionHints.h; 0 until HW Detection has run
  uint16_t detectedDRAMSizeKB;  // 0: none, or not run; never above 48, so byte by byte too
  // Whole, where the session has none: the pairs its Bus Check found, a
  // swap it is judging.
  BridgedLines::Record bridged;
  SwapCheck::Swap swap;
};
// The runs, as restore() reads them: no byte between them on either
// processor.
const uint8_t ADDED_UP = offsetof(Results, lastOutcome);
static_assert(offsetof(Results, areasFailed) + sizeof(uint16_t) == ADDED_UP &&
                  offsetof(Results, detectedDRAMSizeKB) + sizeof(uint16_t) ==
                      offsetof(Results, bridged) &&
                  (uint8_t)Picture::NOT_JUDGED == 0 && KEPT_NONE == 0,
              "restore()'s runs of bytes");
#ifdef __AVR__
// A change to what is kept changes the layout of the block: VERSION goes up
// with it, and a block of the old one is not read as one of the new.
static_assert(sizeof(Results) == 132, "what is stored changed: raise VERSION");
#endif

const uint8_t VERSION = 1;

// The block: SettingsStore's header, the board the results were found on,
// the results, the crc8.
const uint8_t AT_BOARD = SettingsStore::RESULTS_HEADER;
const uint8_t AT_RESULTS = AT_BOARD + 1;
const uint16_t SIZE = AT_RESULTS + sizeof(Results) + 1;
static_assert(SIZE <= 255, "a block is counted in a byte, and merge() a Results");
static_assert(SettingsStore::RESULTS_AT + SIZE <= SettingsStore::EEPROM_SIZE, "in the EEPROM");
typedef uint8_t Block[SIZE];

// The boards the evidence is about, as far as its meaning goes: the
// revision set; whether the target has an Expansion Interface, and whether
// it has no Model I - a swap names its parts by their numbers in the table of
// these boards (LedgerTables.h); and the lower-case modification - a probe
// means something else without the eighth chip (ProbeEvidence::
// forgetForBoard). Compared, never applied: Target is not stored.
const uint8_t WITH_INTERFACE = 0x10;
const uint8_t INTERFACE_ALONE = 0x20;
const uint8_t LOWER_CASE = 0x80;
inline uint8_t boardOf(BoardRevision revision, Target::Kind target, bool lowerCase) {
  return (uint8_t)((uint8_t)revision |
                   (Target::hasExpansionInterface(target) ? WITH_INTERFACE : 0x00) |
                   (target == Target::Kind::EI_ALONE ? INTERFACE_ALONE : 0x00) |
                   (lowerCase ? LOWER_CASE : 0x00));
}
static_assert(BOARD_REVISION_COUNT <= WITH_INTERFACE, "the revision has the low four bits");

inline void encode(const Results& results, uint8_t board, uint32_t hash, Block& block) {
  block[AT_BOARD] = board;
  memcpy(block + AT_RESULTS, &results, sizeof(results));
  SettingsStore::sealResults(block, VERSION, hash, SIZE);
}

// `results` and `board` are set only where the block is VALID: one this
// firmware wrote, for the tables of `hash`.
inline SettingsStore::Status decode(const Block& block, uint32_t hash, Results& results,
                                    uint8_t& board) {
  const SettingsStore::Status status = SettingsStore::checkResults(block, VERSION, hash, SIZE);
  if (status == SettingsStore::Status::VALID) {
    board = block[AT_BOARD];
    memcpy(&results, block + AT_RESULTS, sizeof(results));
  }
  return status;
}

// What was stored, added to what the session has found since the start, as
// if the session had found it too: a probe passed or failed in either has,
// and so has a test that recorded; a result, an answer on Test Screens, what
// HW Detection or Bus Check found and a swap stay the session's where it has
// one, and are the stored ones where it has none. Written to `into` where it
// is not null - the session itself, or a copy - and true where any byte of
// it changes. Not inlined: Diagnosis asks, and then keeps.
__attribute__((noinline)) inline bool merge(const Results& session, const Results& stored,
                                            Results* into) {
  const uint8_t* own = (const uint8_t*)&session;
  const uint8_t* from = (const uint8_t*)&stored;
  // Asked before a byte is written: `into` may be the session.
  const bool bridged = session.bridged.count == BridgedLines::NOT_RUN;
  const bool swap = !session.swap.pending;
  bool changes = false;
  for (uint8_t i = 0; i < sizeof(Results); i++) {
    uint8_t byte = own[i];
    if (i < ADDED_UP) {
      byte = (uint8_t)(byte | from[i]);
    } else if (i < offsetof(Results, bridged)) {
      byte = byte != 0 ? byte : from[i];
    } else if (i < offsetof(Results, swap) ? bridged : swap) {
      byte = from[i];
    }
    if (byte != own[i]) {
      changes = true;
      if (into != nullptr) {
        ((uint8_t*)into)[i] = byte;
      }
    }
  }
  return changes;
}

// RIGHT on the offer: the stored results added to the session's.
inline void restore(Results& session, const Results& stored) {
  merge(session, stored, &session);
}

// Whether the stored results are worth offering to a session on `board`
// (boardOf()): found on the boards it is set to, and holding something the
// session has not found - restore() would change it.
inline bool offers(const Results& session, const Results& stored, uint8_t storedBoard,
                   uint8_t board) {
  return storedBoard == board && merge(session, stored, nullptr);
}

}  // namespace StoredResults

#endif  // STORED_RESULTS_H
