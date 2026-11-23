// Every fault the board model can hold, and what each one does to every
// probe: the raw material of the fault dictionary.
//
//   faults <machine> <of> <which>
//
// machine: "revg" - the Rev G main board with its keyboard.
// Runs the faults whose number modulo <of> is <which>, so that several of
// these can share the work, and prints a line for each:
//
//   <board> <part> <value> <fault> <failed probes, hex> <probes run, hex>
//
// with tabs between the fields. The first line is the healthy machine, as
// fault "none". scripts/diagnosis/gen_dictionary.py builds and runs this
// and makes the tables of it.
//
//   faults <machine> parts     every part of the machine's boards:
//                              <board> <part> <value> <sheet> <in the model: 1 or 0>
//   faults <machine> probes    the sizes of the probe groups, in their order
//
// The faults:
//   every pin of every simulated part: held low, held high, and - for a pin
//     the part drives - open. (An input that is open reads high, like one
//     that is held high: that is one fault, not two.)
//   every simulated part out of its socket
//   every pair of a strapping block and every key, the other way round from
//     how the board is built: a strap missing or wrong, a key that sticks
//   every signal of the expansion connector shorted to ground and to +5 V
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "boardsim/ProbeRun.h"

namespace {

using BoardSim::ModelIMachine;
using BoardSim::PinFault;

enum class Kind { NONE, PIN_LOW, PIN_HIGH, PIN_OPEN, REMOVED, LINK, CONNECTOR_LOW, CONNECTOR_HIGH };

struct Fault {
  Kind kind;
  int part;       // or, for a connector fault, the connector's pin
  uint8_t which;  // the part's pin, or the link's pair
  bool closed;    // LINK: what the link is made to be
};

const char* const BOARD_NAMES[] = {"main", "keyboard", "ei"};

// The signals of the expansion connector, by pin.
const char* connectorSignal(uint8_t pin) {
  static const char* const names[41] = {
      "",      "RAS*",  "SYSRES*", "CAS*",   "A10", "A12", "A13", "A15", "",    "A11", "A14",
      "A8",    "OUT*",  "WR*",     "INTAK*", "RD*", "MUX", "A9",  "D4",  "IN*", "D7",  "INT*",
      "D1",    "TEST*", "D6",      "A0",     "D3",  "A1",  "D5",  "",    "D0",  "A4",  "D2",
      "WAIT*", "A3",    "A5",      "A7",     "",    "A6",  "",    "A2"};
  return names[pin];
}

std::vector<Fault> allFaults(ModelIMachine& machine) {
  std::vector<Fault> faults;
  const Fault none = {Kind::NONE, -1, 0, false};
  faults.push_back(none);
  const BoardSim::Board& board = machine.board;
  for (int part = 0; part < (int)board.partCount(); part++) {
    if (!board.partDef(part).simulated) {
      continue;
    }
    const std::vector<BoardSim::Board::PartPin> pins = board.pinsOf(part);
    for (size_t i = 0; i < pins.size(); i++) {
      const Fault low = {Kind::PIN_LOW, part, pins[i].number, false};
      const Fault high = {Kind::PIN_HIGH, part, pins[i].number, false};
      faults.push_back(low);
      faults.push_back(high);
      if (pins[i].output) {
        const Fault open = {Kind::PIN_OPEN, part, pins[i].number, false};
        faults.push_back(open);
      }
    }
    if (!pins.empty()) {
      const Fault removed = {Kind::REMOVED, part, 0, false};
      faults.push_back(removed);
    }
    const std::vector<BoardSim::Board::PartLink> links = board.linksOf(part);
    for (size_t i = 0; i < links.size(); i++) {
      // A series resistor (pair 0 of a part that is no switch) stays a wire.
      const bool isSwitch = !links[i].closed;
      const bool isStrap = links[i].pair != 0 || links.size() > 1;
      if (isSwitch || isStrap) {
        const Fault link = {Kind::LINK, part, links[i].pair, !links[i].closed};
        faults.push_back(link);
      }
    }
  }
  for (uint8_t pin = 1; pin <= 40; pin++) {
    if (connectorSignal(pin)[0] != '\0') {
      const Fault low = {Kind::CONNECTOR_LOW, pin, 0, false};
      const Fault high = {Kind::CONNECTOR_HIGH, pin, 0, false};
      faults.push_back(low);
      faults.push_back(high);
    }
  }
  return faults;
}

void apply(ModelIMachine& machine, const Fault& fault) {
  BoardSim::Board& board = machine.board;
  switch (fault.kind) {
    case Kind::PIN_LOW:
      board.faultPin(fault.part, fault.which, PinFault::STUCK_LOW);
      break;
    case Kind::PIN_HIGH:
      board.faultPin(fault.part, fault.which, PinFault::STUCK_HIGH);
      break;
    case Kind::PIN_OPEN:
      board.faultPin(fault.part, fault.which, PinFault::OPEN);
      break;
    case Kind::REMOVED:
      board.removePart(fault.part);
      break;
    case Kind::LINK:
      board.setLink(fault.part, fault.which, fault.closed);
      break;
    case Kind::CONNECTOR_LOW:
    case Kind::CONNECTOR_HIGH:
      board.stickNet(board.connectorNet(machine.main, "J4", (uint8_t)fault.part),
                     fault.kind == Kind::CONNECTOR_LOW ? BoardSim::L0 : BoardSim::L1);
      break;
    case Kind::NONE:
      break;
  }
}

void describe(const ModelIMachine& machine, const Fault& fault, char* board, char* part,
              char* value, char* what, size_t size) {
  if (fault.kind == Kind::NONE) {
    snprintf(board, size, "-");
    snprintf(part, size, "-");
    snprintf(value, size, "-");
    snprintf(what, size, "none");
    return;
  }
  if (fault.kind == Kind::CONNECTOR_LOW || fault.kind == Kind::CONNECTOR_HIGH) {
    snprintf(board, size, "main");
    snprintf(part, size, "J4");
    snprintf(value, size, "expansion connector");
    snprintf(what, size, "%s shorted %s", connectorSignal((uint8_t)fault.part),
             fault.kind == Kind::CONNECTOR_LOW ? "low" : "high");
    return;
  }
  const BoardSim::PartDef& def = machine.board.partDef(fault.part);
  snprintf(board, size, "%s", BOARD_NAMES[machine.board.boardOf(fault.part)]);
  snprintf(part, size, "%s", def.ref);
  snprintf(value, size, "%s", def.value[0] != '\0' ? def.value : "-");
  switch (fault.kind) {
    case Kind::PIN_LOW:
      snprintf(what, size, "pin %u low", fault.which);
      break;
    case Kind::PIN_HIGH:
      snprintf(what, size, "pin %u high", fault.which);
      break;
    case Kind::PIN_OPEN:
      snprintf(what, size, "pin %u open", fault.which);
      break;
    case Kind::REMOVED:
      snprintf(what, size, "removed");
      break;
    default:
      if (fault.which == 0) {
        snprintf(what, size, fault.closed ? "closed" : "open");
      } else {
        snprintf(what, size, "pair %u %s", fault.which, fault.closed ? "closed" : "open");
      }
      break;
  }
}

void printSet(const Probes::Set& set) {
  for (uint8_t i = 0; i < Probes::Set::BYTES; i++) {
    printf("%02X", set.bits[i]);
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 3 && strcmp(argv[1], "revg") == 0 && strcmp(argv[2], "probes") == 0) {
    for (uint8_t group = 0; group < Probes::GROUP_COUNT; group++) {
      printf("%u\n", Probes::GROUP_SIZE[group]);
    }
    return 0;
  }
  if (argc == 3 && strcmp(argv[1], "revg") == 0 && strcmp(argv[2], "parts") == 0) {
    ModelIMachine machine(BoardSim::Revision::G, false);
    for (int part = 0; part < (int)machine.board.partCount(); part++) {
      const BoardSim::PartDef& def = machine.board.partDef(part);
      printf("%s\t%s\t%s\t%s\t%d\n", BOARD_NAMES[machine.board.boardOf(part)], def.ref,
             def.value[0] != '\0' ? def.value : "-", def.sheet[0] != '\0' ? def.sheet : "-",
             def.simulated && !machine.board.pinsOf(part).empty() ? 1 : 0);
    }
    return 0;
  }
  if (argc != 4 || strcmp(argv[1], "revg") != 0) {
    fprintf(stderr, "usage: faults revg <of> <which> | faults revg parts | faults revg probes\n");
    return 2;
  }
  const unsigned of = (unsigned)atoi(argv[2]);
  const unsigned which = (unsigned)atoi(argv[3]);
  if (of == 0 || which >= of) {
    return 2;
  }
  size_t count = 0;
  {
    ModelIMachine first(BoardSim::Revision::G, false);
    count = allFaults(first).size();
  }
  for (size_t index = which; index < count; index += of) {
    // A machine of its own for every fault: nothing one fault left behind
    // may be taken for the next.
    ModelIMachine machine(BoardSim::Revision::G, false);
    const Fault fault = allFaults(machine)[index];
    apply(machine, fault);
    const Probes::Findings findings = BoardSim::runProbes(machine);
    char board[16];
    char part[48];
    char value[48];
    char what[48];
    describe(machine, fault, board, part, value, what, sizeof(part));
    printf("%s\t%s\t%s\t%s\t", board, part, value, what);
    printSet(findings.failed);
    printf("\t");
    printSet(findings.ran);
    printf("\n");
  }
  return 0;
}
