#ifndef PART_LOOKUP_H
#define PART_LOOKUP_H

// A part or a net of the board models by its name, the test failing - with
// the name in its message - where there is no such thing. The models' own
// lookups answer -1 for a part and 0 for a net they do not know. A call of
// the board that takes a part stops the program on -1, without the name;
// a fault put on net 0 goes nowhere, so a test of what it changes would pass
// without one. Test code: it is not a source of the fault tables.

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "boardsim/ModelIMachine.h"

namespace PartLookup {

// A part of a machine's main board, of an Expansion Interface alone
// (EiMachine), or of the first board of a Board.
template <typename Machine>
int checkedPart(const Machine& machine, const char* ref) {
  const int part = machine.part(ref);
  char message[40];
  snprintf(message, sizeof(message), "no part %s", ref);
  TEST_ASSERT_TRUE_MESSAGE(part >= 0, message);
  return part;
}

// A part of board `number` of `board`: the keyboard of a Model I, say.
inline int checkedPart(const BoardSim::Board& board, const char* ref, uint8_t number) {
  const int part = board.part(ref, number);
  char message[40];
  snprintf(message, sizeof(message), "no part %s on board %u", ref, number);
  TEST_ASSERT_TRUE_MESSAGE(part >= 0, message);
  return part;
}

// A part of the Expansion Interface: of a Model I that has one, or of an
// interface alone (EiMachine) - eiPart() of either machine.
template <typename Machine>
int checkedEiPart(const Machine& machine, const char* ref) {
  const int part = machine.eiPart(ref);
  char message[48];
  snprintf(message, sizeof(message), "no part %s on an Expansion Interface", ref);
  TEST_ASSERT_TRUE_MESSAGE(part >= 0, message);
  return part;
}

// A net of board `number` of `board`, which was made from `def`, by its name
// in the netlist with or without its sheet path. The name has to be there,
// and once: Board::net() takes the first of several, and the interface's
// netlist has short names twice.
inline uint16_t checkedNet(const BoardSim::Board& board, const BoardSim::BoardDef& def,
                           const char* name, uint8_t number = 0) {
  unsigned found = 0;
  for (size_t i = 1; i < def.netCount; i++) {
    const char* full = def.nets[i].name;
    const char* slash = strrchr(full, '/');
    found += strcmp(full, name) == 0 || (slash != nullptr && strcmp(slash + 1, name) == 0);
  }
  char message[48];
  snprintf(message, sizeof(message), "net %s: %u of that name", name, found);
  TEST_ASSERT_EQUAL_UINT_MESSAGE(1, found, message);
  return board.net(name, number);
}

}  // namespace PartLookup

#endif  // PART_LOOKUP_H
