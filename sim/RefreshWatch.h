#ifndef SIM_REFRESH_WATCH_H
#define SIM_REFRESH_WATCH_H

// How well the harness refreshes the Model I's DRAM while it holds the bus,
// as the bus shows it at every port write. No simavr here: the host test
// test/test_sim_rules feeds it cycles by hand.
//
// A DRAM row keeps its contents for about 2 ms (docs/constraints.md, section
// 2). Any cycle that puts the row on the address lines with RAS* refreshes
// it, so the gap a row goes without one is measured at every fall of RAS*.
// What kind of cycle it was is known only when RAS* rises again: the library
// lowers RAS* first and RD*, WR* or CAS* after it. A refresh cycle is RAS*
// alone; a memory cycle is one in which RD*, WR* or CAS* went low.
//
// Each port write also says whether the refresh is armed: Timer 2's compare
// interrupt enabled, as activateTestSignal() leaves it. A hold in which it
// was armed is judged by time, however short: from the hold's start to the
// last port write that saw it armed, every row's gap counts, a row no cycle
// reached included. A refresh starved by interrupts kept off shows in a
// keyboard scan as in a RAM test. Where a hold disarms its refresh - the
// song player does, on purpose (docs/constraints.md, section 5) - its judged
// part ends there.
//
// A hold that never armed it - the raw holds of section 5 - is judged by
// time only once it has seen 128 refresh cycles, a whole sweep of the rows.
// One that made 128 memory cycles and not 128 refresh cycles has lost its
// refresh, and is counted; so is the part of a hold after its refresh was
// disarmed, by the cycles made there.

#include <stdint.h>

#include "Rules.h"

namespace SimBench {

class RefreshWatch {
 public:
  static const uint8_t ROWS = 128;

  RefreshWatch()
      : holding_(false),
        inCycle_(false),
        access_(false),
        rasWasLow_(false),
        armedInHold_(false),
        armedBefore_(false),
        holdStart_(0),
        armedAt_(0),
        holdGap_(0),
        rawRefreshes_(0),
        rawMemory_(0),
        longestGap_(0),
        longestHold_(0),
        refreshCycles_(0),
        memoryCycles_(0),
        unrefreshedHolds_(0) {
    for (uint8_t row = 0; row < ROWS; row++) {
      rowSeen_[row] = 0;
    }
  }

  // The bus as it is now, whether the refresh is armed, and `now` in any
  // unit of time that only grows.
  void note(const BusView& bus, bool armed, uint64_t now) {
    if (bus.testLow && !holding_) {
      holding_ = true;
      inCycle_ = false;
      armedInHold_ = false;
      armedBefore_ = false;
      holdStart_ = now;
      holdGap_ = 0;
      rawRefreshes_ = 0;
      rawMemory_ = 0;
      for (uint8_t row = 0; row < ROWS; row++) {
        rowSeen_[row] = now;
      }
    }
    if (holding_) {
      if (armedBefore_ && !armed) {
        // Disarmed since the last port write: the judged part ends where
        // the refresh was last seen armed. No row has had a cycle since.
        noteGap_(currentGap_(armedAt_));
      }
      if (armed) {
        armedInHold_ = true;
        armedAt_ = now;
      }
      armedBefore_ = armed;
    }
    if (!bus.testLow && holding_) {
      holding_ = false;
      if (judged_()) {
        const uint64_t gap = gapNow_(now);
        if (gap > longestGap_) {
          longestGap_ = gap;
        }
        if (now - holdStart_ > longestHold_) {
          longestHold_ = now - holdStart_;
        }
      }
      if (rawMemory_ >= ROWS && rawRefreshes_ < ROWS) {
        unrefreshedHolds_++;
      }
    }
    if (holding_) {
      const bool access = bus.rdLow || bus.wrLow || bus.casLow;
      if (bus.rasLow && !rasWasLow_ && bus.addressDriven) {
        const uint8_t row = (uint8_t)(bus.address & (ROWS - 1));
        if (armed || !armedInHold_) {
          noteGap_(now - rowSeen_[row]);
        }
        rowSeen_[row] = now;
        inCycle_ = true;
        access_ = access;
      } else if (inCycle_ && bus.rasLow) {
        access_ = access_ || access;
      } else if (inCycle_ && !bus.rasLow) {
        inCycle_ = false;
        if (access_) {
          memoryCycles_++;
          rawMemory_ += armed ? 0 : 1;
        } else {
          refreshCycles_++;
          rawRefreshes_ += armed ? 0 : 1;
        }
      }
    }
    rasWasLow_ = bus.rasLow;
  }

  // The longest any row went without a cycle in a judged hold, the hold
  // going on now included.
  uint64_t longestGap(uint64_t now) const {
    const uint64_t current = holding_ && judged_() ? gapNow_(now) : 0;
    return current > longestGap_ ? current : longestGap_;
  }

  // The longest judged hold, the one going on now included.
  uint64_t longestHold(uint64_t now) const {
    const uint64_t current = holding_ && judged_() ? now - holdStart_ : 0;
    return current > longestHold_ ? current : longestHold_;
  }

  uint32_t refreshCycles() const {
    return refreshCycles_;
  }
  uint32_t memoryCycles() const {
    return memoryCycles_;
  }
  // Holds that made a sweep's worth of memory cycles, and no sweep of
  // refresh, with the refresh not armed.
  uint32_t unrefreshedHolds() const {
    return unrefreshedHolds_;
  }

 private:
  // Judged by time: armed at a port write, or a sweep of refresh without.
  bool judged_() const {
    return armedInHold_ || rawRefreshes_ >= ROWS;
  }

  // The longest gap of the hold going on: up to `now`, or, once a hold
  // that armed its refresh has disarmed it, up to where it was last armed.
  uint64_t gapNow_(uint64_t now) const {
    return armedInHold_ && !armedBefore_ ? holdGap_ : currentGap_(now);
  }

  uint64_t currentGap_(uint64_t now) const {
    uint64_t gap = holdGap_;
    for (uint8_t row = 0; row < ROWS; row++) {
      if (now - rowSeen_[row] > gap) {
        gap = now - rowSeen_[row];
      }
    }
    return gap;
  }

  void noteGap_(uint64_t gap) {
    if (gap > holdGap_) {
      holdGap_ = gap;
    }
  }

  bool holding_;
  bool inCycle_;  // RAS* fell in this hold and has not risen yet
  bool access_;   // and RD*, WR* or CAS* went low meanwhile
  bool rasWasLow_;
  bool armedInHold_;  // the refresh was armed at a port write of this hold
  bool armedBefore_;  // and at the last one
  uint64_t holdStart_;
  uint64_t armedAt_;  // the last port write of this hold that saw it armed
  uint64_t rowSeen_[ROWS];
  uint64_t holdGap_;
  uint32_t rawRefreshes_;  // cycles of this hold made with the refresh not armed
  uint32_t rawMemory_;
  uint64_t longestGap_;
  uint64_t longestHold_;
  uint32_t refreshCycles_;
  uint32_t memoryCycles_;
  uint32_t unrefreshedHolds_;
};

}  // namespace SimBench

#endif  // SIM_REFRESH_WATCH_H
