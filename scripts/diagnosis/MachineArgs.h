#ifndef MACHINE_ARGS_H
#define MACHINE_ARGS_H

// What faults.cpp and verify.cpp read from their command line: the machine,
// by the name scripts/diagnosis/gen_dictionary.py gives it, and the share of
// its faults to run. Both tools run the same machines.

#include <stdint.h>

#include <cstdlib>
#include <cstring>

#include "boardsim/ModelIMachine.h"

namespace MachineArgs {

enum class Machine : uint8_t {
  REV_G,          // "revg": the Rev G main board with its keyboard
  EI,             // "ei": an Expansion Interface alone on the harness's cable
  REV_G_WITH_EI,  // "revg+ei": the Rev G with an Expansion Interface on its connector
  REV_DE,         // "revde": the Rev D main board with its keyboard, which a Rev E is too
  NONE
};

// The machine called `name`, or NONE.
inline Machine machineNamed(const char* name) {
  static const char* const NAMES[] = {"revg", "ei", "revg+ei", "revde"};
  for (uint8_t i = 0; i < (uint8_t)Machine::NONE; i++) {
    if (strcmp(name, NAMES[i]) == 0) {
      return (Machine)i;
    }
  }
  return Machine::NONE;
}

// The faults whose number modulo `of` is `which`, read from the two
// arguments. False where they name no such share.
inline bool shareOf(const char* ofText, const char* whichText, unsigned& of, unsigned& which) {
  of = (unsigned)atoi(ofText);
  which = (unsigned)atoi(whichText);
  return of != 0 && which < of;
}

// run.on<M>() with the type M of the machine.
template <typename Run>
void runOn(Machine machine, Run& run) {
  switch (machine) {
    case Machine::REV_G:
      run.template on<BoardSim::RevGMachine>();
      break;
    case Machine::EI:
      run.template on<BoardSim::EiMachine>();
      break;
    case Machine::REV_G_WITH_EI:
      run.template on<BoardSim::RevGWithEiMachine>();
      break;
    case Machine::REV_DE:
      run.template on<BoardSim::RevDMachine>();
      break;
    case Machine::NONE:
      break;
  }
}

}  // namespace MachineArgs

#endif  // MACHINE_ARGS_H
