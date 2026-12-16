#ifndef LEDGER_READ_H
#define LEDGER_READ_H

// The parts ledger, read: what the evidence the tests have recorded says
// about each part of a table of parts, by the rules of Diagnosis.h, told to a
// Reader in one pass. judgeLedger() judges, tellLedger() tells a reader what
// it found, and readLedger() does both for one reader. Ledger.cpp hands it what Globals holds; the
// host tests in test/test_ledger hand it board models and a reader that keeps the calls.
//
// readLedger() tells the reader, in this order: how many parts are in which
// state; whether the machine answers at all; a swap that is being judged, and one that is offered
// (SwapCheck.h), and the suspects a swap the fault went with has cleared; the suspects, the most
// telling first; what failed and no part explains; what comes and goes; the test worth running
// next; and the parts, state by state.
//
// No Arduino dependency.

#include <stdint.h>

#include "./Diagnosis.h"
#include "./FaultDictionary.h"
#include "./LedgerText.h"
#include "./ProbeEvidence.h"
#include "./SwapCheck.h"
#include "./Target.h"
#include "./test_types.h"

namespace Ledger {

// The suspects that are named one by one. With more, the rest are counted.
const uint8_t SUSPECTS_LISTED = 12;

enum class Failure : uint8_t {
  NOT_EXPLAINED,   // no fault of any part in the table fails this
  COMES_AND_GOES,  // it has passed as well
  WITHOUT_TABLE    // there is no table of parts for this board
};

class Reader {
 public:
  virtual ~Reader() {}
  // The board that is set has no table of parts. Only failures follow.
  virtual void noTable() = 0;
  // How many parts are in each state: PartState::COUNT numbers.
  virtual void counts(const uint8_t* byState) = 0;
  // Everything that could fail has: the machine is probably off.
  virtual void nothingAnswers() = 0;
  // Everything failed once and has answered since: it was off then.
  virtual void answeredSince() = 0;
  virtual void interfaceSilent() = 0;
  // Two parts have changed places, "Z19" and "Z18": what the tests since
  // say, and while that is WAITING the test to run again, a TestArea.
  virtual void swapPending(const char* from, const char* with, SwapCheck::Outcome outcome,
                           uint8_t runAgain) = 0;
  // A suspect that could change places with a part of its value that is
  // tested good: both by name and by their numbers in the table.
  virtual void swapOffer(const char* part, const char* with, const char* value, uint8_t partIndex,
                         uint8_t withIndex) = 0;
  // A suspect: "Z19", "4116", "DRAM 4000 bit 3". alone: one fault of this
  // part explains everything that failed.
  virtual void suspect(const char* part, const char* value, const char* explains, bool alone) = 0;
  virtual void moreSuspects(uint8_t count) = 0;
  virtual void failure(const char* what, Failure kind) = 0;
  // NONE when no probe is left that would decide anything. `then`: the
  // suite offered in its place (suiteOffered), SwapCheck::NO_AREA when
  // nothing is left to ask, NO_SUITE_OFFERED when the ledger's test, or the
  // one to run again after a swap, stands.
  virtual void next(Diagnosis::Test test, uint16_t decides, uint8_t then) = 0;
  // The parts of one state, as words: "Z13-21", "kb.SW1-65". And before
  // the suspects, CLEARED_BY_SWAP (below), its count 0: not known ahead.
  virtual void stateBegin(Diagnosis::PartState state, uint8_t count) = 0;
  virtual void word(const char* text) = 0;
  virtual void stateEnd() = 0;
};

static_assert(SwapCheck::CLEARED_MAX >= SUSPECTS_LISTED,
              "a swap has to be able to clear every suspect the ledger names");

// No state of Diagnosis.h: after a swap the fault went with, the suspects
// that did not move and explain only what passed before it
// (SwapCheck::clearedBy()), told as the words of a state, by name, before
// the suspects - which they are no longer told as. The table still has them
// suspects: its counts, the parts' states and the map say so.
const Diagnosis::PartState CLEARED_BY_SWAP =
    (Diagnosis::PartState)((uint8_t)Diagnosis::PartState::COUNT + 1);

const uint8_t NO_SUITE_OFFERED = 0xFE;  // see Reader::next()

// Whether the test the ledger asks for is the one to run next, as next()
// tells it: one is asked, no swap owes a test to run again first (`owed`, a
// TestArea, or SwapCheck::NO_AREA), and no suite is offered in its place
// (`then`). Where it does not stand, the screen names that suite, nothing or
// the swap's test in its place: one line for what RIGHT opens, never two.
inline bool testStands(Diagnosis::Test test, uint8_t then, uint8_t owed) {
  return test != Diagnosis::Test::NONE && owed == SwapCheck::NO_AREA && then == NO_SUITE_OFFERED;
}

// When the ledger asks for no test, or for one that has run and decided
// nothing - ROM Detection on ROMs it does not know - the suites go further
// than the quick probes of hardware detection: every cell, every pattern.
// DRAM Tests and VRAM Tests are a Model I's; with an interface alone there
// is nothing at their addresses. EI RAM where there is an interface. The
// first of them that has not run, or SwapCheck::NO_AREA.
inline uint8_t suiteOffered(uint8_t target, bool (*hasResult)(TestArea)) {
  const Target::Kind kind = (Target::Kind)target;
  const bool mainBoard = kind != Target::Kind::EI_ALONE;
  if (mainBoard && !hasResult(TestArea::DRAM)) {
    return (uint8_t)TestArea::DRAM;
  }
  if (mainBoard && !hasResult(TestArea::VRAM)) {
    return (uint8_t)TestArea::VRAM;
  }
  if (Target::hasExpansionInterface(kind) && !hasResult(TestArea::EI_RAM)) {
    return (uint8_t)TestArea::EI_RAM;
  }
  return SwapCheck::NO_AREA;
}

// What the evidence says of a table: the verdict on each fault and the state
// of each part. Judging takes most of a second on the Mega, telling a reader
// what it found a few milliseconds. Whoever has two readers judges once: the
// log is told first, then the screen, whose page would otherwise stay blank
// while the same evidence is judged again - and a button pressed then would
// go unread. About 400 bytes, on the stack.
struct Judged {
  Diagnosis::Verdicts verdicts;
  uint8_t states[255];
  uint8_t counts[(uint8_t)Diagnosis::PartState::COUNT];
};

// What readLedger() uses on the way, its steps among them; not for anyone
// else but Ledger.cpp's describePart().
namespace Internal {

// A suspect and what ranks it: whether one fault of it explains everything,
// then how many failures it has a fault for.
struct Ranked {
  uint8_t part;
  uint8_t explains;
  bool alone;

  bool before(const Ranked& other) const {
    return alone != other.alone ? alone : explains > other.explains;
  }
};

// A part by its number: "Z19", "ei.Z13".
inline void nameOf(const FaultDictionary::Dictionary& dictionary, uint8_t index, char* out) {
  FaultDictionary::Part part;
  FaultDictionary::partAt(dictionary, index, part);
  LedgerText::partName(part, out, LedgerText::WORD_SIZE);
}

// A part by its number, and its value: "Z19" and "4116". Returns the
// part's board.
inline uint8_t nameAndValueOf(const FaultDictionary::Dictionary& dictionary, uint8_t index,
                              char* name, uint8_t nameSize, char* value, uint8_t valueSize) {
  FaultDictionary::Part part;
  FaultDictionary::partAt(dictionary, index, part);
  LedgerText::partName(part, name, nameSize);
  FaultDictionary::valueOf(dictionary, part, value, valueSize);
  return part.board;
}

inline void tellFailures(Reader& reader, const Probes::Set& set, Failure kind) {
  char text[LedgerText::FAILURE_SIZE];
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    if (set.has(probe)) {
      LedgerText::failure(probe, text, sizeof(text));
      reader.failure(text, kind);
    }
  }
}

// The steps of tellLedger(), in its order.

// What the evidence says of the whole machine: nothing answers, or it
// answered once it had failed; the interface is silent.
inline void tellWarnings(Reader& reader, const Diagnosis::Evidence& evidence) {
  if (ProbeEvidence::nothingAnswers(evidence.passed, evidence.failed)) {
    reader.nothingAnswers();
  } else if (ProbeEvidence::answeredSince(evidence.passed, evidence.failed)) {
    reader.answeredSince();
  }
  if (ProbeEvidence::interfaceSilent(evidence.passed, evidence.failed)) {
    reader.interfaceSilent();
  }
}

// A swap that has been made, judged by what the tests since have found:
// its outcome, WAITING where none is made. `owed`: the test to run again
// while it waits, else SwapCheck::NO_AREA.
inline SwapCheck::Outcome tellPendingSwap(Reader& reader,
                                          const FaultDictionary::Dictionary& dictionary,
                                          const Judged& judged, const Diagnosis::Evidence& evidence,
                                          const SwapCheck::Swap& swap, uint16_t areasRecorded,
                                          uint8_t& owed) {
  owed = SwapCheck::NO_AREA;
  if (!swap.pending) {
    return SwapCheck::Outcome::WAITING;
  }
  const uint16_t areas = areasRecorded;
  const SwapCheck::Outcome outcome = SwapCheck::outcomeOf(
      swap, evidence, areas, judged.states[swap.with] == (uint8_t)Diagnosis::PartState::SUSPECT);
  char from[LedgerText::WORD_SIZE];
  char with[LedgerText::WORD_SIZE];
  nameOf(dictionary, swap.from, from);
  nameOf(dictionary, swap.with, with);
  const uint8_t again = SwapCheck::runAgain(swap, evidence, areas);
  owed = outcome == SwapCheck::Outcome::WAITING ? again : SwapCheck::NO_AREA;
  reader.swapPending(from, with, outcome, again);
  return outcome;
}

// The suspects, the most telling first, into `ranked`: how many, at most
// SUSPECTS_LISTED.
inline uint8_t rankSuspects(const FaultDictionary::Dictionary& dictionary, const Judged& judged,
                            const Diagnosis::Evidence& evidence, Ranked* ranked) {
  uint8_t listed = 0;
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    if (judged.states[i] != (uint8_t)Diagnosis::PartState::SUSPECT) {
      continue;
    }
    Probes::Set explained;
    Diagnosis::explainedBy(dictionary, evidence, judged.verdicts, i, explained);
    Ranked suspect = {i, explained.count(), false};
    Diagnosis::explainsAtOnce(dictionary, evidence, judged.verdicts, i, suspect.alone);
    uint8_t at = listed;
    while (at > 0 && suspect.before(ranked[at - 1])) {
      if (at < SUSPECTS_LISTED) {
        ranked[at] = ranked[at - 1];
      }
      at--;
    }
    if (at < SUSPECTS_LISTED) {
      ranked[at] = suspect;
      listed = (uint8_t)(listed < SUSPECTS_LISTED ? listed + 1 : listed);
    }
  }
  return listed;
}

// A swap for the first of the suspects that has somebody to swap with.
inline void offerSwap(Reader& reader, const FaultDictionary::Dictionary& dictionary,
                      const Judged& judged, const SwapCheck::Swap& swap, const Ranked* ranked,
                      uint8_t listed) {
  for (uint8_t i = 0; i < listed; i++) {
    const uint8_t partner = SwapCheck::offerFor(dictionary, judged.states, swap, ranked[i].part);
    if (partner != SwapCheck::NO_PART) {
      char name[LedgerText::WORD_SIZE];
      char with[LedgerText::WORD_SIZE];
      char value[SwapCheck::VALUE_SIZE];
      nameAndValueOf(dictionary, ranked[i].part, name, sizeof(name), value, sizeof(value));
      nameOf(dictionary, partner, with);
      reader.swapOffer(name, with, value, ranked[i].part, partner);
      return;
    }
  }
}

// After a swap the fault went with: the listed suspects it has cleared,
// told as CLEARED_BY_SWAP and taken out of `ranked` (their part NO_PART).
inline void tellCleared(Reader& reader, const FaultDictionary::Dictionary& dictionary,
                        const Judged& judged, const Diagnosis::Evidence& evidence,
                        const SwapCheck::Swap& swap, Ranked* ranked, uint8_t listed) {
  bool begun = false;
  for (uint8_t i = 0; i < listed; i++) {
    Probes::Set explained;
    Diagnosis::explainedBy(dictionary, evidence, judged.verdicts, ranked[i].part, explained);
    if (!SwapCheck::clearedBy(swap, ranked[i].part, explained)) {
      continue;
    }
    if (!begun) {
      reader.stateBegin(CLEARED_BY_SWAP, 0);
      begun = true;
    }
    char name[LedgerText::WORD_SIZE];
    nameOf(dictionary, ranked[i].part, name);
    reader.word(name);
    ranked[i].part = SwapCheck::NO_PART;
  }
  if (begun) {
    reader.stateEnd();
  }
}

// The ranked suspects, each with what it explains, and how many more there
// are; none that tellCleared() has taken out.
inline void tellSuspects(Reader& reader, const FaultDictionary::Dictionary& dictionary,
                         const Judged& judged, const Diagnosis::Evidence& evidence,
                         const Ranked* ranked, uint8_t listed) {
  for (uint8_t i = 0; i < listed; i++) {
    if (ranked[i].part == SwapCheck::NO_PART) {
      continue;
    }
    char name[LedgerText::WORD_SIZE];
    char value[SwapCheck::VALUE_SIZE];
    char explains[LedgerText::FAILURE_SIZE + 5];
    nameAndValueOf(dictionary, ranked[i].part, name, sizeof(name), value, sizeof(value));
    Probes::Set explained;
    Diagnosis::explainedBy(dictionary, evidence, judged.verdicts, ranked[i].part, explained);
    LedgerText::failures(explained, explains, sizeof(explains));
    reader.suspect(name, value, explains, ranked[i].alone);
  }
  const uint8_t suspects = judged.counts[(uint8_t)Diagnosis::PartState::SUSPECT];
  if (suspects > listed) {
    reader.moreSuspects((uint8_t)(suspects - listed));
  }
}

// The suspects, ranked: a swap offered for them where `offer` says so,
// those a swap the fault went with has cleared, and the rest. Out of line,
// with the ranking: tellLedger()'s frame is large, and each value more in
// it costs many times its code.
__attribute__((noinline)) inline void tellRanked(Reader& reader,
                                                 const FaultDictionary::Dictionary& dictionary,
                                                 const Judged& judged,
                                                 const Diagnosis::Evidence& evidence,
                                                 const SwapCheck::Swap& swap,
                                                 SwapCheck::Outcome outcome, bool offer) {
  Ranked ranked[SUSPECTS_LISTED];
  const uint8_t listed = rankSuspects(dictionary, judged, evidence, ranked);
  if (offer) {
    offerSwap(reader, dictionary, judged, swap, ranked, listed);
  }
  if (outcome == SwapCheck::Outcome::FOLLOWED) {
    tellCleared(reader, dictionary, judged, evidence, swap, ranked, listed);
  }
  tellSuspects(reader, dictionary, judged, evidence, ranked, listed);
}

// What failed and no part explains, then what failed and passed as well.
inline void tellUnexplained(Reader& reader, const FaultDictionary::Dictionary& dictionary,
                            const Judged& judged, const Diagnosis::Evidence& evidence) {
  Probes::Set left = evidence.failed;
  Diagnosis::removeExplained(dictionary, judged.verdicts, left);
  tellFailures(reader, left, Failure::NOT_EXPLAINED);
  Probes::Set both = evidence.passed;
  both.keep(evidence.failed);
  tellFailures(reader, both, Failure::COMES_AND_GOES);
}

// Nothing owed after a swap, and no test asked for that has not run: a
// suite in its place, or nothing. The operator's tests wait for the
// suites: one that has not run is offered first, and the keys or the
// writes after it. Reader::next()'s `then`.
inline uint8_t suiteThen(Diagnosis::Test test, uint8_t owed, uint8_t target,
                         bool (*hasResult)(TestArea)) {
  uint8_t then = NO_SUITE_OFFERED;
  if (owed == SwapCheck::NO_AREA) {
    if (test == Diagnosis::Test::NONE || hasResult(SwapCheck::areaOfTest(test))) {
      then = suiteOffered(target, hasResult);
    } else if ((uint8_t)test >= Diagnosis::FIRST_OPERATOR_TEST) {
      const uint8_t suite = suiteOffered(target, hasResult);
      then = suite != SwapCheck::NO_AREA ? suite : NO_SUITE_OFFERED;
    }
  }
  return then;
}

// The parts, state by state. The suspects have been named.
inline void tellParts(Reader& reader, const FaultDictionary::Dictionary& dictionary,
                      const Judged& judged) {
  for (uint8_t state = (uint8_t)Diagnosis::PartState::UNDECIDED;
       state < (uint8_t)Diagnosis::PartState::COUNT; state++) {
    if (judged.counts[state] == 0) {
      continue;
    }
    reader.stateBegin((Diagnosis::PartState)state, judged.counts[state]);
    LedgerText::Runs runs;
    char word[LedgerText::WORD_SIZE];
    for (uint8_t i = 0; i < dictionary.partCount; i++) {
      if (judged.states[i] == state) {
        FaultDictionary::Part part;
        FaultDictionary::partAt(dictionary, i, part);
        if (runs.add(part, word, sizeof(word))) {
          reader.word(word);
        }
      }
    }
    if (runs.end(word, sizeof(word))) {
      reader.word(word);
    }
    reader.stateEnd();
  }
}

}  // namespace Internal

inline void judgeLedger(const FaultDictionary::Dictionary& dictionary,
                        const Diagnosis::Evidence& evidence, Judged& judged) {
  Diagnosis::judge(dictionary, evidence, judged.verdicts);
  for (uint8_t state = 0; state < (uint8_t)Diagnosis::PartState::COUNT; state++) {
    judged.counts[state] = 0;
  }
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    judged.states[i] = (uint8_t)Diagnosis::stateOf(dictionary, judged.verdicts, evidence, i);
    judged.counts[judged.states[i]]++;
  }
}

// The parts a picture found right on Video > Test Screens puts BY EYE: the
// video chain, which no probe sees (FaultDictionary::BY_EYE, nothing
// detected). As words, one call of `visit` each: "Q1-2", "Z5-6". For a
// picture judged wrong, the parts to look at (Ledger.cpp, LedgerLog.h). Not
// inlined: one copy for the log and the screen.
__attribute__((noinline)) inline void forEachByEyeWord(
    const FaultDictionary::Dictionary& dictionary, void (*visit)(const char* word, void* context),
    void* context) {
  LedgerText::Runs runs;
  char word[LedgerText::WORD_SIZE];
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    FaultDictionary::Part part;
    FaultDictionary::partAt(dictionary, i, part);
    if (part.evidence == FaultDictionary::BY_EYE && part.detected == 0 &&
        runs.add(part, word, sizeof(word))) {
      visit(word, context);
    }
  }
  if (runs.end(word, sizeof(word))) {
    visit(word, context);
  }
}

// A board without a table of parts: only what failed.
inline void tellWithoutTable(Reader& reader, const Diagnosis::Evidence& evidence) {
  reader.noTable();
  Internal::tellFailures(reader, evidence.failed, Failure::WITHOUT_TABLE);
}

// The ledger of `dictionary`, as `judged` has it from `evidence`, told to
// `reader`. `swap` and `areasRecorded` are those of Globals; `hasResult` says
// whether a test area has a result from its last run: a swap is offered only
// once the test that would decide has run.
inline void tellLedger(Reader& reader, const FaultDictionary::Dictionary& dictionary,
                       const Judged& judged, const Diagnosis::Evidence& evidence,
                       const SwapCheck::Swap& swap, uint16_t areasRecorded,
                       bool (*hasResult)(TestArea), uint8_t target) {
  using namespace Internal;
  reader.counts(judged.counts);
  tellWarnings(reader, evidence);

  // The test worth running next: the ledger says so further down, and a
  // swap is offered only when it would decide nothing.
  uint16_t decides = 0;
  const Diagnosis::Test test = Diagnosis::nextTest(dictionary, evidence, judged.verdicts, decides);

  uint8_t owed = SwapCheck::NO_AREA;
  const SwapCheck::Outcome outcome =
      tellPendingSwap(reader, dictionary, judged, evidence, swap, areasRecorded, owed);

  // A swap is offered when no test is left that would tell the suspects
  // apart.
  const bool nextHasRun = test != Diagnosis::Test::NONE && hasResult(SwapCheck::areaOfTest(test));
  tellRanked(reader, dictionary, judged, evidence, swap, outcome,
             SwapCheck::mayOffer(swap, outcome, test, nextHasRun));

  tellUnexplained(reader, dictionary, judged, evidence);
  reader.next(test, decides, suiteThen(test, owed, target, hasResult));
  tellParts(reader, dictionary, judged);
}

// The ledger of `table` over `evidence`, judged and told to `reader`. Out of
// line: the judged ledger, some 400 bytes, is on the stack only where there is
// a table to judge by.
__attribute__((noinline)) inline void judgeAndTell(Reader& reader,
                                                   const FaultDictionary::Dictionary& table,
                                                   const Diagnosis::Evidence& evidence,
                                                   const SwapCheck::Swap& swap,
                                                   uint16_t areasRecorded,
                                                   bool (*hasResult)(TestArea), uint8_t target) {
  Judged judged;
  judgeLedger(table, evidence, judged);
  tellLedger(reader, table, judged, evidence, swap, areasRecorded, hasResult, target);
}

// The ledger of `table` - nullptr when the board has none, and then only the
// failures follow - over `evidence`, judged and told to `reader`.
inline void readLedger(Reader& reader, const FaultDictionary::Dictionary* table,
                       const Diagnosis::Evidence& evidence, const SwapCheck::Swap& swap,
                       uint16_t areasRecorded, bool (*hasResult)(TestArea), uint8_t target) {
  if (table == nullptr) {
    tellWithoutTable(reader, evidence);
    return;
  }
  judgeAndTell(reader, *table, evidence, swap, areasRecorded, hasResult, target);
}

}  // namespace Ledger

#endif  // LEDGER_READ_H
