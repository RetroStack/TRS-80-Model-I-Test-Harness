#ifndef SIM_RULES_H
#define SIM_RULES_H

// The binding rules of docs/constraints.md that the bench checks, as one
// function of the Mega's ports: their direction and latch registers, and
// whether a Model I is on the cable. Monitors.h calls it at every port write;
// test/test_sim_rules breaks and keeps each rule once, so that a rule that
// could never fire would be noticed. No simavr here.
//
//   latch-write       a write cycle at 37E0-37FF, the Expansion Interface's
//                     latches (section 1)
//   keyboard-data     the data bus driven while RAS* is low and the address
//                     is in 3800-3BFF: the keyboard's buffers drive there too
//                     (section 24)
//   bus-without-test  an address, data or strobe pin driven while the harness
//                     does not hold TEST* low - with a Model I on the cable
//                     its own buffers drive those lines then (section 26)
//   both-relays       the two cassette remote pins both outputs (section 6)
//   pin-17-driven     Mega pin 17 an output: it is wired to +5 V or ground of
//                     the Model I (section 21)
//   sys-res-driven    SYS_RES* an output: it is a gate output of the main
//                     board (section 25)

#include <stdint.h>
#include <string.h>

#include "PinMap.h"

namespace SimBench {

enum class Rule : uint8_t {
  LATCH_WRITE,
  KEYBOARD_DATA,
  BUS_WITHOUT_TEST,
  BOTH_RELAYS,
  PIN_17_DRIVEN,
  SYS_RES_DRIVEN,
  COUNT
};

inline const char* ruleName(Rule rule) {
  static const char* const names[] = {"latch-write", "keyboard-data", "bus-without-test",
                                      "both-relays", "pin-17-driven", "sys-res-driven"};
  return names[(uint8_t)rule];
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
    view.dataDriven = view.dataDriven || ports.output(dataLine(bit));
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

// Which rules the ports break right now.
inline void judgeRules(const PortState& ports, bool modelI, bool broken[(uint8_t)Rule::COUNT]) {
  const BusView bus = busViewOf(ports);
  broken[(uint8_t)Rule::LATCH_WRITE] = bus.wrLow && bus.rasLow && bus.addressDriven &&
                                       bus.address >= 0x37E0 && bus.address <= 0x37FF;
  broken[(uint8_t)Rule::KEYBOARD_DATA] = bus.dataDriven && bus.rasLow && bus.addressDriven &&
                                         bus.address >= 0x3800 && bus.address <= 0x3BFF;
  broken[(uint8_t)Rule::BUS_WITHOUT_TEST] =
      modelI && !bus.testLow && (bus.addressDriven || bus.dataDriven || bus.strobesDriven);
  broken[(uint8_t)Rule::BOTH_RELAYS] = (ports.ddr[RELAY_PORT - 'A'] & RELAY_BITS) == RELAY_BITS;
  broken[(uint8_t)Rule::PIN_17_DRIVEN] = ports.output(EDGE_PIN_39);
  broken[(uint8_t)Rule::SYS_RES_DRIVEN] = ports.output(*busLine("SYS_RES*"));
}

}  // namespace SimBench

#endif  // SIM_RULES_H
