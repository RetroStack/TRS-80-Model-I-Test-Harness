#ifndef BOARDSIM_FAULT_CHECK_H
#define BOARDSIM_FAULT_CHECK_H

// One fault of FaultList.h, end to end: onto a fresh machine, every probe
// run through the harness's bus cycles, what they found through the
// elimination of Diagnosis.h with the board's fault dictionary - and whether
// what comes out names the part.
//
// This is the proof of the chain, and it is run for every fault there is
// (scripts/diagnosis/verify.cpp, by gen_dictionary.py) and for a sample of
// them with the host tests (test_diagnosis).
//
// The machine is RevGMachine, EiMachine, RevGWithEiMachine or RevDMachine:
// each has a constructor that takes "the harness holds the bus", a list of
// faults (FaultList.h) and its own run of probes (allProbes).

#include <stdint.h>
#include <string.h>

#include "Diagnosis.h"
#include "FaultList.h"
#include "ProbeRun.h"

namespace BoardSim {

struct FaultOutcome {
  bool seen;          // some probe failed
  bool named;         // the part with the fault is a suspect
  bool sufficient;    // and one fault of it explains everything that failed
  bool nothingElse;   // every suspected class explains everything that
                      // failed: the suspects are the parts no probe can
                      // tell from the faulty one, and nobody else
  bool allExplained;  // no failure is left without a suspect
  uint8_t suspects;   // how many parts are suspected

  // What has to hold for a fault that is seen.
  bool right() const {
    return !seen || (named && sufficient && nothingElse && allExplained);
  }
};

// The number a part has in a dictionary, or -1.
inline int dictionaryPart(const FaultDictionary::Dictionary& dictionary, const char* ref,
                          uint8_t board) {
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    FaultDictionary::Part part;
    FaultDictionary::partAt(dictionary, i, part);
    if (part.board == board && strcmp(part.ref, ref) == 0) {
      return i;
    }
  }
  return -1;
}

// Every part of every board, for suspectCount().
const int EVERY_BOARD = -1;

// How many parts are suspects: of every board, or of `board` alone.
inline uint8_t suspectCount(const FaultDictionary::Dictionary& dictionary,
                            const Diagnosis::Verdicts& verdicts, int board = EVERY_BOARD) {
  uint8_t count = 0;
  for (uint8_t i = 0; i < dictionary.partCount; i++) {
    if (board != EVERY_BOARD) {
      FaultDictionary::Part part;
      FaultDictionary::partAt(dictionary, i, part);
      if (part.board != board) {
        continue;
      }
    }
    if (Diagnosis::tallyOf(dictionary, verdicts, i).suspect != 0) {
      count++;
    }
  }
  return count;
}

// The part a fault is a fault of, as the dictionary numbers it.
template <typename Machine>
int faultyPart(const FaultDictionary::Dictionary& dictionary, const Machine& machine,
               const Fault& fault) {
  if (fault.kind == FaultKind::CONNECTOR_LOW || fault.kind == FaultKind::CONNECTOR_HIGH) {
    return dictionaryPart(dictionary, cableOf(machine).connector, cableOf(machine).kind);
  }
  return dictionaryPart(dictionary, machine.board.partDef(fault.part).ref,
                        kindOf(machine, machine.board.boardOf(fault.part)));
}

// Every probe a machine is asked, as the dictionary of it is computed.
inline Probes::Findings allProbes(ModelIMachine& machine) {
  return runProbes(machine);
}

inline Probes::Findings allProbes(EiMachine& machine) {
  return runEiProbes(machine);
}

// Both boards: the bus check, hardware detection's quick probes with all
// three banks, and the EI Check's clock.
inline Probes::Findings allProbes(RevGWithEiMachine& machine) {
  return runProbes(machine, Probes::DRAM_BANKS, true);
}

template <typename Machine>
FaultOutcome checkFault(const FaultDictionary::Dictionary& dictionary, size_t index) {
  Machine machine(false);
  const Fault fault = allFaults(machine)[index];
  apply(machine, fault);

  Diagnosis::Evidence evidence;
  evidence.clear();
  evidence.record(allProbes(machine));
  Diagnosis::Verdicts verdicts;
  Diagnosis::judge(dictionary, evidence, verdicts);

  FaultOutcome outcome = {!evidence.failed.empty(), false, false, true, false, 0};
  const int part = fault.kind == FaultKind::NONE ? -1 : faultyPart(dictionary, machine, fault);
  if (part >= 0) {
    outcome.named = Diagnosis::tallyOf(dictionary, verdicts, (uint8_t)part).suspect != 0;
    Diagnosis::explainsAtOnce(dictionary, evidence, verdicts, (uint8_t)part, outcome.sufficient);
  }
  for (uint16_t c = 0; c < dictionary.classCount; c++) {
    if (verdicts.of(c) == Diagnosis::Verdict::SUSPECT) {
      Probes::Set which;
      Diagnosis::explainsOf(dictionary, c, evidence.failed, which);
      outcome.nothingElse =
          outcome.nothingElse && memcmp(which.bits, evidence.failed.bits, Probes::Set::BYTES) == 0;
    }
  }
  outcome.suspects = suspectCount(dictionary, verdicts);
  Probes::Set left = evidence.failed;
  Diagnosis::removeExplained(dictionary, verdicts, left);
  outcome.allExplained = left.empty();
  return outcome;
}

}  // namespace BoardSim

#endif  // BOARDSIM_FAULT_CHECK_H
