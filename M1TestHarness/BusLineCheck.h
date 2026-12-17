#ifndef BUS_LINE_CHECK_H
#define BUS_LINE_CHECK_H

// The bus check's verdict on each line of the expansion connector while the
// harness holds the bus (TEST* low): held high, held low, or neither.
//
// One rule for every verdict (Check::isStuck): the first sample shows the
// fault and so does each of CONFIRM_LOOPS more, CONFIRM_MS apart. A line
// that merely floats shows it on some samples and not on others, and is not
// reported. Before this rule was applied everywhere, some lines were
// condemned on a single read.
//
// No Arduino dependency: the steps are templates over the pins they run on,
// as Crosstalk::run() is over its bus. BusChecks.h runs them on the Mega's
// pins (MegaPins), for Bus Check's screen; test/test_bus_line_check runs
// them on the board model and holds what they find against probeBusLines()
// (boardsim/ProbeRun.h), the copy the fault tables are computed from.
//
// What Pins has. A line is its number in its bus, a control line its
// ControlLine:
//   bool dataReadsHigh(i), addressReadsHigh(i), controlReadsHigh(i),
//        controlReadsLow(i)         one read of the line as it is
//   bool dataLowWhenDriven(i), addressLowWhenDriven(i),
//        controlLowWhenDriven(i)    the line driven HIGH for a moment
//                                   (DRIVE_PULSE_US), read back, let go
//   void floatDataBus(), floatAddressBus()
//                                   every line of the bus an input, pull-ups off
//   void releaseBusControl()        RAS* to OUT* let go
//   void releaseWithPullUp(ControlLine, bool on)
//   void releaseDrivenControlLines()  RAS* to OUT*, INT* and WAIT* let go
//   void pause(uint16_t ms)

#include <stdint.h>

#include "./ControlLine.h"
#include "./Target.h"
#include "./test_types.h"

namespace BusLineCheck {

// After a pin changes direction or level, before it is read (ms). Far longer
// than a TTL line needs; it covers the shield's and the cable's capacitance.
const uint16_t SETTLE_MS = 10;

// A stuck verdict is confirmed with CONFIRM_LOOPS samples, CONFIRM_MS apart:
// 200 ms in all, long enough for a line that merely floats to show both
// levels.
const uint16_t CONFIRM_MS = 1;
const uint16_t CONFIRM_LOOPS = 200;

// How long a line is driven for one sample of the stuck-low test (us). A
// healthy line follows the pin within nanoseconds; this is generous.
const uint16_t DRIVE_PULSE_US = 5;

// The lines of one bus found stuck: bit n is set for line n.
struct StuckLines {
  uint16_t stuckHigh;
  uint16_t stuckLow;

  bool any() const {
    return (stuckHigh | stuckLow) != 0;
  }
};

// What the control lines showed.
struct ControlResult {
  StuckLines lines;  // by ControlLine
  // INT* reads LOW. Not a fault by itself: with an Expansion Interface on the
  // bus it is the normal state while the harness holds the bus, because the
  // interface's clock requests an interrupt every 25 ms and nobody answers it
  // (docs/constraints.md, section 15). Reported as inconclusive.
  bool intLow;
  // INT_ACK* reads LOW. The Model I always drives this line: it is IORQ* or
  // M1*, from a gate that TEST* does not switch off (Z73 on the US boards).
  // With the Z80 off its bus M1* is HIGH, and so is the line; LOW on every
  // sample is a fault of that gate or of the line. Reported as inconclusive
  // until the check has been seen on more than the netlists.
  bool intAckLow;

  // What the control bus adds to the verdict of the run.
  TestOutcome outcome() const {
    if (lines.any()) {
      return TestOutcome::FAIL;
    }
    return intLow || intAckLow ? TestOutcome::INCONCLUSIVE : TestOutcome::PASS;
  }
};

template <typename Pins>
class Check {
 public:
  // One sample of a suspected fault on one line; true when it shows it.
  typedef bool (Pins::*Sample)(uint8_t line);

  explicit Check(Pins& pins) : _pins(pins) {}

  // THE rule: the first sample shows the fault, and so does every one of
  // the confirmation samples after it. One clean sample clears the line.
  bool isStuck(Sample sample, uint8_t line) {
    if (!(_pins.*sample)(line)) {
      return false;
    }
    for (uint16_t j = 0; j < CONFIRM_LOOPS; j++) {
      _pins.pause(CONFIRM_MS);
      if (!(_pins.*sample)(line)) {
        return false;
      }
    }
    return true;
  }

  // The stuck lines of the data or the address bus.
  StuckLines bus(uint8_t width, void (Pins::*floatBus)(), Sample readsHigh, Sample lowWhenDriven) {
    StuckLines result = {0, 0};

    // Held high: the bus floats, and a line reads high anyway.
    (_pins.*floatBus)();
    _pins.pause(SETTLE_MS);
    for (uint8_t i = 0; i < width; i++) {
      if (isStuck(readsHigh, i)) {
        result.stuckHigh |= (uint16_t)(1U << i);
      }
    }

    // Held low: ONE line at a time driven. If something holds several lines
    // LOW, driving a whole bus HIGH would source about 40 mA per pin - 320 mA
    // for the data bus, 640 mA for the address bus - far beyond what the
    // ATmega2560 may carry in total. One line that is shorted still takes the
    // limit of its own pin, so each sample is a short pulse that releases the
    // line again.
    for (uint8_t i = 0; i < width; i++) {
      if (isStuck(lowWhenDriven, i)) {
        result.stuckLow |= (uint16_t)(1U << i);
      }
    }

    (_pins.*floatBus)();
    _pins.pause(SETTLE_MS);
    return result;
  }

 private:
  Pins& _pins;
};

// The data bus. TEST* is asserted by the caller.
template <typename Pins>
StuckLines dataBus(Pins& pins) {
  Check<Pins> check(pins);
  return check.bus(8, &Pins::floatDataBus, &Pins::dataReadsHigh, &Pins::dataLowWhenDriven);
}

// The address bus. TEST* is asserted by the caller.
template <typename Pins>
StuckLines addressBus(Pins& pins) {
  Check<Pins> check(pins);
  return check.bus(16, &Pins::floatAddressBus, &Pins::addressReadsHigh,
                   &Pins::addressLowWhenDriven);
}

// The control lines, as the plan for the target has them. TEST* is asserted
// by the caller.
template <typename Pins>
ControlResult controlBus(Pins& pins, const Target::BusCheckPlan& plan) {
  Check<Pins> check(pins);
  ControlResult result = {{0, 0}, false, false};

  // TEST* reads LOW: the harness is driving it.
  if (check.isStuck(&Pins::controlReadsHigh, (uint8_t)ControlLine::TEST)) {
    result.lines.stuckHigh |= ControlLines::maskOf(ControlLine::TEST);
  }

  // INT* and WAIT*, let go: the harness drives neither, they are requests to
  // the Z80. Released direction first: written the other way round, a pin
  // still driving HIGH would pull the line LOW for a moment, which for INT*
  // is an interrupt request. Without a main board their pull-ups are
  // missing, and the Mega's own are switched on in their place.
  pins.releaseWithPullUp(ControlLine::INT, plan.sharedPullUps);
  pins.pause(SETTLE_MS);
  // INT* held LOW is recorded, not failed: see ControlResult.
  result.intLow = check.isStuck(&Pins::controlReadsLow, (uint8_t)ControlLine::INT);

  pins.releaseWithPullUp(ControlLine::WAIT, plan.sharedPullUps);
  pins.pause(SETTLE_MS);
  if (check.isStuck(&Pins::controlReadsLow, (uint8_t)ControlLine::WAIT)) {
    result.lines.stuckLow |= ControlLines::maskOf(ControlLine::WAIT);
  }

  // The two lines the harness only reads. SYS_RES* is not judged here: the
  // reset-button test finds it stuck LOW, and tells that from a button that
  // is held. INT_ACK* is: see ControlResult. Without a main board nothing
  // drives it, and LOW says nothing.
  result.intAckLow =
      plan.judgeIntAck && check.isStuck(&Pins::controlReadsLow, (uint8_t)ControlLine::INT_ACK);

  // Held high: RAS* to OUT* let go, pull-ups off. The lines float here (TEST*
  // is asserted and there are no pull-ups), so only a line that reads HIGH on
  // every sample is held there by something.
  pins.releaseBusControl();
  pins.pause(SETTLE_MS);
  for (uint8_t line = 0; line < ControlLines::BUS_CONTROL_COUNT; line++) {
    if (check.isStuck(&Pins::controlReadsHigh, line)) {
      result.lines.stuckHigh |= (uint16_t)(1U << line);
    }
  }

  // Held low: one line at a time driven HIGH for a moment and read back, as
  // on the data and the address bus. A line that cannot be raised is held
  // LOW by something. This used the pull-ups of the pins instead, all seven
  // at once: a pull-up of some 35k cannot raise a line against a weak load
  // that any driver on the Model I overcomes, and such a line was called
  // stuck.
  for (uint8_t line = 0; line < ControlLines::BUS_CONTROL_COUNT; line++) {
    if (check.isStuck(&Pins::controlLowWhenDriven, line)) {
      result.lines.stuckLow |= (uint16_t)(1U << line);
    }
  }

  pins.releaseDrivenControlLines();
  pins.pause(SETTLE_MS);
  return result;
}

}  // namespace BusLineCheck

#endif  // BUS_LINE_CHECK_H
