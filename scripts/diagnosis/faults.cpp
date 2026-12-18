// Every fault the board model can hold, and what each one does to every
// probe: the raw material of the fault dictionary.
//
//   faults <machine> <of> <which>
//
// machine: "revg"    - the Rev G main board with its keyboard;
//          "ei"      - an Expansion Interface alone on the harness's cable;
//          "revg+ei" - the Rev G with an Expansion Interface on its connector;
//          "revde"   - the Rev D main board with its keyboard, which a Rev E
//                      is too.
// Runs the faults whose number modulo <of> is <which>, so that several of
// these can share the work, and prints a line for each:
//
//   <board> <part> <value> <fault> <failed probes, hex> <unsettled>
//
// with tabs between the fields. <unsettled> is "-", or the part at which
// the model did not settle with this fault (Board::unstable()). The first line is the healthy
// machine, as fault "none". scripts/diagnosis/gen_dictionary.py builds and runs this and makes the
// tables of it.
//
//   faults <machine> parts     every part of the machine's boards:
//                              <board> <part> <value> <sheet>
//   faults <machine> probes    the probe groups in their order, by the name of
//                              their enumerator: <name> <size>
//
// The faults: those of boardsim/FaultList.h -
//   every pin of every simulated part: held low, held high, and - for a pin
//     the part drives - open. (An input of TTL that is open reads high, like
//     one that is held high: that is one fault, not two.)
//   every input shorted inside its chip, which holds its whole line; every
//     input of a CMOS part open, which floats; every pull resistor open
//   every simulated part out of its socket
//   every pair of a strapping block and every key, the other way round from
//     how the board is built: a strap missing or wrong, a key that sticks
//   every signal of the connector the harness's cable is on, shorted to
//     ground and to +5 V
#include <cstdio>
#include <cstring>

#include "MachineArgs.h"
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

// A probe group by the name of its enumerator, as gen_dictionary.py keys its
// texts. A switch: a group added to Probes.h and not named here is a warning.
const char* groupName(Probes::Group group) {
  switch (group) {
    case Probes::DATA_NOT_HIGH:
      return "DATA_NOT_HIGH";
    case Probes::DATA_NOT_LOW:
      return "DATA_NOT_LOW";
    case Probes::ADDRESS_NOT_HIGH:
      return "ADDRESS_NOT_HIGH";
    case Probes::ADDRESS_NOT_LOW:
      return "ADDRESS_NOT_LOW";
    case Probes::CONTROL_NOT_HIGH:
      return "CONTROL_NOT_HIGH";
    case Probes::CONTROL_NOT_LOW:
      return "CONTROL_NOT_LOW";
    case Probes::OTHER_LINE:
      return "OTHER_LINE";
    case Probes::ROM_AREA:
      return "ROM_AREA";
    case Probes::ROM_DRIVEN:
      return "ROM_DRIVEN";
    case Probes::VIDEO_BIT:
      return "VIDEO_BIT";
    case Probes::DRAM_BIT:
      return "DRAM_BIT";
    case Probes::MODE_LATCH:
      return "MODE_LATCH";
    case Probes::CASSETTE_LATCH:
      return "CASSETTE_LATCH";
    case Probes::KEYBOARD_REST:
      return "KEYBOARD_REST";
    case Probes::GAP_3000:
      return "GAP_3000";
    case Probes::EI_CHECK:
      return "EI_CHECK";
    case Probes::GAP_3400:
      return "GAP_3400";
    case Probes::EI_FLOPPY:
      return "EI_FLOPPY";
    case Probes::KEY_ROW:
      return "KEY_ROW";
    case Probes::KEY_COLUMN:
      return "KEY_COLUMN";
    case Probes::GROUP_COUNT:
      break;
  }
  return "?";
}

template <typename Machine>
void listParts() {
  Machine machine(false);
  for (int part = 0; part < (int)machine.board.partCount(); part++) {
    const BoardSim::PartDef& def = machine.board.partDef(part);
    printf("%s\t%s\t%s\t%s\n", BOARD_NAMES[BoardSim::kindOf(machine, machine.board.boardOf(part))],
           def.ref, def.value[0] != '\0' ? def.value : "-", def.sheet[0] != '\0' ? def.sheet : "-");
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
    BoardSim::FaultText text;
    BoardSim::describe(machine, fault, text);
    printf("%s\t%s\t%s\t%s\t", text.board, text.part, text.value, text.what);
    printSet(findings.failed);
    printf("\t%s\n",
           machine.board.unstable()
               ? (machine.board.unstableAt()[0] != '\0' ? machine.board.unstableAt() : "?")
               : "-");
  }
}

struct ListParts {
  template <typename Machine>
  void on() {
    listParts<Machine>();
  }
};

struct RunFaults {
  unsigned of;
  unsigned which;

  template <typename Machine>
  void on() {
    runFaults<Machine>(of, which);
  }
};

// For a command line this does not read: what to type, and exit status 2.
int usage() {
  fprintf(stderr,
          "usage: faults <machine> <of> <which> | faults <machine> parts | "
          "faults <machine> probes        machine: revg, ei, revg+ei, revde\n");
  return 2;
}

}  // namespace

int main(int argc, char** argv) {
  const MachineArgs::Machine machine =
      argc >= 3 ? MachineArgs::machineNamed(argv[1]) : MachineArgs::Machine::NONE;
  if (machine == MachineArgs::Machine::NONE) {
    return usage();
  }
  if (argc == 3 && strcmp(argv[2], "probes") == 0) {
    for (uint8_t group = 0; group < Probes::GROUP_COUNT; group++) {
      printf("%s\t%u\n", groupName((Probes::Group)group), Probes::GROUP_SIZE[group]);
    }
    return 0;
  }
  if (argc == 3 && strcmp(argv[2], "parts") == 0) {
    ListParts list;
    MachineArgs::runOn(machine, list);
    return 0;
  }
  RunFaults run;
  if (argc != 4 || !MachineArgs::shareOf(argv[2], argv[3], run.of, run.which)) {
    return usage();
  }
  MachineArgs::runOn(machine, run);
  return 0;
}
