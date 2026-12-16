#ifndef TARGET_MEMORY_H
#define TARGET_MEMORY_H

// A second sign of an Expansion Interface: its memory.
//
// The signs of Target.h are read, and of an Expansion Interface there is
// one: the bit of its clock. An interface whose clock has stopped, or whose
// status buffer does not put the bit on the bus, is then "nothing". But its
// memory answers at 8000 or at C000 - and nothing else that can be alone on
// the cable has memory there and none at 4000, where a main board's is.
//
// Finding that out is a write, and Target.h writes nothing. So it is kept
// apart, and asked only where the reading has come to "nothing":
//
//  - the bus was taken, and nothing of a Model I was heard or answered: no
//    Model I that gives a sign of itself is written to by this - one that
//    gives none, a stopped Z80 behind a dead decoder, can be (the user
//    guide's "What it cannot see");
//  - no clock answered: an interface that shows its clock needs no second
//    sign;
//  - no data line is held or driven at 0000, where an interface alone
//    drives nothing. A write drives the data lines, which the reading does
//    not, and a line something holds is not one to drive against.
//
// What the cells held is put back. Nothing is written to 37E0-37FF.
//
// Next to a Model I, memory at 8000 says nothing of an interface: there are
// main boards with 48K on them.
//
// No Arduino dependency: test/test_target runs the rule, and the asking on
// the board models.

#include <stdint.h>

#include "./EiChecks.h"
#include "./Target.h"

namespace Target {

struct Memory {
  bool asked;  // cells were written
  bool high;   // memory answers at 8000 or at C000: an Expansion Interface's
  bool low;    // and at 4000: a main board's. Asked only when `high`
};

// Whether the reading has come to "nothing": the one case in which memory
// is asked.
inline bool worthAskingMemory(const Signs& signs) {
  return signs.asked && classify(signs) == Kind::NOTHING;
}

// `bus` as in Target.h, and write(address, value).
template <typename Bus>
void askMemory(Bus& bus, Memory& memory) {
  memory.asked = false;
  memory.high = false;
  memory.low = false;
  if (Probes::drivenBits(bus, ROM_START) != 0x00) {
    return;  // a data line is held: not one to drive
  }
  memory.asked = true;
  memory.high = EiChecks::memoryAnswers(bus, EiChecks::bankStart(0)) ||
                EiChecks::memoryAnswers(bus, EiChecks::bankStart(1));
  memory.low = memory.high && EiChecks::memoryAnswers(bus, Probes::DRAM);
}

// What is proposed: what the signs say, and where they say "nothing", what
// the memory says. Memory where a main board has it is a sign of a Model I
// like any other; memory where only an Expansion Interface has it is an
// interface alone.
inline Kind propose(const Signs& signs, const Memory& memory) {
  const Kind kind = classify(signs);
  if (kind != Kind::NOTHING || !memory.asked) {
    return kind;
  }
  if (memory.low) {
    return Kind::MODEL_I;
  }
  return memory.high ? Kind::EI_ALONE : Kind::NOTHING;
}

// Whether memory above 16K - `detectedKB`, the size HW Detection found -
// is judged by the table of a main board alone: the target is a Model I, or
// not set, which is taken for one. A 48K main board is that; an interface
// whose clock gives no sign, taken for nothing beside a Model I, is not,
// and its memory is then judged as the board's. Said, not judged: HW
// Detection and Diagnosis say it, and nothing changes.
inline bool boardAloneAbove16K(Kind target, uint16_t detectedKB) {
  return detectedKB > 16 && (target == Kind::MODEL_I || target == Kind::UNKNOWN);
}

}  // namespace Target

#endif  // TARGET_MEMORY_H
