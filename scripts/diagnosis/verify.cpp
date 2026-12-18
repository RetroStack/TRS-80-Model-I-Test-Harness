// Every fault of the board model, end to end through the firmware's own
// code: the probes of Probes.h and EiChecks.h, the elimination of
// Diagnosis.h and the generated dictionary. For each fault a probe sees,
// the part it is a fault of has to come out as a suspect, one fault of it
// has to explain everything that failed, and nobody may be suspected beside
// it but the parts no probe can tell from it.
//
//   verify <machine> <of> <which>     machine: revg, ei, revg+ei, revde (see faults.cpp)
//
// Runs the faults whose number modulo <of> is <which> and prints for each
//
//   <right: 1 or 0> <seen: 1 or 0> <parts suspected> <board> <part> <fault>
//
// with tabs between the fields. scripts/diagnosis/gen_dictionary.py builds
// and runs this after it has written the tables, and fails if a line is not
// right.
#include <cstdio>

#include "MachineArgs.h"
#include "boardsim/FaultCheck.h"
#include "dictionaries/DictionaryEi.h"
#include "dictionaries/DictionaryRevDE.h"
#include "dictionaries/DictionaryRevG.h"
#include "dictionaries/DictionaryRevGEi.h"

namespace {

template <typename Machine>
void verify(const FaultDictionary::Dictionary& dictionary, unsigned of, unsigned which) {
  size_t count = 0;
  {
    Machine first(false);
    count = BoardSim::allFaults(first).size();
  }
  for (size_t index = which; index < count; index += of) {
    const BoardSim::FaultOutcome outcome = BoardSim::checkFault<Machine>(dictionary, index);
    Machine machine(false);
    BoardSim::FaultText text;
    BoardSim::describe(machine, BoardSim::allFaults(machine)[index], text);
    printf("%d\t%d\t%u\t%s\t%s\t%s\n", outcome.right() ? 1 : 0, outcome.seen ? 1 : 0,
           outcome.suspects, text.board, text.part, text.what);
  }
}

struct Verify {
  FaultDictionary::Dictionary dictionary;
  unsigned of;
  unsigned which;

  template <typename Machine>
  void on() {
    verify<Machine>(dictionary, of, which);
  }
};

// For a command line this does not read: what to type, and exit status 2.
int usage() {
  fprintf(stderr, "usage: verify revg|ei|revg+ei|revde <of> <which>\n");
  return 2;
}

}  // namespace

int main(int argc, char** argv) {
  const MachineArgs::Machine machine =
      argc == 4 ? MachineArgs::machineNamed(argv[1]) : MachineArgs::Machine::NONE;
  if (machine == MachineArgs::Machine::NONE) {
    return usage();
  }
  Verify run;
  if (!MachineArgs::shareOf(argv[2], argv[3], run.of, run.which)) {
    return usage();
  }
  run.dictionary = machine == MachineArgs::Machine::REV_G    ? DictionaryRevG::dictionary()
                   : machine == MachineArgs::Machine::EI     ? DictionaryEi::dictionary()
                   : machine == MachineArgs::Machine::REV_DE ? DictionaryRevDE::dictionary()
                                                             : DictionaryRevGEi::dictionary();
  MachineArgs::runOn(machine, run);
  return 0;
}
