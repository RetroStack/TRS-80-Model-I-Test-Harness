#ifndef LEDGER_TABLES_H
#define LEDGER_TABLES_H

// The table of parts for what is on the cable: the firmware's ledger
// (Ledger.cpp) and the replay of a log on a PC (scripts/diagnosis/replay.cpp)
// choose it the same way.
//
// An Expansion Interface alone has its own, whatever board revision is set.
// A Model I has one when it is a Rev G - one without an Expansion Interface
// and one with; a target that is not set is taken for a Model I, as
// everywhere.
//
// Each table is computed with exactly the boards it is for (docs/reference/
// parts-coverage.md), and only one is ever read. A table judges findings of
// another set of boards wrongly: a fault on an address line of one board
// makes it answer where the other's memory is.
//
// Include it in one file of the firmware only: the tables are defined here.
//
// No Arduino dependency.

#include "./BoardRevision.h"
#include "./Diagnosis.h"
#include "./FaultDictionary.h"
#include "./Target.h"
#include "./dictionaries/DictionaryEi.h"
#include "./dictionaries/DictionaryRevG.h"
#include "./dictionaries/DictionaryRevGEi.h"

namespace Ledger {

inline bool tableFor(Target::Kind target, BoardRevision revision,
                     FaultDictionary::Dictionary& out) {
  if (target == Target::Kind::EI_ALONE) {
    out = DictionaryEi::dictionary();
    return true;
  }
  if (revision == BoardRevision::REV_G) {
    out = target == Target::Kind::MODEL_I_WITH_EI ? DictionaryRevGEi::dictionary()
                                                  : DictionaryRevG::dictionary();
    return true;
  }
  return false;
}

static_assert(DictionaryRevG::CLASS_COUNT <= Diagnosis::MAX_CLASSES &&
                  DictionaryEi::CLASS_COUNT <= Diagnosis::MAX_CLASSES &&
                  DictionaryRevGEi::CLASS_COUNT <= Diagnosis::MAX_CLASSES,
              "more classes than Diagnosis::Verdicts holds");

}  // namespace Ledger

#endif  // LEDGER_TABLES_H
