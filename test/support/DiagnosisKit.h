#ifndef DIAGNOSIS_KIT_H
#define DIAGNOSIS_KIT_H

// What the host tests that judge with the fault dictionaries share: the
// three tables, and a part's number in one of them, the test failing where
// the part is not there. Test code: no table is computed from it.

#include <stdint.h>
#include <unity.h>

#include "FaultDictionary.h"
#include "boardsim/FaultCheck.h"
#include "dictionaries/DictionaryEi.h"
#include "dictionaries/DictionaryRevG.h"
#include "dictionaries/DictionaryRevGEi.h"

namespace DiagnosisKit {

const FaultDictionary::Dictionary REV_G = DictionaryRevG::dictionary();
const FaultDictionary::Dictionary EI = DictionaryEi::dictionary();
const FaultDictionary::Dictionary PAIR = DictionaryRevGEi::dictionary();

// The number of part `ref` on `board` in `dictionary`.
inline uint8_t partIndex(const FaultDictionary::Dictionary& dictionary, const char* ref,
                         uint8_t board = FaultDictionary::MAIN_BOARD) {
  const int index = BoardSim::dictionaryPart(dictionary, ref, board);
  TEST_ASSERT_TRUE_MESSAGE(index >= 0, ref);
  return (uint8_t)index;
}

}  // namespace DiagnosisKit

#endif  // DIAGNOSIS_KIT_H
