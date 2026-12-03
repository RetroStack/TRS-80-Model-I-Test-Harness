#ifndef BOARDSIM_PROBE_RUN_H
#define BOARDSIM_PROBE_RUN_H

// Every probe of Probes.h on a machine of the board model: what the firmware
// would find out about it, as a set of probes that ran and a set that failed.
//
// The quick probes and the bus check's verdict on each line are the
// firmware's own code (Probes.h, BusLineCheck.h). Two things are written
// here, because the firmware has them in a screen and in the library:
//
//   TEST*           as BusCheckConsole.cpp asks it: read before it is
//                   driven, then held with the raw call; and the probes the
//                   line checks' results are noted as (ProbeEvidence.h, which
//                   the screen uses, is not a source of the tables)
//   the ROM areas   the library's sum of an area's bytes, compared here with
//                   the sum the model's ROMs give when nothing is wrong
//
// The simulated bench runs the real ones on the same models and has to
// report what this reports (sim/scenarios).
//
// An Expansion Interface alone is asked differently (runEiProbes): the bus
// check as Target::busCheckPlan has it for that target, then the checks of
// EiChecks.h, which are the firmware's own code as well.

#include <stdint.h>

#include "BusLineCheck.h"
#include "EiChecks.h"
#include "ModelIMachine.h"
#include "Probes.h"
#include "Target.h"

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
  void pull(uint8_t value) {
    bus.pull(value);
  }
  SimBus& bus;
};

// The io of EiChecks.h on a machine with an Expansion Interface. Time
// passes when it pauses, and only then: a bus cycle takes none.
template <typename Machine>
struct EiIo {
  explicit EiIo(Machine& theMachine) : machine(theMachine), now(0) {}
  uint8_t read(uint16_t address) {
    return machine.bus.readMemory(address);
  }
  void write(uint16_t address, uint8_t value) {
    machine.bus.writeMemory(address, value);
  }
  void pull(uint8_t value) {
    machine.bus.pull(value);
  }
  void pause(uint32_t ms) {
    machine.run(ms * 1000);
    now += ms;
  }
  uint32_t millis() const {
    return now;
  }
  // INT* with the harness's own pull-up on.
  bool intLow() {
    machine.bus.configLine(BusLine::INT, false);
    machine.bus.writeLine(BusLine::INT, true);
    return !machine.bus.readLine(BusLine::INT);
  }
  Machine& machine;
  uint32_t now;
};

// The harness's pins on the model, as BusCheckConsole's MegaPins drives the
// Mega's: level before direction, direction before level, one line at a
// time. The line checks of BusLineCheck.h run on them.
struct LinePins {
  explicit LinePins(SimBus& simBus) : bus(simBus) {}

  // ControlLine's order, as the model names the lines.
  static BusLine lineOf(uint8_t line) {
    static const BusLine LINES[ControlLines::COUNT] = {
        BusLine::RAS,     BusLine::MUX, BusLine::CAS,  BusLine::RD,
        BusLine::WR,      BusLine::IN,  BusLine::OUT,  BusLine::SYS_RES,
        BusLine::INT_ACK, BusLine::INT, BusLine::TEST, BusLine::WAIT};
    return LINES[line];
  }

  bool dataReadsHigh(uint8_t line) {
    return ((bus.readDataBus() >> line) & 1) != 0;
  }
  bool addressReadsHigh(uint8_t line) {
    return ((bus.readAddressBus() >> line) & 1) != 0;
  }
  bool controlReadsHigh(uint8_t line) {
    return bus.readLine(lineOf(line));
  }
  bool controlReadsLow(uint8_t line) {
    return !bus.readLine(lineOf(line));
  }
  bool dataLowWhenDriven(uint8_t line) {
    const uint8_t mask = (uint8_t)(1 << line);
    bus.writeDataBus(mask);
    bus.configDataPins(mask);
    const bool low = (bus.readDataBus() & mask) == 0;
    floatDataBus();
    return low;
  }
  bool addressLowWhenDriven(uint8_t line) {
    const uint16_t mask = (uint16_t)(1U << line);
    bus.writeAddressBus(mask);
    bus.configAddressPins(mask);
    const bool low = (bus.readAddressBus() & mask) == 0;
    floatAddressBus();
    return low;
  }
  bool controlLowWhenDriven(uint8_t line) {
    bus.writeLine(lineOf(line), true);
    bus.configLine(lineOf(line), true);
    const bool low = !bus.readLine(lineOf(line));
    release((ControlLine)line);
    return low;
  }
  void floatDataBus() {
    bus.configDataPins(0x00);
    bus.writeDataBus(0x00);
  }
  void floatAddressBus() {
    bus.configAddressPins(0x0000);
    bus.writeAddressBus(0x0000);
  }
  void release(ControlLine line) {
    bus.configLine(lineOf((uint8_t)line), false);
    bus.writeLine(lineOf((uint8_t)line), false);
  }
  void releaseBusControl() {
    for (uint8_t i = 0; i < ControlLines::BUS_CONTROL_COUNT; i++) {
      release((ControlLine)i);
    }
  }
  void releaseWithPullUp(ControlLine line, bool on) {
    release(line);
    if (on) {
      bus.writeLine(lineOf((uint8_t)line), true);
    }
  }
  void releaseDrivenControlLines() {
    releaseBusControl();
    release(ControlLine::INT);
    release(ControlLine::WAIT);
  }
  void pause(uint16_t) {}

  SimBus& bus;
};

// The bus check. The bus must not be held: this takes TEST* itself, as the
// bus check does, and gives it back. Returns false when TEST* is held low by
// something else, or does not go low when the harness drives it: the bus
// check stops there.
//
// plan: what the bus check leaves out, and reads with the harness's own
// pull-ups, where there is no main board.
// interfaceAsks: an Expansion Interface is on the bus. Its clock has INT*
// low whenever nobody has answered it, which while the bus is checked is
// most of the time: low is not a finding then, and the firmware does not
// keep it as one (ProbeEvidence::ofBusCheck).
inline bool probeBusLines(SimBus& bus, Probes::Findings& findings, const Target::BusCheckPlan& plan,
                          bool interfaceAsks) {
  // The bus check takes the pins from the library first (enterLowLevelMode()).
  bus.end();
  bus.configLine(BusLine::TEST, false);
  // With a main board no pull-up: the line, not the Mega.
  bus.writeLine(BusLine::TEST, plan.sharedPullUps);
  const bool testFree = bus.readLine(BusLine::TEST);
  findings.note(Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_LOW), testFree);
  if (!testFree) {
    return false;
  }
  if (plan.resetButton) {
    findings.note(Probes::id(Probes::OTHER_LINE, Probes::SYS_RES_NOT_LOW),
                  bus.readLine(BusLine::SYS_RES));
  }

  bus.writeLine(BusLine::TEST, false);
  bus.configLine(BusLine::TEST, true);
  if (bus.readLine(BusLine::TEST)) {
    // The pin does not go low: the Z80 was not asked for its bus, and the
    // bus check stops here as well, and lets the pin go: an input, then its
    // pull-up.
    findings.note(Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_HIGH), false);
    bus.configLine(BusLine::TEST, false);
    bus.writeLine(BusLine::TEST, true);
    return false;
  }

  // The firmware's line checks, and the probes their results are.
  LinePins pins(bus);
  const BusLineCheck::StuckLines data = BusLineCheck::dataBus(pins);
  const BusLineCheck::StuckLines address = BusLineCheck::addressBus(pins);
  const BusLineCheck::ControlResult control = BusLineCheck::controlBus(pins, plan);
  findings.noteBits(Probes::DATA_NOT_HIGH, 0, 0xFF, (uint8_t)data.stuckHigh);
  findings.noteBits(Probes::DATA_NOT_LOW, 0, 0xFF, (uint8_t)data.stuckLow);
  findings.noteBits(Probes::ADDRESS_NOT_HIGH, 0, 0xFF, (uint8_t)address.stuckHigh);
  findings.noteBits(Probes::ADDRESS_NOT_HIGH, 8, 0xFF, (uint8_t)(address.stuckHigh >> 8));
  findings.noteBits(Probes::ADDRESS_NOT_LOW, 0, 0xFF, (uint8_t)address.stuckLow);
  findings.noteBits(Probes::ADDRESS_NOT_LOW, 8, 0xFF, (uint8_t)(address.stuckLow >> 8));
  const uint8_t busControl = (uint8_t)((1 << ControlLines::BUS_CONTROL_COUNT) - 1);
  findings.noteBits(Probes::CONTROL_NOT_HIGH, 0, busControl, (uint8_t)control.lines.stuckHigh);
  findings.noteBits(Probes::CONTROL_NOT_LOW, 0, busControl, (uint8_t)control.lines.stuckLow);
  findings.note(Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_HIGH),
                (control.lines.stuckHigh & ControlLines::maskOf(ControlLine::TEST)) == 0);
  findings.note(Probes::id(Probes::OTHER_LINE, Probes::WAIT_NOT_LOW),
                (control.lines.stuckLow & ControlLines::maskOf(ControlLine::WAIT)) == 0);
  if (plan.judgeIntAck) {
    findings.note(Probes::id(Probes::OTHER_LINE, Probes::INT_ACK_NOT_LOW), !control.intAckLow);
  }
  if (!control.intLow || !interfaceAsks) {
    findings.note(Probes::id(Probes::OTHER_LINE, Probes::INT_NOT_LOW), !control.intLow);
  }

  // Back to where the firmware is between two takeovers.
  bus.begin();
  bus.releaseSharedLines();
  if (plan.sharedPullUps) {
    bus.writeLine(BusLine::INT, true);
  }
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
// eiCheck: the clock of the Expansion Interface on its cable is asked too.
inline Probes::Findings runProbes(ModelIMachine& machine, uint8_t banks = 1, bool eiCheck = false) {
  Probes::Findings findings;
  findings.clear();
  machine.bus.releaseBus();
  if (!probeBusLines(machine.bus, findings, Target::busCheckPlan(Target::Kind::MODEL_I), eiCheck) ||
      !machine.bus.takeBus()) {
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
  if (eiCheck) {
    EiIo<ModelIMachine> io(machine);
    EiChecks::Clock clock;
    EiChecks::checkClock(io, clock);
    EiChecks::note(clock, findings);
  }
  return findings;
}

// Every probe an Expansion Interface alone can be asked: the bus check as
// it runs for that target, the clock and its interrupt, and both banks of
// RAM.
//
// The banks are asked here whether they answer or not. The firmware's EI
// Check leaves a bank alone where no memory answers (EiChecks::checkBank):
// it cannot know whether one is fitted. The RAM test, which the operator
// starts, does ask - so what a fault does to a bank that is fitted belongs
// in the table. A probe the firmware did not ask clears nothing and
// suspects nothing.
inline Probes::Findings runEiProbes(EiMachine& machine) {
  Probes::Findings findings;
  findings.clear();
  machine.bus.releaseBus();
  if (!probeBusLines(machine.bus, findings, Target::busCheckPlan(Target::Kind::EI_ALONE), true) ||
      !machine.bus.takeBus()) {
    return findings;
  }
  EiIo<EiMachine> io(machine);
  EiChecks::Clock clock;
  EiChecks::checkClock(io, clock);
  EiChecks::note(clock, findings);
  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    Probes::probeDram(io, (uint8_t)(EiChecks::FIRST_BANK + bank), findings);
  }
  return findings;
}

}  // namespace BoardSim

#endif  // BOARDSIM_PROBE_RUN_H
