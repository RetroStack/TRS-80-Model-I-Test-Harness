// Every fault of the board model, end to end through the firmware's own
// code: the probes of Probes.h and EiChecks.h, the elimination of
// Diagnosis.h and the generated dictionary. For each fault a probe sees,
// the part it is a fault of has to come out as a suspect, one fault of it
// has to explain everything that failed, and nobody may be suspected beside
// it but the parts no probe can tell from it.
//
//   verify <machine> <of> <which>     machine: revg, ei, revg+ei (see faults.cpp)
//
// Runs the faults whose number modulo <of> is <which> and prints for each
//
//   <right: 1 or 0> <seen: 1 or 0> <parts suspected> <board> <part> <fault>
//
// with tabs between the fields. scripts/diagnosis/gen_dictionary.py builds
// and runs this after it has written the tables, and fails if a line is not
// right.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "boardsim/FaultCheck.h"
#include "dictionaries/DictionaryEi.h"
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
    char board[48];  // describe() takes one size for all four
    char part[48];
    char value[48];
    char what[48];
    BoardSim::describe(machine, BoardSim::allFaults(machine)[index], board, part, value, what,
                       sizeof(part));
    printf("%d\t%d\t%u\t%s\t%s\t%s\n", outcome.right() ? 1 : 0, outcome.seen ? 1 : 0,
           outcome.suspects, board, part, what);
  }
}

}  // namespace

int main(int argc, char** argv) {
  const bool revG = argc == 4 && strcmp(argv[1], "revg") == 0;
  const bool ei = argc == 4 && strcmp(argv[1], "ei") == 0;
  const bool both = argc == 4 && strcmp(argv[1], "revg+ei") == 0;
  if (!revG && !ei && !both) {
    fprintf(stderr, "usage: verify revg|ei|revg+ei <of> <which>\n");
    return 2;
  }
  const unsigned of = (unsigned)atoi(argv[2]);
  const unsigned which = (unsigned)atoi(argv[3]);
  if (of == 0 || which >= of) {
    return 2;
  }
  if (revG) {
    verify<BoardSim::RevGMachine>(DictionaryRevG::dictionary(), of, which);
  } else if (ei) {
    verify<BoardSim::EiMachine>(DictionaryEi::dictionary(), of, which);
  } else {
    verify<BoardSim::RevGWithEiMachine>(DictionaryRevGEi::dictionary(), of, which);
  }
  return 0;
}
