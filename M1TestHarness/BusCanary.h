#ifndef BUS_CANARY_H
#define BUS_CANARY_H

// The takeover canary: whether what a test reads in this takeover of the bus
// can be trusted.
//
// Taking the Model I's bus does not always work (docs/constraints.md,
// section 1), and nothing on the connector says whether it did. A test that
// ran on a bad takeover reports what it read as chip faults.
//
// ROM does not change. So a test that has taken the bus reads the first 256
// bytes of it, twice, and compares their signature with what it was at
// earlier takeovers:
//
//   SAME      as before, or this is the first reading there is
//   UNSTABLE  the two readings differ: the bus is not steady right now
//   CHANGED   steady, but not what it was at an earlier takeover
//   NO_ROM    every byte reads the same and nothing is known from before:
//             no ROM answers. That says nothing about the takeover, and the
//             tests run as they would without a canary.
//
// What it cannot do: tell a good ROM from a bad one. A ROM that is wrong
// the same way every time is SAME. It compares takeovers, not chips.
//
// No Arduino dependency: the host tests in test/test_bus_canary run this.

#include <stdint.h>

namespace BusCanary {

const uint16_t FIRST_ADDRESS = 0x0000;
const uint16_t BYTES = 256;

// One pass over the canary's bytes.
struct Reading {
  uint16_t signature;  // of the bytes in their order, see step()
  bool oneValue;       // every byte read the same: nothing answers there
};

// The signature with one more byte: a CRC-16 (polynomial 0x1021, started at
// 0, the "XMODEM" one). A plain sum would not do. It stays the same when two
// bytes change places - an address line that does not come through - and
// when a data line reads inverted in every byte, where as many bytes go up
// as go down. How a CRC changes depends only on what changed, not on the
// bytes themselves.
inline uint16_t step(uint16_t signature, uint8_t value) {
  signature = (uint16_t)(signature ^ ((uint16_t)value << 8));
  for (uint8_t bit = 0; bit < 8; bit++) {
    signature = (signature & 0x8000) != 0 ? (uint16_t)((signature << 1) ^ 0x1021)
                                          : (uint16_t)(signature << 1);
  }
  return signature;
}

// `io.read(address)` returns the byte at an address. Nothing is written.
template <typename Io>
Reading read(Io& io) {
  const uint8_t first = io.read(FIRST_ADDRESS);
  Reading reading = {step(0, first), true};
  for (uint16_t i = 1; i < BYTES; i++) {
    const uint8_t value = io.read((uint16_t)(FIRST_ADDRESS + i));
    reading.signature = step(reading.signature, value);
    reading.oneValue = reading.oneValue && value == first;
  }
  return reading;
}

// What earlier takeovers read.
struct Known {
  bool valid;
  uint16_t signature;
};

enum class Verdict : uint8_t { SAME, NO_ROM, UNSTABLE, CHANGED };

// Judges the two readings of this takeover against what is known, and
// remembers what there is to remember.
inline Verdict judge(Known& known, const Reading& first, const Reading& second) {
  if (first.signature != second.signature || first.oneValue != second.oneValue) {
    return Verdict::UNSTABLE;  // nothing is learned from a bus that is not steady
  }
  if (first.oneValue) {
    // Nothing answers. With a ROM that answered before, that is a change:
    // the machine was switched off, or the cable came loose. The silence is
    // not remembered.
    return known.valid ? Verdict::CHANGED : Verdict::NO_ROM;
  }
  if (!known.valid) {
    known.valid = true;
    known.signature = first.signature;
    return Verdict::SAME;
  }
  if (known.signature == first.signature) {
    return Verdict::SAME;
  }
  // Which of the two takeovers was the bad one cannot be known. This run is
  // flagged, and the next is compared with what reads now: had the first
  // reading been the bad one, every later takeover would be flagged for ever.
  known.signature = first.signature;
  return Verdict::CHANGED;
}

// Two readings and their verdict, with the two readings handed out: the
// firmware logs both sides of what was compared (busCanaryAgrees()).
template <typename Io>
Verdict check(Io& io, Known& known, Reading& first, Reading& second) {
  first = read(io);
  second = read(io);
  return judge(known, first, second);
}

// The same, for a caller that wants the verdict alone.
template <typename Io>
Verdict check(Io& io, Known& known) {
  Reading first;
  Reading second;
  return check(io, known, first, second);
}

// Whether the result of a test that ran in this takeover stands.
inline bool trustworthy(Verdict verdict) {
  return verdict == Verdict::SAME || verdict == Verdict::NO_ROM;
}

// A takeover the canary does not agree with, tried again (acquireTrusted()
// in BusScope.cpp): before a test has written anything, the bus is given
// back, taken again about 100 ms later and the canary asked again - at most
// this many times. Each retry is one more roll of the dice of the TEST*
// flaw (docs/constraints.md, section 1), so they are few. A test that has
// written is not tried again: what it wrote is part of what it reads.
const uint8_t RETRIES = 2;

// How a takeover that may have been tried again came out.
enum class Taken : uint8_t { TRUSTED, UNTRUSTED, REFUSED };

// The retry policy, on `takeover`, which holds the bus: its check() asks the
// canary and returns the verdict, its retake(retry) - retry counted from 1 -
// gives the bus back, waits and takes it again, false when that is refused
// (the bus is then not held, and nothing more is asked).
//
// UNSTABLE and CHANGED are tried again, up to `retries` times. A takeover
// that was not tried again is judged as trustworthy() judges it. One that
// was is trusted only on SAME: after CHANGED, judge() has taken what read
// then as what is known, so CHANGED followed by SAME means that two
// takeovers agree on what the ROM reads now. A ROM that reads one value
// after a takeover that did not agree (NO_ROM) is not one known to answer.
template <typename Takeover>
Taken acquireTrusted(Takeover& takeover, uint8_t retries) {
  Verdict verdict = takeover.check();
  uint8_t retried = 0;
  while ((verdict == Verdict::UNSTABLE || verdict == Verdict::CHANGED) && retried < retries) {
    retried++;
    if (!takeover.retake(retried)) {
      return Taken::REFUSED;
    }
    verdict = takeover.check();
  }
  const bool trusted = retried == 0 ? trustworthy(verdict) : verdict == Verdict::SAME;
  return trusted ? Taken::TRUSTED : Taken::UNTRUSTED;
}

// One more of a count that stops at its largest value: a count that wrapped
// would read as a few.
template <typename Count>
inline void countUp(Count& count) {
  if (count != (Count) ~(Count)0) {
    count++;
  }
}

// What the session's takeovers came to, for the report's "Report:
// takeovers=" line (docs/architecture/bus-acquisition.md, "Accounting"):
// how many rolls of the dice the session made, and what the canary said of
// them. Counted from start-up and not cleared with the ledger: it is about
// the session, not about the machine on the cable.
struct Tally {
  // Takeovers through a BusScope that got the bus. 32 bits: Screen Mirror
  // takes it twice a second, which would fill 16 in about nine hours.
  uint32_t taken;
  uint16_t refused;         // and those refused: TEST* read LOW, or did not go LOW
  uint16_t raw;             // TEST* asserted raw, by Bus Check and Signal Gen
  uint16_t canaryUnstable;  // the canary's verdicts that distrust a takeover
  uint16_t canaryChanged;
  uint16_t retried;  // takeovers given back and taken again (acquireTrusted())

  // A takeover through a BusScope: it got the bus, or was refused.
  void takeover(bool got) {
    if (got) {
      countUp(taken);
    } else {
      countUp(refused);
    }
  }
  void rawTakeover() {
    countUp(raw);
  }
  void retry() {
    countUp(retried);
  }
  // What the canary said of a takeover: only a distrust is counted.
  void judged(Verdict verdict) {
    if (verdict == Verdict::UNSTABLE) {
      countUp(canaryUnstable);
    } else if (verdict == Verdict::CHANGED) {
      countUp(canaryChanged);
    }
  }
};

}  // namespace BusCanary

#endif  // BUS_CANARY_H
