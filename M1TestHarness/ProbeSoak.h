#ifndef PROBE_SOAK_H
#define PROBE_SOAK_H

// HW Detection's soak (HardwareDetectionConsole: SELECT after a run whose
// takeover the ROM canary trusted): the quick probes asked lap after lap
// until MENU is held, and what they found gathered probe by probe - passed
// in at least one lap, failed in at least one. The ledger takes them when
// the soak ends, in two records, the passes and the failures: two calls of
// recordEvidence(), which writes a line for each, and not one a lap. A probe
// in both came and went, and the ledger says so (LedgerRead.h,
// COMES_AND_GOES); one that never ran is in neither. Soak::Laps counts the
// laps (Run).
//
// Beside Probes.h, not in it: Probes.h is a source of the fault tables.
//
// No Arduino dependency: test/test_probe_soak runs it.

#include <string.h>

#include "./Probes.h"
#include "./Soak.h"

namespace ProbeSoak {

struct Gathered {
  Probes::Set passed;  // passed in at least one lap
  Probes::Set failed;  // failed in at least one lap

  void clear() {
    passed.clear();
    failed.clear();
  }

  // One lap's findings, taken in. The lap is left with what the log counts
  // as it comes: in `failed` the probes that failed for the first time in
  // this soak, in `ran` those that passed. A failure is of a probe that ran
  // (Findings::note()).
  void add(Probes::Findings& lap) {
    lap.ran.remove(lap.failed);
    passed.addAll(lap.ran);
    lap.failed.remove(failed);
    failed.addAll(lap.failed);
  }

  // The two records, as recordEvidence() takes them: every probe that
  // passed, as passed, and every one that failed, as failed.
  void passes(Probes::Findings& record) const {
    record.ran = passed;
    record.failed.clear();
  }
  void failures(Probes::Findings& record) const {
    record.ran = failed;
    record.failed = failed;
  }
};

// A soak as it runs: the laps, what they gathered, and the lap being asked.
struct Run {
  Soak::Laps laps;
  Gathered gathered;
  Probes::Findings lap;  // filled by the probes, then lapEnded()

  void clear() {
    memset(this, 0, sizeof(*this));
  }

  // The lap in `lap` has ended, `ms` after the soak began: counted - it
  // failed where any probe failed - and gathered (Gathered::add(): `lap` is
  // left with the probes that failed for the first time in its `failed`).
  void lapEnded(uint32_t ms) {
    laps.lapEnded(!lap.failed.empty(), ms);
    gathered.add(lap);
  }
};

}  // namespace ProbeSoak

#endif  // PROBE_SOAK_H
