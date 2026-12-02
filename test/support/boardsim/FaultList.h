#ifndef BOARDSIM_FAULT_LIST_H
#define BOARDSIM_FAULT_LIST_H

// Every fault a machine of the board model can hold, in a fixed order:
//
//   every pin of every simulated part: held low, held high and - for a pin
//     the part drives - open. (An input of TTL that is open reads high, like
//     one that is held high: that is one fault, not two.) For a pin the part
//     only reads, "held" is what its own gate sees.
//   every input of every simulated part shorted inside its chip, to ground
//     and to +5 V: the whole line is held then, for every part on it. Not
//     for an input on a rail, where that is a short of the supply.
//   every input of a CMOS part open: it floats, and may read either level.
//     The model cannot say which, and changes nothing for it; it is listed
//     so that no probe clears the part of it (scripts/diagnosis/
//     gen_dictionary.py).
//   every simulated part out of its socket
//   every resistor that pulls a net up or down, open
//   every pair of a strapping block and every key, the other way round from
//     how the board is built: a strap missing or wrong, a key that sticks
//   every signal of the connector the harness's cable is on, shorted to
//     ground and to +5 V
//
// The first of the list is no fault at all. scripts/diagnosis runs the
// probes against each of them, and test_diagnosis against a sample.
//
// The machine is a ModelIMachine - with an Expansion Interface on its
// connector or without - or an EiMachine: the functions here are templates
// over it, and the few things that differ are in cableOf() and kindOf().
// With both boards the interface's bus connector is the main board's
// expansion connector, wire for wire: its signals are listed once.

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <vector>

#include "ModelIMachine.h"

namespace BoardSim {

enum class FaultKind {
  NONE,
  PIN_LOW,
  PIN_HIGH,
  PIN_OPEN,
  INPUT_HOLDS_LOW,
  INPUT_HOLDS_HIGH,
  INPUT_FLOATS,
  REMOVED,
  PULL_OPEN,
  LINK,
  CONNECTOR_LOW,
  CONNECTOR_HIGH
};

struct Fault {
  FaultKind kind;
  int part;       // or, for a connector fault, the connector's pin
  uint8_t which;  // the part's pin, or the link's pair
  bool closed;    // LINK: what the link is made to be
};

// The boards as FaultDictionary::Board numbers them.
static const char* const BOARD_NAMES[] = {"main", "keyboard", "ei"};

// The connector a machine has the harness's cable on: the board it is on,
// its reference, which board of BOARD_NAMES that is, and what to call it.
struct Cable {
  uint8_t board;
  const char* connector;
  uint8_t kind;
  const char* value;
};

inline Cable cableOf(const ModelIMachine& machine) {
  const Cable cable = {machine.main, "J4", 0, "expansion connector"};
  return cable;
}

inline Cable cableOf(const EiMachine& machine) {
  const Cable cable = {machine.ei, "J2", 2, "bus connector"};
  return cable;
}

// Which board of BOARD_NAMES a board of the machine is.
inline uint8_t kindOf(const ModelIMachine& machine, uint8_t board) {
  return (uint8_t)(board == machine.main ? 0 : (board == machine.keyboard ? 1 : 2));
}

inline uint8_t kindOf(const EiMachine&, uint8_t) {
  return 2;
}

// The signals of the expansion connector, by pin.
inline const char* connectorSignal(uint8_t pin) {
  static const char* const names[41] = {
      "",      "RAS*",  "SYS_RES*", "CAS*",     "A10", "A12", "A13", "A15", "",    "A11", "A14",
      "A8",    "OUT*",  "WR*",      "INT_ACK*", "RD*", "MUX", "A9",  "D4",  "IN*", "D7",  "INT*",
      "D1",    "TEST*", "D6",       "A0",       "D3",  "A1",  "D5",  "",    "D0",  "A4",  "D2",
      "WAIT*", "A3",    "A5",       "A7",       "",    "A6",  "",    "A2"};
  return names[pin];
}

// Whether a part is CMOS, by its type: 74C00, 4049B, 4518. An open input of
// TTL reads high; one of CMOS floats.
inline bool isCmos(const char* value) {
  const bool series4000 = value[0] == '4' && (value[1] == '0' || value[1] == '5') &&
                          value[2] >= '0' && value[2] <= '9' && value[3] >= '0' && value[3] <= '9';
  return strncmp(value, "74C", 3) == 0 || series4000;
}

template <typename Machine>
std::vector<Fault> allFaults(Machine& machine) {
  std::vector<Fault> faults;
  const Fault none = {FaultKind::NONE, -1, 0, false};
  faults.push_back(none);
  const BoardSim::Board& board = machine.board;
  for (int part = 0; part < (int)board.partCount(); part++) {
    if (!board.partDef(part).simulated) {
      continue;
    }
    const bool cmos = isCmos(board.partDef(part).value);
    const std::vector<BoardSim::Board::PartPin> pins = board.pinsOf(part);
    for (size_t i = 0; i < pins.size(); i++) {
      const Fault low = {FaultKind::PIN_LOW, part, pins[i].number, false};
      const Fault high = {FaultKind::PIN_HIGH, part, pins[i].number, false};
      faults.push_back(low);
      faults.push_back(high);
      if (pins[i].output) {
        const Fault open = {FaultKind::PIN_OPEN, part, pins[i].number, false};
        faults.push_back(open);
        continue;
      }
      if ((board.netFlags(pins[i].net) & (NET_LOW | NET_HIGH)) == 0) {
        const Fault holdsLow = {FaultKind::INPUT_HOLDS_LOW, part, pins[i].number, false};
        const Fault holdsHigh = {FaultKind::INPUT_HOLDS_HIGH, part, pins[i].number, false};
        faults.push_back(holdsLow);
        faults.push_back(holdsHigh);
      }
      if (cmos) {
        const Fault floats = {FaultKind::INPUT_FLOATS, part, pins[i].number, false};
        faults.push_back(floats);
      }
    }
    if (!pins.empty()) {
      const Fault removed = {FaultKind::REMOVED, part, 0, false};
      faults.push_back(removed);
    }
    const std::vector<BoardSim::Board::PartPull> pulls = board.pullsOf(part);
    for (size_t i = 0; i < pulls.size(); i++) {
      const Fault open = {FaultKind::PULL_OPEN, part, pulls[i].pin, false};
      faults.push_back(open);
    }
    const std::vector<BoardSim::Board::PartLink> links = board.linksOf(part);
    for (size_t i = 0; i < links.size(); i++) {
      // A series resistor (pair 0 of a part that is no switch) stays a wire.
      const bool isSwitch = !links[i].closed;
      const bool isStrap = links[i].pair != 0 || links.size() > 1;
      if (isSwitch || isStrap) {
        const Fault link = {FaultKind::LINK, part, links[i].pair, !links[i].closed};
        faults.push_back(link);
      }
    }
  }
  const Cable cable = cableOf(machine);
  for (uint8_t pin = 1; pin <= 40; pin++) {
    // A signal the board does not have on its connector is no fault of it.
    if (connectorSignal(pin)[0] != '\0' &&
        board.connectorNet(cable.board, cable.connector, pin) != 0) {
      const Fault low = {FaultKind::CONNECTOR_LOW, pin, 0, false};
      const Fault high = {FaultKind::CONNECTOR_HIGH, pin, 0, false};
      faults.push_back(low);
      faults.push_back(high);
    }
  }
  return faults;
}

template <typename Machine>
void apply(Machine& machine, const Fault& fault) {
  BoardSim::Board& board = machine.board;
  switch (fault.kind) {
    case FaultKind::PIN_LOW:
      board.faultPin(fault.part, fault.which, PinFault::STUCK_LOW);
      break;
    case FaultKind::PIN_HIGH:
      board.faultPin(fault.part, fault.which, PinFault::STUCK_HIGH);
      break;
    case FaultKind::PIN_OPEN:
      board.faultPin(fault.part, fault.which, PinFault::OPEN);
      break;
    case FaultKind::INPUT_HOLDS_LOW:
    case FaultKind::INPUT_HOLDS_HIGH:
      board.stickNet(board.pinNet(fault.part, fault.which),
                     fault.kind == FaultKind::INPUT_HOLDS_LOW ? BoardSim::L0 : BoardSim::L1);
      break;
    case FaultKind::INPUT_FLOATS:
      break;  // what it reads, the model cannot say
    case FaultKind::REMOVED:
      board.removePart(fault.part);
      break;
    case FaultKind::PULL_OPEN:
      board.openPull(fault.part, fault.which);
      break;
    case FaultKind::LINK:
      board.setLink(fault.part, fault.which, fault.closed);
      break;
    case FaultKind::CONNECTOR_LOW:
    case FaultKind::CONNECTOR_HIGH:
      board.stickNet(board.connectorNet(cableOf(machine).board, cableOf(machine).connector,
                                        (uint8_t)fault.part),
                     fault.kind == FaultKind::CONNECTOR_LOW ? BoardSim::L0 : BoardSim::L1);
      break;
    case FaultKind::NONE:
      break;
  }
}

// A fault in words: the board, the part, its value, and what is wrong with
// it. Each field is written with its own size.
struct FaultText {
  char board[16];
  char part[16];
  char value[48];
  char what[48];
};

template <typename Machine>
void describe(const Machine& machine, const Fault& fault, FaultText& text) {
  if (fault.kind == FaultKind::NONE) {
    snprintf(text.board, sizeof(text.board), "-");
    snprintf(text.part, sizeof(text.part), "-");
    snprintf(text.value, sizeof(text.value), "-");
    snprintf(text.what, sizeof(text.what), "none");
    return;
  }
  if (fault.kind == FaultKind::CONNECTOR_LOW || fault.kind == FaultKind::CONNECTOR_HIGH) {
    snprintf(text.board, sizeof(text.board), "%s", BOARD_NAMES[cableOf(machine).kind]);
    snprintf(text.part, sizeof(text.part), "%s", cableOf(machine).connector);
    snprintf(text.value, sizeof(text.value), "%s", cableOf(machine).value);
    snprintf(text.what, sizeof(text.what), "%s shorted %s", connectorSignal((uint8_t)fault.part),
             fault.kind == FaultKind::CONNECTOR_LOW ? "low" : "high");
    return;
  }
  const BoardSim::PartDef& def = machine.board.partDef(fault.part);
  snprintf(text.board, sizeof(text.board), "%s",
           BOARD_NAMES[kindOf(machine, machine.board.boardOf(fault.part))]);
  snprintf(text.part, sizeof(text.part), "%s", def.ref);
  snprintf(text.value, sizeof(text.value), "%s", def.value[0] != '\0' ? def.value : "-");
  switch (fault.kind) {
    case FaultKind::PIN_LOW:
      snprintf(text.what, sizeof(text.what), "pin %u low", fault.which);
      break;
    case FaultKind::PIN_HIGH:
      snprintf(text.what, sizeof(text.what), "pin %u high", fault.which);
      break;
    case FaultKind::PIN_OPEN:
      snprintf(text.what, sizeof(text.what), "pin %u open", fault.which);
      break;
    case FaultKind::INPUT_HOLDS_LOW:
      snprintf(text.what, sizeof(text.what), "pin %u holds its line low", fault.which);
      break;
    case FaultKind::INPUT_HOLDS_HIGH:
      snprintf(text.what, sizeof(text.what), "pin %u holds its line high", fault.which);
      break;
    case FaultKind::INPUT_FLOATS:
      snprintf(text.what, sizeof(text.what), "pin %u floats", fault.which);
      break;
    case FaultKind::REMOVED:
      snprintf(text.what, sizeof(text.what), "removed");
      break;
    case FaultKind::PULL_OPEN: {
      // "pull-up open" for a resistor of its own, by its pin in a pack.
      const std::vector<BoardSim::Board::PartPull> pulls = machine.board.pullsOf(fault.part);
      bool up = true;
      for (size_t i = 0; i < pulls.size(); i++) {
        up = pulls[i].pin == fault.which ? pulls[i].up : up;
      }
      if (pulls.size() == 1) {
        snprintf(text.what, sizeof(text.what), "pull-%s open", up ? "up" : "down");
      } else {
        snprintf(text.what, sizeof(text.what), "pin %u pull-%s open", fault.which,
                 up ? "up" : "down");
      }
      break;
    }
    default:
      if (fault.which == 0) {
        snprintf(text.what, sizeof(text.what), fault.closed ? "closed" : "open");
      } else {
        snprintf(text.what, sizeof(text.what), "pair %u %s", fault.which,
                 fault.closed ? "closed" : "open");
      }
      break;
  }
}

}  // namespace BoardSim

#endif  // BOARDSIM_FAULT_LIST_H
