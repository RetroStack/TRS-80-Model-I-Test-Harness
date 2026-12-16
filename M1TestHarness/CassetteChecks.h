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

#include "./Bits.h"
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

// A loop asked three times - before it is worked, while it is, and after:
// whether it answered each time. It works when it answers only while it is
// worked; it does not answer when it never does.
inline Step offOnOff(bool before, bool during, bool after) {
  if (!before && during && !after) {
    return Step::PASS;
  }
  if (!before && !during && !after) {
    return Step::NO_ANSWER;
  }
  return Step::FAIL;
}

// ---------------------------------------------------------------------------
// The motor relay
// ---------------------------------------------------------------------------

// Whether the contacts were joined with the relay off, then on, then off
// again.
inline Step relay(bool closedWhenOff, bool closedWhenOn, bool closedWhenOffAgain) {
  return offOnOff(closedWhenOff, closedWhenOn, closedWhenOffAgain);
}

// The eight levels sent through the closed relay, first bit first: both
// levels, alone and in runs.
const uint8_t RELAY_PATTERN = 0xB2;

// How many bits of a pattern came back wrong.
inline uint8_t wrongBits(uint8_t sent, uint8_t received) {
  return bitCount((uint8_t)(sent ^ received));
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
// Not inlined: one copy for its many callers.
__attribute__((noinline)) inline bool moved(uint16_t level, uint16_t reading) {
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

// The lowest and the highest of some readings: both 0 when there are none.
struct Range {
  uint16_t lowest;
  uint16_t highest;
};

inline Range rangeOf(const uint16_t* readings, uint8_t count) {
  Range range = {0, 0};
  if (count == 0) {
    return range;
  }
  range.lowest = readings[0];
  range.highest = readings[0];
  for (uint8_t i = 1; i < count; i++) {
    if (readings[i] < range.lowest) {
      range.lowest = readings[i];
    }
    if (readings[i] > range.highest) {
      range.highest = readings[i];
    }
  }
  return range;
}

// The difference between the highest and the lowest of some readings.
inline uint16_t spread(const uint16_t* readings, uint8_t count) {
  const Range range = rangeOf(readings, count);
  return (uint16_t)(range.highest - range.lowest);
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
  return offOnOff(setWhenQuiet, setAfterPulses, setAfterClear);
}

// ---------------------------------------------------------------------------
// The run
// ---------------------------------------------------------------------------

// Whether anything came back through the cable: one of the three loops gave
// an answer, right or wrong.
inline bool anyLoopAnswered(Step relayStep, Step outputStep, Step inputStep) {
  return relayStep != Step::NO_ANSWER || outputStep != Step::NO_ANSWER ||
         inputStep != Step::NO_ANSWER;
}

// A step that measures through a loop - a pattern through the closed relay,
// the output over a second - can only do so when that loop works.
inline bool canBuildOn(Step loop) {
  return loop == Step::PASS;
}

// What such a step says when it cannot run. Its loop did not answer: neither
// did the step. Its loop failed: the step judged nothing.
inline Step withoutLoop(Step loop) {
  return loop == Step::NO_ANSWER ? Step::NO_ANSWER : Step::NO_CHECK;
}

// The verdict over all steps.
// - A step that failed fails the run.
// - When nothing came back through the cable, nothing has been shown: the
//   cable is not plugged in, or the Model I is off. That is not three faults.
// - When something did, a step without an answer is a fault of what it tests.
inline TestOutcome overall(const Step* steps, uint8_t count, bool cableAnswers) {
  bool noAnswer = false;
  for (uint8_t i = 0; i < count; i++) {
    if (steps[i] == Step::FAIL) {
      return TestOutcome::FAIL;
    }
    noAnswer = noAnswer || steps[i] == Step::NO_ANSWER;
  }
  if (!cableAnswers) {
    return TestOutcome::INCONCLUSIVE;
  }
  return noAnswer ? TestOutcome::FAIL : TestOutcome::PASS;
}

// Whether the summary of a run names a step under "Did not pass:" - by name
// and word, under the verdict, where the steps printed while the bus was
// held have gone from a small panel's page. A step that failed, and one
// that gave no answer: under a FAIL that is a fault of what it tests
// (overall()). Not one that passed, nor one that only drove outputs.
inline bool listed(Step step) {
  return step == Step::FAIL || step == Step::NO_ANSWER;
}

// A reading as the voltage it stands for, in millivolts.
inline uint16_t toMillivolts(uint16_t counts) {
  return (uint16_t)(((uint32_t)counts * 5000UL) / 1023UL);
}

}  // namespace CassetteChecks

#endif  // CASSETTE_CHECKS_H
