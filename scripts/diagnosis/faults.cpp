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

#include "boardsim/FaultList.h"
#include "boardsim/ProbeRun.h"

namespace {

using BoardSim::allFaults;
using BoardSim::BOARD_NAMES;
using BoardSim::Fault;
using BoardSim::ModelIMachine;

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
    BoardSim::apply(machine, fault);
    const Probes::Findings findings = BoardSim::runProbes(machine);
    char board[16];
    char part[48];
    char value[48];
    char what[48];
    BoardSim::describe(machine, fault, board, part, value, what, sizeof(part));
    printf("%s\t%s\t%s\t%s\t", board, part, value, what);
    printSet(findings.failed);
    printf("\t");
    printSet(findings.ran);
    printf("\n");
  }
  return 0;
}
