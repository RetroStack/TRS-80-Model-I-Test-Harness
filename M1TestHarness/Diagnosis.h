#ifndef DIAGNOSIS_H
#define DIAGNOSIS_H

// Diagnosis by elimination: from the probes that passed and the probes that
// failed to the parts that are cleared and the parts that are suspected.
//
// The rules, all of them:
//
//  - A probe that passed clears a part of the faults that would have failed
//    it, and of no other. Which faults those are is in the fault dictionary
//    (FaultDictionary.h), computed on a model of the board. Nothing is
//    cleared because it is "on the path".
//  - A probe that failed makes candidates of the faults that fail it, less
//    the ones a pass has cleared. Each failure keeps its own: nothing here
//    assumes that an old board has only one fault. Of the candidates, the
//    ones needed to explain everything that failed are the suspects (see
//    judge()); the others stand in their shadow.
//  - A probe that has both passed and failed clears nothing. Something
//    comes and goes, and the pass says only that it was gone.
//  - A fault no probe fails for is neither cleared nor suspected by any of
//    this. For its part there may be other evidence - the machine ran its
//    ROM, the picture looked right - which is kept apart and never counted
//    as tested.
//
// A cleared fault is cleared at the harness's speed, which is far below the
// Z80's, and of being stuck, open or missing - what the model can hold. A
// part that is too slow, or that fails when warm, passes all of it.
//
// No Arduino dependency: test/test_diagnosis runs every rule.

#include <stdint.h>
#include <string.h>

#include "./FaultDictionary.h"
#include "./Probes.h"

namespace Diagnosis {

// What has been found out so far.
struct Evidence {
  Probes::Set passed;  // passed at least once
  Probes::Set failed;  // failed at least once
  bool machineRan;     // the machine was seen running its ROM
  bool pictureGood;    // somebody looked at a test screen and found it right

  void clear() {
    passed.clear();
    failed.clear();
    machineRan = false;
    pictureGood = false;
  }
  void note(uint8_t probe, bool pass) {
    (pass ? passed : failed).add(probe);
  }
  void record(const Probes::Findings& findings) {
    for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
      if (findings.ran.has(probe)) {
        note(probe, !findings.failed.has(probe));
      }
    }
  }
  bool ran(uint8_t probe) const {
    return passed.has(probe) || failed.has(probe);
  }
  // comesAndGoes() and clears(): host tests only. The firmware asks the
  // same with masks of whole sets (judge() below, Ledger.cpp).
  bool comesAndGoes(uint8_t probe) const {
    return passed.has(probe) && failed.has(probe);
  }
  // Whether the probe counts as a pass: it passed, and never failed.
  bool clears(uint8_t probe) const {
    return passed.has(probe) && !failed.has(probe);
  }
  bool empty() const {
    return passed.empty() && failed.empty() && !machineRan && !pictureGood;
  }
};

// Whether what failed is everything that could: the ROM's place is not
// driven, no bit of video RAM or of the first bank of DRAM keeps anything,
// port FF does not answer. That is a machine that is off or a cable that is
// not on it far more often than a board on which all of that is broken, and
// whoever reads the list of suspects has to be told so first.
inline bool nothingAnswers(const Evidence& evidence) {
  if (!evidence.failed.has(Probes::id(Probes::ROM_DRIVEN)) ||
      !evidence.failed.has(Probes::id(Probes::MODE_LATCH))) {
    return false;
  }
  for (uint8_t bit = 0; bit < 8; bit++) {
    if (!evidence.failed.has(Probes::id(Probes::VIDEO_BIT, bit)) ||
        !evidence.failed.has(Probes::id(Probes::DRAM_BIT, bit))) {
      return false;
    }
  }
  return true;
}

// ---------------------------------------------------------------------------
// The classes of faults, judged
// ---------------------------------------------------------------------------

enum class Verdict : uint8_t {
  OPEN,     // no probe it fails has been run
  CLEARED,  // a probe it fails has passed
  SUSPECT,  // it is needed to explain what failed
  SHADOWED  // it would explain some of what failed, all of which a suspect
            // explains already: it can be neither cleared nor confirmed
            // while that suspect stands
};

// The most classes a dictionary may have: Verdicts holds two bits for
// each. The static_assert in Ledger.cpp guards the firmware's dictionaries;
// judge() does not cut a larger one short, it would only judge it wrong.
const uint16_t MAX_CLASSES = 512;

// A verdict for every class of a dictionary.
struct Verdicts {
  uint8_t bits[MAX_CLASSES / 4];

  Verdict of(uint16_t fault) const {
    return (Verdict)((bits[fault >> 2] >> ((fault & 3) * 2)) & 3);
  }
  void set(uint16_t fault, Verdict verdict) {
    const uint8_t shift = (uint8_t)((fault & 3) * 2);
    bits[fault >> 2] = (uint8_t)((bits[fault >> 2] & ~(3 << shift)) | ((uint8_t)verdict << shift));
  }
};

// The failed probes a class fails and that are still in `rest`: how many,
// and which.
inline uint8_t explainsOf(const FaultDictionary::Dictionary& dictionary, uint16_t fault,
                          const Probes::Set& rest, Probes::Set& which) {
  FaultDictionary::probesOf(dictionary, fault, which);
  which.keep(rest);
  const uint8_t count = which.count();
  return count;
}

// Judges every class.
//
// First by the two rules: cleared by a pass, or else a candidate when one
// of its probes failed. Then the candidates are sorted into the ones that
// are needed and the ones that are not, the way a repair goes: the class
// that explains the most of what failed is a suspect - with every other
// class that explains exactly the same of it - and what it explains is
// taken off the list; then again for what is left, until nothing is left
// or nothing explains it. A candidate that was never needed is in the
// shadow of the suspects. It may be faulty as well; nothing says so.
//
// With two faults that show in different probes this gives two suspects.
// With one fault that drags half the board down with it - a data line held
// low - it gives that one, and not every chip on the line.
inline void judge(const FaultDictionary::Dictionary& dictionary, const Evidence& evidence,
                  Verdicts& out) {
  const uint16_t classes = dictionary.classCount;
  for (uint16_t fault = 0; fault < classes; fault++) {
    Probes::Set fails;
    FaultDictionary::probesOf(dictionary, fault, fails);
    // A probe of it passed and never failed: cleared. One failed: shadowed.
    Probes::Set clearing = fails;
    clearing.keep(evidence.passed);
    clearing.remove(evidence.failed);
    out.set(fault, !clearing.empty()              ? Verdict::CLEARED
                   : fails.meets(evidence.failed) ? Verdict::SHADOWED
                                                  : Verdict::OPEN);
  }

  Probes::Set rest = evidence.failed;
  for (;;) {
    uint8_t most = 0;
    Probes::Set explained;
    explained.clear();
    for (uint16_t fault = 0; fault < classes; fault++) {
      if (out.of(fault) == Verdict::SHADOWED) {
        Probes::Set which;
        const uint8_t count = explainsOf(dictionary, fault, rest, which);
        if (count > most) {
          most = count;
          explained = which;
        }
      }
    }
    if (most == 0) {
      return;
    }
    for (uint16_t fault = 0; fault < classes; fault++) {
      if (out.of(fault) == Verdict::SHADOWED) {
        Probes::Set which;
        explainsOf(dictionary, fault, rest, which);
        if (which == explained) {
          out.set(fault, Verdict::SUSPECT);
        }
      }
    }
    rest.remove(explained);
  }
}

// ---------------------------------------------------------------------------
// The parts
// ---------------------------------------------------------------------------

// How many faults of a part are cleared, suspected, and in the shadow of a
// suspect.
struct Tally {
  uint8_t cleared;
  uint8_t suspect;
  uint8_t shadowed;
};

inline Tally tallyOf(const FaultDictionary::Dictionary& dictionary, const Verdicts& verdicts,
                     uint8_t part) {
  Tally tally = {0, 0, 0};
  uint16_t first = FaultDictionary::firstMemberOf(dictionary, 0);
  for (uint16_t fault = 0; fault < dictionary.classCount; fault++) {
    const uint16_t end = FaultDictionary::firstMemberOf(dictionary, (uint16_t)(fault + 1));
    const Verdict verdict = verdicts.of(fault);
    if (verdict != Verdict::OPEN) {
      for (uint16_t m = first; m < end; m++) {
        const FaultDictionary::Member member = FaultDictionary::memberAt(dictionary, m);
        if (member.part == part) {
          uint8_t& count = verdict == Verdict::CLEARED   ? tally.cleared
                           : verdict == Verdict::SUSPECT ? tally.suspect
                                                         : tally.shadowed;
          count = (uint8_t)(count + member.faults);
        }
      }
    }
    first = end;
  }
  return tally;
}

// The states a part can be in, the worst first.
enum class PartState : uint8_t {
  SUSPECT,        // a fault of it is needed to explain a failure
  UNDECIDED,      // a fault of it would explain a failure that a suspect
                  // explains already: to be asked again when that is mended
  NOT_TESTED,     // it has faults the probes would see, and none is cleared
  PARTLY_TESTED,  // some of them are cleared
  TESTED_GOOD,    // all of them are cleared
  SEEN_WORKING,   // out of the probes' reach; the machine ran
  BY_EYE,         // out of the probes' reach; the picture was right
  NOT_REACHED,    // out of reach, and nothing else is known
  COUNT
};

inline PartState stateOf(const FaultDictionary::Part& part, const Tally& tally,
                         const Evidence& evidence) {
  if (tally.suspect != 0) {
    return PartState::SUSPECT;
  }
  if (tally.shadowed != 0) {
    return PartState::UNDECIDED;
  }
  if (part.detected != 0) {
    if (tally.cleared == 0) {
      return PartState::NOT_TESTED;
    }
    return tally.cleared >= part.detected ? PartState::TESTED_GOOD : PartState::PARTLY_TESTED;
  }
  if (part.evidence == FaultDictionary::SEEN_WORKING && evidence.machineRan) {
    return PartState::SEEN_WORKING;
  }
  if (part.evidence == FaultDictionary::BY_EYE && evidence.pictureGood) {
    return PartState::BY_EYE;
  }
  return PartState::NOT_REACHED;
}

// The state of the dictionary's part with this index.
inline PartState stateOf(const FaultDictionary::Dictionary& dictionary, const Verdicts& verdicts,
                         const Evidence& evidence, uint8_t index) {
  FaultDictionary::Part part;
  FaultDictionary::partAt(dictionary, index, part);
  return stateOf(part, tallyOf(dictionary, verdicts, index), evidence);
}

// ---------------------------------------------------------------------------
// The suspects
// ---------------------------------------------------------------------------

// Whether a fault of this part is a member of the class.
inline bool classHasPart(const FaultDictionary::Dictionary& dictionary, uint16_t fault,
                         uint8_t part) {
  const uint16_t end = FaultDictionary::firstMemberOf(dictionary, (uint16_t)(fault + 1));
  for (uint16_t m = FaultDictionary::firstMemberOf(dictionary, fault); m < end; m++) {
    if (FaultDictionary::memberAt(dictionary, m).part == part) {
      return true;
    }
  }
  return false;
}

// The failed probes that a fault of this part would explain.
inline void explainedBy(const FaultDictionary::Dictionary& dictionary, const Evidence& evidence,
                        const Verdicts& verdicts, uint8_t part, Probes::Set& out) {
  out.clear();
  for (uint16_t fault = 0; fault < dictionary.classCount; fault++) {
    if (verdicts.of(fault) == Verdict::SUSPECT && classHasPart(dictionary, fault, part)) {
      Probes::Set fails;
      FaultDictionary::probesOf(dictionary, fault, fails);
      fails.keep(evidence.failed);
      out.addAll(fails);
    }
  }
}

// How much of what failed one fault of this part would explain by itself:
// the largest number of failed probes any one of its suspected classes
// fails. `everything` says whether that is all of them - one fault of this
// part is then enough for all that was seen.
inline uint8_t explainsAtOnce(const FaultDictionary::Dictionary& dictionary,
                              const Evidence& evidence, const Verdicts& verdicts, uint8_t part,
                              bool& everything) {
  const uint8_t failedCount = evidence.failed.count();
  uint8_t best = 0;
  for (uint16_t fault = 0; fault < dictionary.classCount; fault++) {
    if (verdicts.of(fault) == Verdict::SUSPECT && classHasPart(dictionary, fault, part)) {
      Probes::Set which;
      const uint8_t count = explainsOf(dictionary, fault, evidence.failed, which);
      best = count > best ? count : best;
    }
  }
  everything = best != 0 && best == failedCount;
  return best;
}

// Takes out of `failures` every probe that some suspected class explains.
// (What a class in the shadow explains, a suspect explains as well.)
// Begun with the failed probes, what is left after every dictionary in use
// has been through it are the failures no fault of the model explains: two
// faults at once, a fault the model cannot hold, or something that comes
// and goes.
inline void removeExplained(const FaultDictionary::Dictionary& dictionary, const Verdicts& verdicts,
                            Probes::Set& failures) {
  for (uint16_t fault = 0; fault < dictionary.classCount; fault++) {
    if (verdicts.of(fault) == Verdict::SUSPECT) {
      Probes::Set fails;
      FaultDictionary::probesOf(dictionary, fault, fails);
      failures.remove(fails);
    }
  }
}

// ---------------------------------------------------------------------------
// What to run next
// ---------------------------------------------------------------------------

// The tests that ask the probes. The ones from KEYBOARD on need the
// operator: keys pressed, or writes agreed to.
enum class Test : uint8_t {
  BUS_CHECK,
  HW_DETECTION,
  ROM_DETECTION,
  EI_CHECK,
  KEYBOARD,
  EI_WRITES,
  NONE
};
const uint8_t FIRST_OPERATOR_TEST = (uint8_t)Test::KEYBOARD;

// The test that asks a probe: its group, and its place in the group.
inline Test testOf(Probes::Group group, uint8_t index = 0) {
  switch (group) {
    case Probes::DATA_NOT_HIGH:
    case Probes::DATA_NOT_LOW:
    case Probes::ADDRESS_NOT_HIGH:
    case Probes::ADDRESS_NOT_LOW:
    case Probes::CONTROL_NOT_HIGH:
    case Probes::CONTROL_NOT_LOW:
    case Probes::OTHER_LINE:
      return Test::BUS_CHECK;
    case Probes::ROM_AREA:
      return Test::ROM_DETECTION;
    case Probes::EI_CHECK:
      return Test::EI_CHECK;
    case Probes::DRAM_BIT:
      // The first bank is the main board's. The other two are in the
      // Expansion Interface, whose check asks them with or without a
      // Model I.
      return index < 8 ? Test::HW_DETECTION : Test::EI_CHECK;
    case Probes::EI_FLOPPY:
      return Test::EI_WRITES;
    case Probes::KEY_ROW:
    case Probes::KEY_COLUMN:
      return Test::KEYBOARD;
    case Probes::ROM_DRIVEN:
    case Probes::VIDEO_BIT:
    case Probes::MODE_LATCH:
    case Probes::CASSETTE_LATCH:
    case Probes::KEYBOARD_REST:
    case Probes::GAP_3000:
    case Probes::GAP_3400:
    case Probes::GROUP_COUNT:
      break;
  }
  return Test::HW_DETECTION;
}

// The test worth running next, and in `decides` the number of faults it
// would decide about.
//
// With suspects, it is the test that would split them: the more evenly its
// probes divide the suspected faults into "would fail it" and "would not",
// the more a run of it says, whichever way it comes out. Without suspects,
// or when no test splits them, it is the test that asks about the most
// faults nothing has asked about yet. Only probes that have not run count:
// asking again decides nothing. NONE when nothing is left to ask.
//
// The tests that need the operator are asked for only where no other test
// would decide anything: the tests that run by themselves are weighed
// first, for a split and then for what they ask about, and the operator's
// only after them.
inline Test nextTest(const FaultDictionary::Dictionary& dictionary, const Evidence& evidence,
                     const Verdicts& verdicts, uint16_t& decides) {
  // For each test, the probes it would ask for the first time.
  Probes::Set asks[(uint8_t)Test::NONE];
  for (uint8_t t = 0; t < (uint8_t)Test::NONE; t++) {
    asks[t].clear();
  }
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    if (!evidence.ran(probe)) {
      uint8_t index = 0;
      const Probes::Group group = Probes::groupOf(probe, index);
      asks[(uint8_t)testOf(group, index)].add(probe);
    }
  }

  uint16_t suspectsIn[(uint8_t)Test::NONE] = {0};
  uint16_t openIn[(uint8_t)Test::NONE] = {0};
  uint16_t suspects = 0;
  uint16_t first = FaultDictionary::firstMemberOf(dictionary, 0);
  for (uint16_t fault = 0; fault < dictionary.classCount; fault++) {
    const uint16_t end = FaultDictionary::firstMemberOf(dictionary, (uint16_t)(fault + 1));
    const Verdict verdict = verdicts.of(fault);
    if (verdict != Verdict::CLEARED) {
      uint16_t faults = 0;
      for (uint16_t m = first; m < end; m++) {
        faults = (uint16_t)(faults + FaultDictionary::memberAt(dictionary, m).faults);
      }
      Probes::Set fails;
      FaultDictionary::probesOf(dictionary, fault, fails);
      // A class in the shadow counts with the ones nothing has decided.
      if (verdict == Verdict::SUSPECT) {
        suspects = (uint16_t)(suspects + faults);
      }
      for (uint8_t t = 0; t < (uint8_t)Test::NONE; t++) {
        if (fails.meets(asks[t])) {
          uint16_t& sum = verdict == Verdict::SUSPECT ? suspectsIn[t] : openIn[t];
          sum = (uint16_t)(sum + faults);
        }
      }
    }
    first = end;
  }

  // Pass 0 weighs the tests that run by themselves, pass 1 the operator's.
  for (uint8_t pass = 0; pass < 2; pass++) {
    const uint8_t from = pass == 0 ? 0 : FIRST_OPERATOR_TEST;
    const uint8_t to = pass == 0 ? FIRST_OPERATOR_TEST : (uint8_t)Test::NONE;
    Test best = Test::NONE;
    uint16_t bestSplit = 0;
    for (uint8_t t = from; t < to; t++) {
      const uint16_t others = (uint16_t)(suspects - suspectsIn[t]);
      const uint16_t split = suspectsIn[t] < others ? suspectsIn[t] : others;
      if (split > bestSplit) {
        bestSplit = split;
        best = (Test)t;
        decides = suspectsIn[t];
      }
    }
    if (best != Test::NONE) {
      return best;
    }
    uint16_t bestOpen = 0;
    for (uint8_t t = from; t < to; t++) {
      const uint16_t asksAbout = (uint16_t)(openIn[t] + suspectsIn[t]);
      if (asksAbout > bestOpen) {
        bestOpen = asksAbout;
        best = (Test)t;
      }
    }
    if (best != Test::NONE) {
      decides = bestOpen;
      return best;
    }
  }
  decides = 0;
  return Test::NONE;
}

}  // namespace Diagnosis

#endif  // DIAGNOSIS_H
