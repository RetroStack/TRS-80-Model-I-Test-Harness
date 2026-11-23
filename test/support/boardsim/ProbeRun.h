#ifndef BOARDSIM_PROBE_RUN_H
#define BOARDSIM_PROBE_RUN_H

// Every probe of Probes.h on a machine of the board model: what the firmware
// would find out about it, as a set of probes that ran and a set that failed.
//
// The quick probes are the firmware's own code (Probes.h). Two things are
// not, because the firmware has them in screens and in the library, and they
// are written here a second time, step for step:
//
//   the bus check   as DiagnosticConsole.cpp does it: TEST* read before it
//                   is driven, then held with the raw call; the lines the
//                   harness shares or only reads; each bus let go with its
//                   pull-ups off and read (a line that reads high is held
//                   high), then one line at a time driven high for a moment
//                   and read back (a line that reads low is held low)
//   the ROM areas   the library's sum of an area's bytes, compared here with
//                   the sum the model's ROMs give when nothing is wrong
//
// The simulated bench runs the real ones on the same models and has to
// report what this reports (sim/scenarios).

#include <stdint.h>

#include "ModelIMachine.h"
#include "Probes.h"

namespace BoardSim {

// The bus of Probes.h on the harness's pins.
struct ProbeBus {
  explicit ProbeBus(SimBus& simBus) : bus(simBus) {}
  uint8_t read(uint16_t address) {
    return bus.readMemory(address);
  }
  void write(uint16_t address, uint8_t value) {
    bus.writeMemory(address, value);
  }
  uint8_t in(uint8_t port) {
    return bus.readIO(port);
  }
  void out(uint8_t port, uint8_t value) {
    bus.writeIO(port, value);
  }
  // As the firmware does it: the value driven for a moment, then let go
  // with the pull-ups of its 1 bits. The model keeps no charge; what the
  // moment of driving shows here is whether anything else drives the bus
  // between two cycles, which counts as a contention.
  void pull(uint8_t value) {
    bus.writeDataBus(value);
    bus.configDataBus(true);
    bus.configDataBus(false);
  }
  SimBus& bus;
};

// The bus check's stuck-line tests. The bus must not be held: this takes
// TEST* itself, as the bus check does, and gives it back. Returns false
// when TEST* is held low by something else, or does not go low when the
// harness drives it: the bus check stops there.
inline bool probeBusLines(SimBus& bus, Probes::Findings& findings) {
  static const BusLine control[7] = {BusLine::RAS, BusLine::MUX, BusLine::CAS, BusLine::RD,
                                     BusLine::WR,  BusLine::IN,  BusLine::OUT};
  bus.configLine(BusLine::TEST, false);
  bus.writeLine(BusLine::TEST, false);  // no pull-up: the line, not the Mega
  const bool testFree = bus.readLine(BusLine::TEST);
  findings.note(Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_LOW), testFree);
  if (!testFree) {
    return false;
  }
  findings.note(Probes::id(Probes::OTHER_LINE, Probes::SYS_RES_NOT_LOW),
                bus.readLine(BusLine::SYS_RES));

  bus.writeLine(BusLine::TEST, false);
  bus.configLine(BusLine::TEST, true);
  const bool testFollows = !bus.readLine(BusLine::TEST);
  findings.note(Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_HIGH), testFollows);
  if (!testFollows) {
    // The pin does not go low: the Z80 was not asked for its bus, and the
    // bus check stops here as well.
    bus.writeLine(BusLine::TEST, true);
    return false;
  }

  // INT* and WAIT* let go, as ControlLines::release() does; INTAK* is only
  // ever read.
  bus.configLine(BusLine::INT, false);
  bus.writeLine(BusLine::INT, false);
  findings.note(Probes::id(Probes::OTHER_LINE, Probes::INT_NOT_LOW), bus.readLine(BusLine::INT));
  bus.configLine(BusLine::WAIT, false);
  bus.writeLine(BusLine::WAIT, false);
  findings.note(Probes::id(Probes::OTHER_LINE, Probes::WAIT_NOT_LOW), bus.readLine(BusLine::WAIT));
  findings.note(Probes::id(Probes::OTHER_LINE, Probes::INT_ACK_NOT_LOW),
                bus.readLine(BusLine::INT_ACK));

  // Held high: every line let go, pull-ups off.
  bus.configDataPins(0x00);
  bus.writeDataBus(0x00);
  bus.configAddressPins(0x0000);
  bus.writeAddressBus(0x0000);
  for (uint8_t i = 0; i < 7; i++) {
    bus.configLine(control[i], false);
    bus.writeLine(control[i], false);
  }
  const uint8_t dataHigh = bus.readDataBus();
  const uint16_t addressHigh = bus.readAddressBus();
  for (uint8_t i = 0; i < 8; i++) {
    findings.note(Probes::id(Probes::DATA_NOT_HIGH, i), ((dataHigh >> i) & 1) == 0);
  }
  for (uint8_t i = 0; i < 16; i++) {
    findings.note(Probes::id(Probes::ADDRESS_NOT_HIGH, i), ((addressHigh >> i) & 1) == 0);
  }
  for (uint8_t i = 0; i < 7; i++) {
    findings.note(Probes::id(Probes::CONTROL_NOT_HIGH, i), !bus.readLine(control[i]));
  }

  // Held low: one line at a time driven high and read back.
  for (uint8_t i = 0; i < 8; i++) {
    bus.writeDataBus((uint8_t)(1 << i));
    bus.configDataPins((uint8_t)(1 << i));
    findings.note(Probes::id(Probes::DATA_NOT_LOW, i), ((bus.readDataBus() >> i) & 1) != 0);
    bus.configDataPins(0x00);
    bus.writeDataBus(0x00);
  }
  for (uint8_t i = 0; i < 16; i++) {
    bus.writeAddressBus((uint16_t)(1U << i));
    bus.configAddressPins((uint16_t)(1U << i));
    findings.note(Probes::id(Probes::ADDRESS_NOT_LOW, i), ((bus.readAddressBus() >> i) & 1) != 0);
    bus.configAddressPins(0x0000);
    bus.writeAddressBus(0x0000);
  }
  for (uint8_t i = 0; i < 7; i++) {
    bus.writeLine(control[i], true);
    bus.configLine(control[i], true);
    findings.note(Probes::id(Probes::CONTROL_NOT_LOW, i), bus.readLine(control[i]));
    bus.configLine(control[i], false);
    bus.writeLine(control[i], false);
  }

  // Back to where the firmware is between two takeovers.
  bus.begin();
  bus.releaseSharedLines();
  return true;
}

// The sum of a ROM area as the library makes it: 4K of bytes, modulo 65536.
inline uint16_t romAreaSum(SimBus& bus, uint8_t area) {
  uint16_t sum = 0;
  for (uint16_t i = 0; i < 0x1000; i++) {
    sum = (uint16_t)(sum + bus.readMemory((uint16_t)(area * 0x1000 + i)));
  }
  return sum;
}

// Every probe there is, in the order the firmware meets them: the bus check
// first, without the bus; then, holding it, the ROM and the quick probes.
// banks: how many 16K banks of DRAM the machine has.
inline Probes::Findings runProbes(ModelIMachine& machine, uint8_t banks = 1) {
  Probes::Findings findings;
  findings.clear();
  machine.bus.releaseBus();
  if (!probeBusLines(machine.bus, findings) || !machine.bus.takeBus()) {
    return findings;  // TEST* is held by something: nothing more can be asked
  }
  for (uint8_t area = 0; area < 3; area++) {
    uint16_t expected = 0;
    for (uint16_t i = 0; i < 0x1000; i++) {
      expected = (uint16_t)(expected + machine.romAt((uint16_t)(area * 0x1000 + i)));
    }
    findings.note(Probes::id(Probes::ROM_AREA, area), romAreaSum(machine.bus, area) == expected);
  }
  ProbeBus bus(machine.bus);
  Probes::probeDecoding(bus, findings);
  Probes::probeVideoRam(bus, false, findings);
  for (uint8_t bank = 0; bank < banks; bank++) {
    Probes::probeDram(bus, bank, findings);
  }
  Probes::probeModePort(bus, findings);
  Probes::probeKeyboardAtRest(bus, findings);
  return findings;
}

}  // namespace BoardSim

#endif  // BOARDSIM_PROBE_RUN_H
