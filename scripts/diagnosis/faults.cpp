// Every fault the board model can hold, and what each one does to every
// probe: the raw material of the fault dictionary.
//
//   faults <machine> <of> <which>
//
// machine: "revg"    - the Rev G main board with its keyboard;
//          "ei"      - an Expansion Interface alone on the harness's cable;
//          "revg+ei" - the Rev G with an Expansion Interface on its connector.
// Runs the faults whose number modulo <of> is <which>, so that several of
// these can share the work, and prints a line for each:
//
//   <board> <part> <value> <fault> <failed probes, hex> <probes run, hex> <unsettled>
//
// with tabs between the fields. <unsettled> is "-", or the part at which
// the model did not settle with this fault (Board::unstable()). The first line is the healthy
// machine, as fault "none". scripts/diagnosis/gen_dictionary.py builds and runs this and makes the
// tables of it.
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
//   every signal of the connector the harness's cable is on, shorted to
//     ground and to +5 V
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "boardsim/FaultCheck.h"

namespace {

using BoardSim::allFaults;
using BoardSim::BOARD_NAMES;
using BoardSim::Fault;

void printSet(const Probes::Set& set) {
  for (uint8_t i = 0; i < Probes::Set::BYTES; i++) {
    printf("%02X", set.bits[i]);
  }
}

template <typename Machine>
void listParts() {
  Machine machine(false);
  for (int part = 0; part < (int)machine.board.partCount(); part++) {
    const BoardSim::PartDef& def = machine.board.partDef(part);
    printf("%s\t%s\t%s\t%s\t%d\n",
           BOARD_NAMES[BoardSim::kindOf(machine, machine.board.boardOf(part))], def.ref,
           def.value[0] != '\0' ? def.value : "-", def.sheet[0] != '\0' ? def.sheet : "-",
           def.simulated && !machine.board.pinsOf(part).empty() ? 1 : 0);
  }
}

template <typename Machine>
void runFaults(unsigned of, unsigned which) {
  size_t count = 0;
  {
    Machine first(false);
    count = allFaults(first).size();
  }
  for (size_t index = which; index < count; index += of) {
    // A machine of its own for every fault: nothing one fault left behind
    // may be taken for the next.
    Machine machine(false);
    const Fault fault = allFaults(machine)[index];
    BoardSim::apply(machine, fault);
    const Probes::Findings findings = BoardSim::allProbes(machine);
    char board[48];  // describe() takes one size for all four
    char part[48];
    char value[48];
    char what[48];
    BoardSim::describe(machine, fault, board, part, value, what, sizeof(part));
    printf("%s\t%s\t%s\t%s\t", board, part, value, what);
    printSet(findings.failed);
    printf("\t");
    printSet(findings.ran);
    printf("\t%s\n",
           machine.board.unstable()
               ? (machine.board.unstableAt()[0] != '\0' ? machine.board.unstableAt() : "?")
               : "-");
  }
}

}  // namespace

int main(int argc, char** argv) {
  const bool revG = argc >= 3 && strcmp(argv[1], "revg") == 0;
  const bool ei = argc >= 3 && strcmp(argv[1], "ei") == 0;
  const bool both = argc >= 3 && strcmp(argv[1], "revg+ei") == 0;
  if (!revG && !ei && !both) {
    fprintf(stderr,
            "usage: faults <machine> <of> <which> | faults <machine> parts | "
            "faults <machine> probes        machine: revg, ei, revg+ei\n");
    return 2;
  }
  if (argc == 3 && strcmp(argv[2], "probes") == 0) {
    for (uint8_t group = 0; group < Probes::GROUP_COUNT; group++) {
      printf("%u\n", Probes::GROUP_SIZE[group]);
    }
    return 0;
  }
  if (argc == 3 && strcmp(argv[2], "parts") == 0) {
    if (revG) {
      listParts<BoardSim::RevGMachine>();
    } else if (ei) {
      listParts<BoardSim::EiMachine>();
    } else {
      listParts<BoardSim::RevGWithEiMachine>();
    }
    return 0;
  }
  if (argc != 4) {
    return 2;
  }
  const unsigned of = (unsigned)atoi(argv[2]);
  const unsigned which = (unsigned)atoi(argv[3]);
  if (of == 0 || which >= of) {
    return 2;
  }
  if (revG) {
    runFaults<BoardSim::RevGMachine>(of, which);
  } else if (ei) {
    runFaults<BoardSim::EiMachine>(of, which);
  } else {
    runFaults<BoardSim::RevGWithEiMachine>(of, which);
  }
  return 0;
}
