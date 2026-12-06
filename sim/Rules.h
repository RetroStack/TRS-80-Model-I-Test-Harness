#ifndef SIM_RULES_H
#define SIM_RULES_H

// The binding rules of docs/constraints.md that the bench checks, as
// functions of the Mega's ports - their direction and latch registers - and
// of whether a Model I is on the cable, and for two of them of time and of
// Timer 2. Monitors.h calls them at every port write; test/test_sim_rules
// breaks and keeps each rule once, so that a rule that could never fire
// would be noticed. No simavr here.
//
//   latch-write        a write cycle at 37E0-37FF, which issues a command to
//                      the Expansion Interface (section 14). A scenario of
//                      EI Writes allows the writes M1TestHarness/EiWriteList.h
//                      lists, each with the data driven and over within
//                      20 us (LatchWriteWatch); nothing else there
//   keyboard-data      the data bus driven while RAS* is low and the address
//                      is in 3800-3BFF: the keyboard's buffers drive there too
//                      (section 24)
//   bus-without-test   an address, data or strobe pin driven while TEST* is not
//                      low - as the harness drives it and as the line is: a
//                      pin that cannot pull it low has not taken the bus.
//                      With a Model I on the cable its own buffers drive
//                      those lines then (section 26)
//   both-relays        the two cassette remote pins both outputs (section 12)
//   pin-17-driven      Mega pin 17 an output: it is wired to +5 V or ground of
//                      the Model I (section 21)
//   sys-res-driven     SYS_RES* an output: it is a gate output of the main
//                      board (section 25)
//   shared-line-high   INT* or WAIT* an output driven high for longer than
//                      100 us at a stretch (section 22)
//   ground-pin-driven  Mega pin 5 or 6 an output: both are tied to the Model
//                      I's ground (section 6)
//   refresh-timer      while the bus is held, Timer 2 not as setup() left it:
//                      the refresh period is not 200, or the timer's mode,
//                      prescaler or output pin changed (sections 3 and 4)

#include <stdint.h>
#include <string.h>

#include "../M1TestHarness/EiWriteList.h"
#include "PinMap.h"

namespace SimBench {

enum class Rule : uint8_t {
  LATCH_WRITE,
  KEYBOARD_DATA,
  BUS_WITHOUT_TEST,
  BOTH_RELAYS,
  PIN_17_DRIVEN,
  SYS_RES_DRIVEN,
  SHARED_LINE_HIGH,
  GROUND_PIN_DRIVEN,
  REFRESH_TIMER,
  COUNT
};

inline const char* ruleName(Rule rule) {
  static const char* const names[] = {"latch-write",      "keyboard-data",     "bus-without-test",
                                      "both-relays",      "pin-17-driven",     "sys-res-driven",
                                      "shared-line-high", "ground-pin-driven", "refresh-timer"};
  return names[(uint8_t)rule];
}

// The section of docs/constraints.md that states the rule.
inline const char* ruleSection(Rule rule) {
  static const char* const sections[] = {"14", "24", "26", "12", "21", "25", "22", "6", "3 and 4"};
  return sections[(uint8_t)rule];
}

// Whether the rule is about an address on the bus, which a report of it
// names; the others are about a pin's direction or a timer.
inline bool ruleHasAddress(Rule rule) {
  return rule == Rule::LATCH_WRITE || rule == Rule::KEYBOARD_DATA || rule == Rule::BUS_WITHOUT_TEST;
}

// The Mega's ports A to L: which pins are outputs, and what their latches
// hold.
struct PortState {
  uint8_t ddr[12];
  uint8_t latch[12];

  PortState() {
    memset(ddr, 0, sizeof(ddr));
    memset(latch, 0, sizeof(latch));
  }
  bool output(char port, uint8_t bit) const {
    return ((ddr[port - 'A'] >> bit) & 1) != 0;
  }
  bool drivenLow(char port, uint8_t bit) const {
    return output(port, bit) && ((latch[port - 'A'] >> bit) & 1) == 0;
  }
  bool output(const BusLinePin& line) const {
    return output(line.port, line.bit);
  }
  bool drivenLow(const BusLinePin& line) const {
    return drivenLow(line.port, line.bit);
  }
};

// What the ports put on the bus, as the rules look at it.
struct BusView {
  uint16_t address;  // the address latches, driven or not
  uint8_t data;      // the data latches, driven or not
  bool addressDriven;
  bool dataDriven;
  bool strobesDriven;  // RAS*, CAS*, MUX, RD*, WR*, IN*, OUT*
  bool rasLow;
  bool casLow;
  bool rdLow;
  bool wrLow;
  bool testLow;
};

inline BusView busViewOf(const PortState& ports) {
  BusView view;
  view.address = 0;
  view.data = 0;
  view.addressDriven = false;
  view.dataDriven = false;
  view.strobesDriven = false;
  for (uint8_t bit = 0; bit < 16; bit++) {
    const BusLinePin& line = addressLine(bit);
    if (((ports.latch[line.port - 'A'] >> line.bit) & 1) != 0) {
      view.address = (uint16_t)(view.address | (1u << bit));
    }
    view.addressDriven = view.addressDriven || ports.output(line);
  }
  for (uint8_t bit = 0; bit < 8; bit++) {
    const BusLinePin& line = dataLine(bit);
    view.dataDriven = view.dataDriven || ports.output(line);
    if (((ports.latch[line.port - 'A'] >> line.bit) & 1) != 0) {
      view.data = (uint8_t)(view.data | (1u << bit));
    }
  }
  static const char* const strobes[] = {"RAS*", "CAS*", "MUX", "RD*", "WR*", "IN*", "OUT*"};
  for (size_t i = 0; i < sizeof(strobes) / sizeof(strobes[0]); i++) {
    view.strobesDriven = view.strobesDriven || ports.output(*busLine(strobes[i]));
  }
  view.rasLow = ports.drivenLow(*busLine("RAS*"));
  view.casLow = ports.drivenLow(*busLine("CAS*"));
  view.rdLow = ports.drivenLow(*busLine("RD*"));
  view.wrLow = ports.drivenLow(*busLine("WR*"));
  view.testLow = ports.drivenLow(*busLine("TEST*"));
  return view;
}

// Which of the rules of the ports alone they break right now. The two that
// need time or Timer 2 are judged by SharedLineWatch and RefreshTimerWatch
// below; here they are left kept.
// `testLineLow`: the level TEST* has on the cable, which a fault can hold
// high whatever the Mega's pin does. `eiWrites`: the scenario allows EI
// Writes' writes (EiWriteList.h), the data driven; how long one may last is
// LatchWriteWatch's.
inline bool isLatchWrite(const BusView& bus) {
  return bus.wrLow && bus.rasLow && bus.addressDriven && bus.address >= 0x37E0 &&
         bus.address <= 0x37FF;
}

inline void judgeRules(const PortState& ports, bool modelI, bool testLineLow,
                       bool broken[(uint8_t)Rule::COUNT], bool eiWrites = false) {
  const BusView bus = busViewOf(ports);
  broken[(uint8_t)Rule::LATCH_WRITE] =
      isLatchWrite(bus) &&
      !(eiWrites && bus.dataDriven && EiWriteList::allowed(bus.address, bus.data));
  broken[(uint8_t)Rule::KEYBOARD_DATA] = bus.dataDriven && bus.rasLow && bus.addressDriven &&
                                         bus.address >= 0x3800 && bus.address <= 0x3BFF;
  broken[(uint8_t)Rule::BUS_WITHOUT_TEST] =
      modelI && !(bus.testLow && testLineLow) &&
      (bus.addressDriven || bus.dataDriven || bus.strobesDriven);
  broken[(uint8_t)Rule::BOTH_RELAYS] = (ports.ddr[RELAY_PORT - 'A'] & RELAY_BITS) == RELAY_BITS;
  broken[(uint8_t)Rule::PIN_17_DRIVEN] = ports.output(EDGE_PIN_39);
  broken[(uint8_t)Rule::SYS_RES_DRIVEN] = ports.output(*busLine("SYS_RES*"));
  broken[(uint8_t)Rule::SHARED_LINE_HIGH] = false;
  broken[(uint8_t)Rule::GROUND_PIN_DRIVEN] =
      ports.output(GROUND_PINS[0].port, GROUND_PINS[0].bit) ||
      ports.output(GROUND_PINS[1].port, GROUND_PINS[1].bit);
  broken[(uint8_t)Rule::REFRESH_TIMER] = false;
}

// shared-line-high. Library 2.2.1 never drives INT* or WAIT* high, and the
// firmware drives them only LOW; up to library 1.4.0 begin() drove both high
// until the firmware let them go (releaseSharedLines() in BusScope.h), a
// moment of 8 us on the bench. Driven high for longer than WINDOW_CYCLES at
// a stretch is the rule broken. A stretch is judged at every
// call, and once more when it ends, so a pin let go before any other port
// write still counts for how long it was high.
class SharedLineWatch {
 public:
  static const uint64_t WINDOW_CYCLES = 16 * 100;  // 100 us of the Mega's 16 MHz

  SharedLineWatch() : since_(0) {}

  // Whether the rule is broken, `now` in the Mega's cycles.
  bool note(const PortState& ports, uint64_t now) {
    const BusLinePin& intLine = *busLine("INT*");
    const BusLinePin& waitLine = *busLine("WAIT*");
    const bool high = drivenHigh_(ports, intLine) || drivenHigh_(ports, waitLine);
    const bool overlong = since_ != 0 && now - since_ > WINDOW_CYCLES;
    if (!high) {
      since_ = 0;
    } else if (since_ == 0) {
      since_ = now != 0 ? now : 1;
    }
    return overlong;
  }

 private:
  static bool drivenHigh_(const PortState& ports, const BusLinePin& line) {
    return ports.output(line) && !ports.drivenLow(line);
  }

  uint64_t since_;  // when the stretch began; 0 when no line is high
};

// latch-write, for the writes a scenario of EI Writes allows: a write cycle
// at 37E0-37FF held for longer than WINDOW_CYCLES at a stretch breaks the
// rule even with an allowed value - a write is a strobe, and the Signal
// Generator's held write strobe must not pass for one of EI Writes'.
class LatchWriteWatch {
 public:
  static const uint64_t WINDOW_CYCLES = 16 * 20;  // 20 us of the Mega's 16 MHz

  LatchWriteWatch() : since_(0) {}

  // Whether the rule is broken, `now` in the Mega's cycles.
  bool note(const BusView& bus, uint64_t now) {
    const bool writing = isLatchWrite(bus);
    const bool overlong = since_ != 0 && now - since_ > WINDOW_CYCLES;
    if (!writing) {
      since_ = 0;
    } else if (since_ == 0) {
      since_ = now != 0 ? now : 1;
    }
    return overlong;
  }

 private:
  uint64_t since_;  // when the write began; 0 when none is on
};

// Timer 2 as it drives the refresh: the registers the rule looks at.
struct TimerState {
  uint8_t tccr2a;  // mode and output pins
  uint8_t tccr2b;  // prescaler
  uint8_t ocr2a;   // the period
};

// What setup() leaves: begin(2) sets CTC mode and prescaler 1, and setup()
// the period of 200 (docs/constraints.md, section 2).
const TimerState REFRESH_TIMER_AS_SET = {0x02, 0x01, 200};

// refresh-timer. While the harness holds the bus, Timer 2 has to be as
// setup() left it: that is when it drives the refresh. A begin(2) or an
// analogWrite on pin 10 between two holds is caught at the next one. Outside
// a hold the library and setup() set it, also after a restart.
inline bool refreshTimerChanged(bool testLow, const TimerState& timer) {
  return testLow &&
         (timer.tccr2a != REFRESH_TIMER_AS_SET.tccr2a ||
          timer.tccr2b != REFRESH_TIMER_AS_SET.tccr2b || timer.ocr2a != REFRESH_TIMER_AS_SET.ocr2a);
}

}  // namespace SimBench

#endif  // SIM_RULES_H
