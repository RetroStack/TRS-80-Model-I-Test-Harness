#ifndef STORED_RESULTS_H
#define STORED_RESULTS_H

// What the tests found, in one piece, as Globals holds it: the evidence the
// ledger judges, the results beside the menu rows, a swap being judged, and
// what HW Detection and Bus Check found of the board - so that it can be
// kept as it is, beside the settings in the EEPROM (SettingsStore.h). Not
// what is on the cable, nor the lines the last Bus Check found held, which
// gate the screens that drive them.
//
// No Arduino dependency.

#include <stdint.h>

#include "./BridgedLines.h"
#include "./Diagnosis.h"
#include "./ProbeEvidence.h"
#include "./SwapCheck.h"
#include "./test_types.h"

// The operator's answer on Video > Test Screens: none given since the
// evidence was last forgotten, Looks right, or Looks wrong.
enum class Picture : uint8_t { NOT_JUDGED, RIGHT, WRONG };

namespace StoredResults {

struct Results {
  Diagnosis::Evidence evidence;
  ProbeEvidence::RamSuites ramSuites;    // what the RAM suites found of each bit
  uint16_t areasRecorded;                // the tests that have recorded evidence, a bit each
  uint16_t areasFailed;                  // and the ones that have recorded a failure
  uint8_t lastOutcome[TEST_AREA_COUNT];  // keptOf(), test_types.h
  Picture picture;
  uint8_t fittingBoards;         // RevisionHints.h; 0 until HW Detection has run
  uint16_t detectedDRAMSizeKB;   // what HW Detection found; 0: none, or not run
  BridgedLines::Record bridged;  // the pairs of lines the last Bus Check found following each other
  SwapCheck::Swap swap;
};

}  // namespace StoredResults

#endif  // STORED_RESULTS_H
