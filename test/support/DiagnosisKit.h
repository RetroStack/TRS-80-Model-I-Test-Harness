#ifndef DIAGNOSIS_KIT_H
#define DIAGNOSIS_KIT_H

// What the host tests that judge with the fault dictionaries share: the
// three tables; a part's number in one of them, the test failing where the
// part is not there; a machine's probes as evidence, and what a table makes
// of them; and a sample of a machine's faults followed back to their parts.
// Test code: no table is computed from it.

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include <vector>

#include "Diagnosis.h"
#include "FaultDictionary.h"
#include "boardsim/FaultCheck.h"
#include "boardsim/ProbeRun.h"
#include "dictionaries/DictionaryEi.h"
#include "dictionaries/DictionaryRevG.h"
#include "dictionaries/DictionaryRevGEi.h"

namespace DiagnosisKit {

const FaultDictionary::Dictionary REV_G = DictionaryRevG::dictionary();
const FaultDictionary::Dictionary EI = DictionaryEi::dictionary();
const FaultDictionary::Dictionary PAIR = DictionaryRevGEi::dictionary();

// Every part of every board; for suspectCount().
const int EVERY_BOARD = -1;

// The number of part `ref` on `board` in `dictionary`.
inline uint8_t partIndex(const FaultDictionary::Dictionary& dictionary, const char* ref,
                         uint8_t board = FaultDictionary::MAIN_BOARD) {
  const int index = BoardSim::dictionaryPart(dictionary, ref, board);
  TEST_ASSERT_TRUE_MESSAGE(index >= 0, ref);
  return (uint8_t)index;
}

// What every probe a machine is asked found (BoardSim::allProbes), as
// evidence of one run.
template <typename Machine>
Diagnosis::Evidence evidenceOf(Machine& machine) {
  Diagnosis::Evidence evidence;
  evidence.clear();
  evidence.record(BoardSim::allProbes(machine));
  return evidence;
}

// A machine's evidence and the verdicts a table gives it. Not the ledger's
// Ledger::Judged, which holds the states and counts read from them.
struct Diagnosed {
  Diagnosis::Evidence evidence;
  Diagnosis::Verdicts verdicts;
};

template <typename Machine>
Diagnosed diagnose(const FaultDictionary::Dictionary& dictionary, Machine& machine) {
  Diagnosed diagnosed;
  diagnosed.evidence = evidenceOf(machine);
  Diagnosis::judge(dictionary, diagnosed.evidence, diagnosed.verdicts);
  return diagnosed;
}

// The state of part `ref` on `board`.
inline Diagnosis::PartState stateOf(const FaultDictionary::Dictionary& dictionary,
                                    const Diagnosed& diagnosed, const char* ref,
                                    uint8_t board = FaultDictionary::MAIN_BOARD) {
  return Diagnosis::stateOf(dictionary, diagnosed.verdicts, diagnosed.evidence,
                            partIndex(dictionary, ref, board));
}

// How many parts are suspects: of every board, or of `board` alone.
inline uint8_t suspectCount(const FaultDictionary::Dictionary& dictionary,
                            const Diagnosed& diagnosed, int board = EVERY_BOARD) {
  uint8_t count = 0;
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    if (board != EVERY_BOARD) {
      FaultDictionary::Part part;
      FaultDictionary::partAt(dictionary, i, part);
      if (part.board != board) {
        continue;
      }
    }
    if (Diagnosis::tallyOf(dictionary, diagnosed.verdicts, i).suspect != 0) {
      count++;
    }
  }
  return count;
}

// The class of `dictionary` that fails exactly `probes`, or -1.
inline int classFailing(const FaultDictionary::Dictionary& dictionary, const Probes::Set& probes) {
  for (uint16_t c = 0; c < dictionary.classCount; c++) {
    Probes::Set fails;
    FaultDictionary::probesOf(dictionary, c, fails);
    if (fails == probes) {
      return c;
    }
  }
  return -1;
}

// The same for the probes listed, ended by 0xFF.
inline int classFailing(const FaultDictionary::Dictionary& dictionary, const uint8_t* probes) {
  Probes::Set wanted;
  wanted.clear();
  for (; *probes != 0xFF; probes++) {
    wanted.add(*probes);
  }
  return classFailing(dictionary, wanted);
}

// Every `stride`th fault of a Machine (FaultList.h), from the second on,
// put on a machine of its own and judged with its table (FaultCheck.h): one
// a probe sees leads back to its part with at most `maxSuspects` suspects,
// and one no probe sees has none. The machine has more than `minFaults`
// faults, and at least `minSeen` of the sample are seen. Every fault goes
// through this when the table is written (scripts/diagnosis/verify.cpp).
template <typename Machine>
void assertSampleLeadsBack(const FaultDictionary::Dictionary& dictionary, size_t minFaults,
                           size_t stride, uint8_t maxSuspects, uint8_t minSeen) {
  Machine first(false);
  const std::vector<BoardSim::Fault> faults = BoardSim::allFaults(first);
  const size_t count = faults.size();
  TEST_ASSERT_TRUE_MESSAGE(count > minFaults, "the machine has fewer faults than expected");
  uint8_t seen = 0;
  for (size_t index = 1; index < count; index += stride) {
    const BoardSim::FaultOutcome outcome = BoardSim::checkFault<Machine>(dictionary, index);
    // The fault by its number and in words: "fault 1247: Main board Z19 pin 14 low".
    BoardSim::FaultText text;
    BoardSim::describe(first, faults[index], text);
    char message[112];
    snprintf(message, sizeof(message), "fault %u: %s %s %s", (unsigned)index, text.board, text.part,
             text.what);
    TEST_ASSERT_TRUE_MESSAGE(outcome.right(), message);
    if (outcome.seen) {
      seen++;
      TEST_ASSERT_TRUE_MESSAGE(outcome.suspects >= 1 && outcome.suspects <= maxSuspects, message);
    } else {
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, outcome.suspects, message);
    }
  }
  TEST_ASSERT_TRUE_MESSAGE(seen >= minSeen, "too few faults of the sample are seen");
}

}  // namespace DiagnosisKit

#endif  // DIAGNOSIS_KIT_H
