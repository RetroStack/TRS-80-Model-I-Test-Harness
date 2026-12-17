#ifndef SWAP_CHECK_H
#define SWAP_CHECK_H

// Swap and confirm: what the parts ledger does when the tests have named
// their suspects and no test is left that would tell them apart.
//
// A fault dictionary knows which part a fault is in, not whether the fault
// is the chip's or its socket's, and often not which of three parts on one
// line. A repair goes on by swapping: the suspect changes places with a
// part of the same type that is known good, and the tests run again. Then
//
//   the fault has gone with the chip     the chip is faulty
//   the same fails as before             the chip is good: its socket, its
//                                        solder, a trace - or another suspect
//   nothing fails                        a bad contact, or a fault of the
//                                        chip that its new place does not use
//   something else fails                 something else changed with the swap
//
// The rules here are what makes that sound without knowing which pin of
// the part is at fault:
//
//  - The partner was tested good where it sat: every fault the probes see
//    at its place was ruled out. Suspicion there after the swap came with
//    the chip.
//  - What was found before the swap is forgotten - it was found about
//    another arrangement - and every test that had run is run again, so that
//    "not asked" never passes for "cleared". A test that had found a failure
//    has to record again itself: a quick probe that asks the same bit as a
//    RAM suite does not stand in for the suite.
//  - One fault at a time is assumed, and that the partner's chip is good in
//    every channel - its old place may use fewer of them than the new one.
//
// No Arduino dependency: test/test_swap_check runs the rules, and the whole
// of it on the board model.

#include <stdint.h>
#include <string.h>

#include "./Diagnosis.h"
#include "./PartRef.h"
#include "./ProbeEvidence.h"
#include "./test_types.h"

namespace SwapCheck {

const uint8_t NO_PART = 0xFF;
const uint8_t NO_AREA = 0xFF;
// As many as the ledger names suspects (LedgerRead.h asserts it): each of
// them can have its chip shown good in turn.
const uint8_t CLEARED_MAX = 12;
const uint8_t VALUE_SIZE = 20;  // as the ledger reads a part's value

// ---------------------------------------------------------------------------
// Which parts change places
// ---------------------------------------------------------------------------

// A part that can change places with another of its value: an IC, of a
// type, that is not programmed. The two blocks of straps have a Z number
// and no value. The ROMs and the character generator are of one type each
// and hold different contents.
inline bool swappable(const FaultDictionary::Part& part, const char* value) {
  if (part.ref[0] != 'Z' || value[0] == '\0') {
    return false;
  }
  return strncmp(value, "23", 2) != 0 && strcmp(value, "MCM6670") != 0;
}

// The number in a reference: 19 of "Z19" (PartRef.h). Out of line: inlined
// at its two calls it took more flash than it saves.
__attribute__((noinline)) inline uint16_t numberOf(const char* ref) {
  char letters[PartRef::LETTERS_SIZE];
  uint16_t number = 0;
  PartRef::split(ref, letters, number);
  return number;
}

// The part a suspect changes places with: of the same value, on the same
// board, tested good, and the nearest in number - of two as near, the lower.
// NO_PART when the suspect is not one to swap, or nothing of its value is
// tested good. `states` holds a Diagnosis::PartState for every part.
inline uint8_t partnerOf(const FaultDictionary::Dictionary& dictionary, const uint8_t* states,
                         uint8_t suspect) {
  FaultDictionary::Part part;
  FaultDictionary::partAt(dictionary, suspect, part);
  char value[VALUE_SIZE];
  FaultDictionary::valueOf(dictionary, part, value, sizeof(value));
  if (!swappable(part, value)) {
    return NO_PART;
  }
  const uint16_t number = numberOf(part.ref);
  uint8_t best = NO_PART;
  uint16_t bestNumber = 0;
  uint16_t bestDistance = 0xFFFF;
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    if (i == suspect || states[i] != (uint8_t)Diagnosis::PartState::TESTED_GOOD) {
      continue;
    }
    FaultDictionary::Part other;
    FaultDictionary::partAt(dictionary, i, other);
    if (other.board != part.board || other.value != part.value || other.ref[0] != 'Z') {
      continue;
    }
    const uint16_t otherNumber = numberOf(other.ref);
    const uint16_t distance =
        (uint16_t)(otherNumber > number ? otherNumber - number : number - otherNumber);
    if (distance < bestDistance || (distance == bestDistance && otherNumber < bestNumber)) {
      best = i;
      bestNumber = otherNumber;
      bestDistance = distance;
    }
  }
  return best;
}

// ---------------------------------------------------------------------------
// A swap that has been made
// ---------------------------------------------------------------------------

// An area's bit in the masks of the tests that have recorded: the ledger's
// areas only (test_types.h).
inline uint16_t bitOf(TestArea area) {
  return (uint16_t)(1u << (uint8_t)area);
}

struct Swap {
  bool pending;                  // two parts have changed places, and it is being judged
  uint8_t from;                  // the suspect's socket
  uint8_t with;                  // the socket of the part it changed places with
  Probes::Set ranBefore;         // the probes that had run
  Probes::Set failedBefore;      // and the ones that had failed
  uint16_t areasFailedBefore;    // the tests that had recorded a failure, a bit each
  uint8_t cleared[CLEARED_MAX];  // sockets whose chip an earlier swap has shown good
  uint8_t clearedCount;

  void clear() {
    pending = false;
    from = NO_PART;
    with = NO_PART;
    ranBefore.clear();
    failedBefore.clear();
    areasFailedBefore = 0;
    clearedCount = 0;
  }

  // Not inlined: two callers.
  __attribute__((noinline)) bool isCleared(uint8_t part) const {
    for (uint8_t i = 0; i < clearedCount; i++) {
      if (cleared[i] == part) {
        return true;
      }
    }
    return false;
  }

  // Two parts change places. `stayed`: the swap before this one ended with
  // the same failures - its chip is good, and its socket is not offered
  // again.
  void begin(uint8_t newFrom, uint8_t newWith, const Diagnosis::Evidence& evidence,
             uint16_t areasFailed, bool stayed) {
    if (pending && stayed && !isCleared(from) && clearedCount < CLEARED_MAX) {
      cleared[clearedCount++] = from;
    }
    pending = true;
    from = newFrom;
    with = newWith;
    failedBefore = evidence.failed;
    ranBefore = evidence.passed;
    ranBefore.addAll(evidence.failed);
    areasFailedBefore = areasFailed;
  }
};

// A test the ledger asks for, as the TestArea its result is kept under.
// (Written as comparisons: a switch that only maps values becomes a table,
// and on the Mega a table of the compiler's is kept in RAM.)
inline TestArea areaOfTest(Diagnosis::Test test) {
  if (test == Diagnosis::Test::BUS_CHECK) {
    return TestArea::BUS_CHECK;
  }
  if (test == Diagnosis::Test::ROM_DETECTION) {
    return TestArea::ROM;
  }
  if (test == Diagnosis::Test::KEYBOARD) {
    return TestArea::KEYBOARD;
  }
  if (test == Diagnosis::Test::EI_WRITES) {
    return TestArea::EI_WRITES;
  }
  return test == Diagnosis::Test::EI_CHECK ? TestArea::EI_CHECK : TestArea::DETECTION;
}

// The test that asks a probe. The RAM suites ask the bits of memory as
// well; the quick tests named here ask them sooner.
inline TestArea areaOf(uint8_t probe) {
  uint8_t index = 0;
  const Probes::Group group = Probes::groupOf(probe, index);
  return areaOfTest(Diagnosis::testOf(group, index));
}

// The test to run again before the swap can be judged, as a TestArea, or
// NO_AREA when all have been. The quick ones come first.
//
// A test is owed when it had recorded a failure and has not recorded since;
// or when a probe that had run has not run since and the test that asks it
// has not recorded since. (A probe that a test does not note every time -
// INT* while an interface is asking - is not waited for once its test has
// run.) `since`: the evidence since the swap. `areasSince`: the tests that
// have recorded since, a bit each.
inline uint8_t runAgain(const Swap& swap, const Diagnosis::Evidence& since, uint16_t areasSince) {
  uint16_t owed = (uint16_t)(swap.areasFailedBefore & ~areasSince);
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    if (swap.ranBefore.has(probe) && !since.ran(probe)) {
      owed = (uint16_t)(owed | (bitOf(areaOf(probe)) & ~areasSince));
    }
  }
  // The ledger's tests, the quick ones first and the two the operator takes
  // part in last: the cassette suite records nothing to wait for.
  static const uint8_t order[LEDGER_AREA_COUNT] PROGMEM = {
      (uint8_t)TestArea::BUS_CHECK, (uint8_t)TestArea::DETECTION, (uint8_t)TestArea::ROM,
      (uint8_t)TestArea::EI_CHECK,  (uint8_t)TestArea::DRAM,      (uint8_t)TestArea::VRAM,
      (uint8_t)TestArea::EI_RAM,    (uint8_t)TestArea::KEYBOARD,  (uint8_t)TestArea::EI_WRITES};
  static_assert(sizeof(order) == LEDGER_AREA_COUNT, "every one of the ledger's areas");
  for (uint8_t i = 0; i < LEDGER_AREA_COUNT; i++) {
    const uint8_t area = pgm_read_byte(&order[i]);
    if (owed & (1u << area)) {
      return area;
    }
  }
  return NO_AREA;
}

enum class Outcome : uint8_t {
  WAITING,   // not every test has been run again
  FOLLOWED,  // the fault went with the chip
  STAYED,    // the same fails with another chip in the socket
  GONE,      // nothing fails any more
  UNCLEAR    // something else fails, and the partner's socket does not explain it
};

// ROM Detection after a swap: ROMs the table knew before it and that read
// as no set it knows now. For ROMs it does not know nothing is noted
// (ProbeEvidence::ofRom) - unknown is not faulty - but these it knew: the
// areas that had been judged fail, and the swap is judged by them. Nothing
// is added while no swap is pending, or when any area was noted.
inline void noteRomAreasLost(const Swap& swap, Probes::Findings& findings) {
  const uint8_t areas = ProbeEvidence::ROM_AREAS;
  if (!swap.pending) {
    return;
  }
  for (uint8_t area = 0; area < areas; area++) {
    if (findings.ran.has(Probes::id(Probes::ROM_AREA, area))) {
      return;
    }
  }
  for (uint8_t area = 0; area < areas; area++) {
    const uint8_t probe = Probes::id(Probes::ROM_AREA, area);
    if (swap.ranBefore.has(probe)) {
      findings.note(probe, false);
    }
  }
}

// What the swap has shown. `partnerSuspect`: the socket the suspect's chip
// went into is a suspect by the evidence since.
inline Outcome outcomeOf(const Swap& swap, const Diagnosis::Evidence& since, uint16_t areasSince,
                         bool partnerSuspect) {
  if (runAgain(swap, since, areasSince) != NO_AREA) {
    return Outcome::WAITING;
  }
  // A probe that has failed since counts as failing, whether or not it has
  // passed as well: the quick probe of hardware detection passes a bit that
  // a RAM suite then fails for one bad cell, and that is one finding.
  bool anyFails = false;
  bool same = true;    // what was asked again came out as before
  bool mended = true;  // what had failed has passed
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    const bool failedBefore = swap.failedBefore.has(probe);
    const bool fails = since.failed.has(probe);
    anyFails = anyFails || fails;
    same = same && (!since.ran(probe) || fails == failedBefore);
    mended = mended && (!failedBefore || since.passed.has(probe));
  }
  if (!anyFails) {
    // A failure that was not asked again is not one that has gone.
    return mended ? Outcome::GONE : Outcome::UNCLEAR;
  }
  if (same) {
    return Outcome::STAYED;
  }
  return partnerSuspect ? Outcome::FOLLOWED : Outcome::UNCLEAR;
}

// After a swap the fault went with (FOLLOWED): whether a suspect that did
// not move is cleared by it. Every failure it explains (`explained`,
// Diagnosis::explainedBy()) passed before the swap, where the part was then
// as now and its fault would have failed it as well: those failures moved
// with the chip. Never the socket the chip went into, nor a part that
// explains nothing. The table still has it a suspect: this is the ledger's
// reading of the swap, not a verdict of Diagnosis.h.
inline bool clearedBy(const Swap& swap, uint8_t part, const Probes::Set& explained) {
  uint8_t any = 0;
  for (uint8_t i = 0; i < Probes::Set::BYTES; i++) {
    const uint8_t passedBefore = (uint8_t)(swap.ranBefore.bits[i] & ~swap.failedBefore.bits[i]);
    if ((explained.bits[i] & ~passedBefore) != 0) {
      return false;
    }
    any = (uint8_t)(any | explained.bits[i]);
  }
  return any != 0 && part != swap.with;
}

// ---------------------------------------------------------------------------
// When a swap is offered
// ---------------------------------------------------------------------------

// Whether a swap is offered at all. Pulling chips comes after everything
// that needs no screwdriver: the ledger asks for no test, for one that has
// been run and did not decide, or for one of the operator's - pressing
// every key, or agreeing to writes, asks as much of the operator as a swap
// does, and the two are offered side by side. And not while a swap is
// being judged, or has ended in anything but "the same fails" - then the
// next suspect is due.
inline bool mayOffer(const Swap& swap, Outcome outcome, Diagnosis::Test next, bool nextHasRun) {
  if (swap.pending && outcome != Outcome::STAYED) {
    return false;
  }
  return next == Diagnosis::Test::NONE || (uint8_t)next >= Diagnosis::FIRST_OPERATOR_TEST ||
         nextHasRun;
}

// The part a suspect is offered to change places with, or NO_PART: none for
// a socket whose chip a swap has shown good.
inline uint8_t offerFor(const FaultDictionary::Dictionary& dictionary, const uint8_t* states,
                        const Swap& swap, uint8_t suspect) {
  if (swap.isCleared(suspect) || (swap.pending && suspect == swap.from)) {
    return NO_PART;
  }
  return partnerOf(dictionary, states, suspect);
}

}  // namespace SwapCheck

#endif  // SWAP_CHECK_H
