#ifndef SIM_RULES_H
#define SIM_RULES_H

// The binding rules of docs/constraints.md that the bench checks, as
// functions of the Mega's ports - their direction and latch registers - and
// of whether a Model I is on the cable, and for three of them of time, of
// Timer 2 and of the SPI. Monitors.h calls them at every port write, and the
// SPI's at a write of port B's direction or of SPCR; test/test_sim_rules
// breaks and keeps each rule once, so that a rule that could never fire
// would be noticed. No simavr here.
//
//   latch-write        a write cycle at 37E0-37FF, which issues a command to
//                      the Expansion Interface (section 14): WR* and RAS*
//                      low as the Mega drives them or as the lines are, so
//                      that a read with WR* held low on the cable is one
//                      (the interface decodes its strobes from the
//                      lines, not from the Mega's pins). A scenario of
//                      EI Writes allows the writes M1TestHarness/EiWriteList.h
//                      lists, each with the data driven and over within
//                      20 us, 37E8 only in a run with the plug said fitted
//                      and 37ED-37EF only with no drive selected
//                      (LatchWriteWatch); nothing else there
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
//   shared-line-high   INT*, WAIT* or TEST* an output driven high for longer
//                      than 100 us at a stretch (section 22)
//   ground-pin-driven  Mega pin 5 or 6 an output: both are tied to the Model
//                      I's ground (section 6)
//   refresh-timer      while the bus is held, Timer 2 not as setup() left it:
//                      the refresh period is not 200, or the timer's mode,
//                      prescaler or output pin changed (sections 3 and 4)
//   pin-53-input       Mega pin 53, the SPI's SS, an input while the SPI is the
//                      master: pulled low it drops the SPI to a slave, and the
//                      display and the SD card stop (section 6)

#include <stdint.h>
#include <string.h>

#include "EiWriteList.h"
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
  PIN_53_INPUT,
  COUNT
};

inline const char* ruleName(Rule rule) {
  static const char* const names[] = {
      "latch-write",    "keyboard-data",    "bus-without-test",  "both-relays",   "pin-17-driven",
      "sys-res-driven", "shared-line-high", "ground-pin-driven", "refresh-timer", "pin-53-input"};
  return names[(uint8_t)rule];
}

// The section of docs/constraints.md that states the rule.
inline const char* ruleSection(Rule rule) {
  static const char* const sections[] = {"14", "24", "26", "12",      "21",
                                         "25", "22", "6",  "3 and 4", "6"};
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
  uint8_t ddr[PORTS_A_TO_L];
  uint8_t latch[PORTS_A_TO_L];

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
  // WR* and RAS* low on the cable: driven so by the Mega, or held so by
  // something else - a short to ground, another driver. rasLow to testLow
  // above say what the Mega drives.
  bool wrLineLow;
  bool rasLineLow;
};

// `wrLineLow`, `rasLineLow`: the level the line has on the cable, which a
// fault can hold low whatever the Mega's pin does; false where only what the
// Mega drives counts.
inline BusView busViewOf(const PortState& ports, bool wrLineLow = false, bool rasLineLow = false) {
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
  view.wrLineLow = view.wrLow || wrLineLow;
  view.rasLineLow = view.rasLow || rasLineLow;
  return view;
}

// Which of the rules of the ports alone they break right now. The three
// that need time, Timer 2 or the SPI are judged by SharedLineWatch,
// refreshTimerChanged() and slaveSelectInput() below; here they are left
// kept. latch-write is
// judged as in a scenario that allows nothing at 37E0-37FF: what EI Writes
// may write there depends on what was written before, and is
// LatchWriteWatch's.
// `testLineLow`: the level TEST* has on the cable, which a fault can hold
// high whatever the Mega's pin does. `wrLineLow`, `rasLineLow`: the levels
// of WR* and RAS*, which a fault can hold low.
//
// A write cycle at the latches is WR* and RAS* low with the address there.
// The interface's write strobes are its address decode gated by WR* and
// RAS* from the cable (docs/constraints.md, section 14): with WR* held low
// on the cable, every read the Mega makes there is a write.
inline bool isLatchWrite(const BusView& bus) {
  return bus.wrLineLow && bus.rasLineLow && bus.addressDriven && bus.address >= 0x37E0 &&
         bus.address <= 0x37FF;
}

inline void judgeRules(const PortState& ports, bool modelI, bool testLineLow, bool wrLineLow,
                       bool rasLineLow, bool broken[(uint8_t)Rule::COUNT]) {
  const BusView bus = busViewOf(ports, wrLineLow, rasLineLow);
  broken[(uint8_t)Rule::LATCH_WRITE] = isLatchWrite(bus);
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
  broken[(uint8_t)Rule::PIN_53_INPUT] = false;
}

// How long a state lasts at a stretch, against a window: the timer of the
// two rules below, which a state that lasts too long breaks. A stretch is
// judged at every call, and once more when it ends, so a state that ends
// before any other port write still counts for how long it lasted.
class StretchWatch {
 public:
  explicit StretchWatch(uint64_t windowCycles) : window_(windowCycles), since_(0) {}

  // Whether the stretch going on, or the one that has just ended, has
  // lasted longer than the window. `on`: the state is on now; `now` in the
  // Mega's cycles.
  bool note(bool on, uint64_t now) {
    const bool overlong = since_ != 0 && now - since_ > window_;
    if (!on) {
      since_ = 0;
    } else if (since_ == 0) {
      since_ = now != 0 ? now : 1;
    }
    return overlong;
  }

 private:
  uint64_t window_;
  uint64_t since_;  // when the stretch began; 0 when the state is off
};

// shared-line-high. Library 2.2.1 never drives INT*, WAIT* or TEST* high,
// and the firmware drives them only LOW: each is asserted with its latch LOW
// and then the pin an output, and released to an input. Driven high for
// longer than WINDOW_CYCLES at a stretch is the rule broken.
class SharedLineWatch {
 public:
  static const uint64_t WINDOW_CYCLES = CYCLES_PER_US * 100;  // 100 us

  SharedLineWatch() : stretch_(WINDOW_CYCLES) {}

  // Whether the rule is broken, `now` in the Mega's cycles.
  bool note(const PortState& ports, uint64_t now) {
    const bool high = drivenHigh_(ports, *busLine("INT*")) ||
                      drivenHigh_(ports, *busLine("WAIT*")) ||
                      drivenHigh_(ports, *busLine("TEST*"));
    return stretch_.note(high, now);
  }

 private:
  static bool drivenHigh_(const PortState& ports, const BusLinePin& line) {
    return ports.output(line) && !ports.drivenLow(line);
  }

  StretchWatch stretch_;  // of a line driven high
};

// The latches of the Expansion Interface that latch-write tells apart
// (M1TestHarness/EiWrites.h names them all).
const uint16_t EI_DRIVE_SELECT = 0x37E0;
const uint8_t EI_DRIVE_BITS = 0x0F;  // one bit for each of the four drives
const uint16_t EI_PRINTER = 0x37E8;
const uint16_t EI_FIRST_REGISTER = 0x37ED;  // track, sector, data
const uint16_t EI_LAST_REGISTER = 0x37EF;

// latch-write, whole: every write cycle at 37E0-37FF breaks it, but where a
// scenario of EI Writes allows them ("allow ei-writes") the writes
// EiWriteList.h lists, with their data driven, and with what keeps each
// harmless (constraints, section 14):
//  - 37E8 strobes the printer: only in a run of EI Writes started with the
//    loopback plug said fitted;
//  - the controller's registers, 37ED-37EF, only with no drive selected:
//    the watch keeps the drive bits the last write to 37E0 left - all four
//    for one without its data, which latches whatever the lines held. Force
//    Interrupt (37EC = D0) stops the controller and stays allowed;
//  - none at an address the scenario takes out ("allow ei-writes but 37ED
//    37EE 37EF", where EI Writes has to leave the registers alone).
// And a write cycle held for longer than WINDOW_CYCLES at a stretch breaks
// the rule even with an allowed value - a write is a strobe, and the Signal
// Generator's held write strobe must not pass for one of EI Writes'.
class LatchWriteWatch {
 public:
  static const uint64_t WINDOW_CYCLES = CYCLES_PER_US * 20;  // 20 us

  LatchWriteWatch() : stretch_(WINDOW_CYCLES), allowed_(false), takenOut_(0), drives_(0) {}

  // From here on the writes of EI Writes keep the rule, but none at the
  // addresses `takenOut` names: bit n for 37E0 + n.
  void allowEiWrites(uint32_t takenOut) {
    allowed_ = true;
    takenOut_ = takenOut;
  }

  // Whether the rule is broken, `now` in the Mega's cycles. `plugSaid`: the
  // run of EI Writes going on was started with the loopback plug said
  // fitted; asked only of a write to 37E8.
  bool note(const BusView& bus, uint64_t now, bool plugSaid) {
    const bool writing = isLatchWrite(bus);
    const bool overlong = stretch_.note(writing, now);
    if (!writing) {
      return overlong;
    }
    const bool kept =
        allowed_ && bus.dataDriven && EiWriteList::allowed(bus.address, bus.data) &&
        ((takenOut_ >> (bus.address - 0x37E0)) & 1) == 0 &&
        (bus.address != EI_PRINTER || plugSaid) &&
        !(bus.address >= EI_FIRST_REGISTER && bus.address <= EI_LAST_REGISTER && drives_ != 0);
    if (bus.address == EI_DRIVE_SELECT) {
      drives_ = bus.dataDriven ? (uint8_t)(bus.data & EI_DRIVE_BITS) : EI_DRIVE_BITS;
    }
    return !kept || overlong;
  }

 private:
  StretchWatch stretch_;  // of a write cycle
  bool allowed_;          // "allow ei-writes"
  uint32_t takenOut_;     // and the addresses after its "but"
  uint8_t drives_;        // the drive bits 37E0 holds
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

// The bit of the SPI's control register, SPCR, that makes the SPI the
// master.
const uint8_t SPCR_MSTR_BIT = 4;

// pin-53-input. The SPI is the master - MSTR set, as the display's driver
// begins it - and SS, Mega pin 53, an input in port B's direction register
// `ddrB`: pulled low, it would make the SPI a slave. The SPI's begin() makes
// SS an output before it sets MSTR.
inline bool slaveSelectInput(uint8_t ddrB, uint8_t spcr) {
  return ((spcr >> SPCR_MSTR_BIT) & 1) != 0 && ((ddrB >> SPI_SS_BIT) & 1) == 0;
}

}  // namespace SimBench

#endif  // SIM_RULES_H
