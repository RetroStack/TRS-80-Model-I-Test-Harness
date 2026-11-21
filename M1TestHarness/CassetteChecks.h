#ifndef CASSETTE_CHECKS_H
#define CASSETTE_CHECKS_H

// What the cassette tests make of what they measure.
//
// The cassette port of the Model I has three paths, and with the cassette
// cable plugged into the shield each of them is a loop that the harness can
// close (TRS80_M1_Info, docs/cassette.md, and the Rev G netlist):
//
//   Motor relay   Port 0xFF bit 2 switches relay K1. Its contacts are the two
//                 REM pins of the socket, which the shield has on CR1 and
//                 CR2: the harness can see whether they are joined.
//   Output        Port 0xFF bits 1 and 0 drive a resistor ladder straight to
//                 the socket: 0.46 V for 00, 0.85 V for 01, 0 V for 10 and
//                 11. The shield has it on an analog input.
//   Input         Pulses on the input set a flip-flop that port 0xFF returns
//                 in bit 7, and any write to the port clears it. The shield
//                 drives the input from a digital pin.
//
// The rules that turn the readings into a result are here, apart from the
// pins, so that the host tests in test/test_cassette_checks run them. No
// Arduino dependency.
//
// The thresholds are derived from the circuit, not measured on machines:
// the suite is experimental until they have been (config.h).

#include <stdint.h>

#include "./test_types.h"

namespace CassetteChecks {

// What a step of the suite can say.
enum class Step : uint8_t {
  PASS,
  FAIL,
  // The loop showed nothing at all. One step like that is a fault of what it
  // tests; all of them together are a cable that is not plugged in.
  NO_ANSWER,
  // The step drives outputs and nothing comes back that could be judged.
  NO_CHECK,
};

// ---------------------------------------------------------------------------
// The motor relay
// ---------------------------------------------------------------------------

// Whether the contacts were joined with the relay off, then on, then off
// again.
inline Step relay(bool closedWhenOff, bool closedWhenOn, bool closedWhenOffAgain) {
  if (!closedWhenOff && closedWhenOn && !closedWhenOffAgain) {
    return Step::PASS;
  }
  if (!closedWhenOff && !closedWhenOn && !closedWhenOffAgain) {
    return Step::NO_ANSWER;
  }
  return Step::FAIL;
}

// The eight levels sent through the closed relay, first bit first: both
// levels, alone and in runs.
const uint8_t RELAY_PATTERN = 0xB2;

// How many bits of a pattern came back wrong.
inline uint8_t wrongBits(uint8_t sent, uint8_t received) {
  uint8_t count = 0;
  for (uint8_t difference = (uint8_t)(sent ^ received); difference != 0; difference >>= 1) {
    count = (uint8_t)(count + (difference & 1));
  }
  return count;
}

// ---------------------------------------------------------------------------
// The output, in counts of a 10-bit converter with a 5 V reference
// ---------------------------------------------------------------------------

// The nominal levels are 0, 94 and 174 counts. A step of the ladder counts
// when it is at least a quarter of the smaller nominal one, 80; the lowest
// level is 0 V and may read up to 0.2 V; a level that is held stays within
// 12 counts, 60 mV.
const uint16_t MIN_STEP = 20;
const uint16_t MAX_LOW = 40;
const uint16_t MAX_SPREAD = 12;

// Whether a reading has left the spread of the level it is compared with.
inline bool moved(uint16_t level, uint16_t reading) {
  const uint16_t difference = reading > level ? reading - level : level - reading;
  return difference > MAX_SPREAD;
}

// The three levels: with bits 10 (0 V), 00 (0.46 V) and 01 (0.85 V).
inline Step outputLevels(uint16_t low, uint16_t idle, uint16_t high) {
  if (!moved(low, idle) && !moved(idle, high) && !moved(low, high)) {
    return Step::NO_ANSWER;  // the same whatever is written
  }
  const bool inOrder = idle >= low + MIN_STEP && high >= idle + MIN_STEP;
  return inOrder && low <= MAX_LOW ? Step::PASS : Step::FAIL;
}

// The difference between the highest and the lowest of some readings.
inline uint16_t spread(const uint16_t* readings, uint8_t count) {
  if (count == 0) {
    return 0;
  }
  uint16_t lowest = readings[0];
  uint16_t highest = readings[0];
  for (uint8_t i = 1; i < count; i++) {
    if (readings[i] < lowest) {
      lowest = readings[i];
    }
    if (readings[i] > highest) {
      highest = readings[i];
    }
  }
  return (uint16_t)(highest - lowest);
}

// Readings of a level that is held.
inline Step steady(const uint16_t* readings, uint8_t count) {
  return spread(readings, count) <= MAX_SPREAD ? Step::PASS : Step::FAIL;
}

// ---------------------------------------------------------------------------
// The input flip-flop
// ---------------------------------------------------------------------------

// Whether the flip-flop was set with the input quiet, then after pulses,
// then after the write that clears it.
inline Step inputLatch(bool setWhenQuiet, bool setAfterPulses, bool setAfterClear) {
  if (!setWhenQuiet && setAfterPulses && !setAfterClear) {
    return Step::PASS;
  }
  if (!setWhenQuiet && !setAfterPulses && !setAfterClear) {
    return Step::NO_ANSWER;
  }
  return Step::FAIL;
}

// ---------------------------------------------------------------------------
// The run
// ---------------------------------------------------------------------------

// The verdict over all steps. A step that failed fails the run. When some
// steps got no answer and others passed, the cable is there and what did not
// answer is a fault. When nothing that was judged got an answer, nothing has
// been shown: the cable is not plugged in, or the Model I is off.
inline TestOutcome overall(const Step* steps, uint8_t count) {
  uint8_t passed = 0;
  uint8_t failed = 0;
  uint8_t noAnswer = 0;
  for (uint8_t i = 0; i < count; i++) {
    switch (steps[i]) {
      case Step::PASS:
        passed++;
        break;
      case Step::FAIL:
        failed++;
        break;
      case Step::NO_ANSWER:
        noAnswer++;
        break;
      case Step::NO_CHECK:
        break;
    }
  }
  if (failed > 0 || (noAnswer > 0 && passed > 0)) {
    return TestOutcome::FAIL;
  }
  return passed > 0 ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE;
}

}  // namespace CassetteChecks

#endif  // CASSETTE_CHECKS_H
