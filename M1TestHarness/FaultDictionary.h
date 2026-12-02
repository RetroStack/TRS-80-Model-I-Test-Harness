#ifndef FAULT_DICTIONARY_H
#define FAULT_DICTIONARY_H

// The fault dictionary of a board: which probes (Probes.h) fail for which
// fault of which part.
//
// Nobody wrote it. scripts/diagnosis/gen_dictionary.py puts every fault the
// board model can hold - each pin of each part held low, held high or open,
// each input shorted inside its chip, each part out of its socket, each
// strap and key the other way round, each line of the connector shorted -
// onto a model generated from the board's netlist, runs every probe, and
// keeps what failed. The tables are in dictionaries/; docs/reference/
// parts-coverage.md is the same data to read.
//
// Faults that fail the same probes cannot be told apart by any of them. They
// are one class: a set of probes, and the parts that have a fault in it.
// A fault that fails no probe is in no class, and not in its part's
// `detected`. With one exception, a class that fails nothing: the open
// inputs of CMOS parts that a probe can see - the pin held low or held high
// fails one. Floating, such an input may fail those probes or none. No probe
// clears it, and it keeps its part from being tested good.
//
// No Arduino dependency: test/test_fault_dictionary reads the tables.

#include <stdint.h>

#include "./FlashData.h"
#include "./Probes.h"

namespace FaultDictionary {

const uint8_t REF_SIZE = 6;  // "SW65" and its end

// BOARD_COUNT: host tests only.
enum Board : uint8_t { MAIN_BOARD, KEYBOARD, EXPANSION_INTERFACE, BOARD_COUNT };

// What can still be said about the faults of a part that no probe sees, by
// the schematic sheet the part is on.
enum Evidence : uint8_t {
  NOT_REACHED,   // nothing
  SEEN_WORKING,  // the Z80 and what is between it and the bus: the machine
                 // running its ROM shows them working
  BY_EYE         // the video chain: the picture shows it working
};

struct Part {
  char ref[REF_SIZE];  // "Z19"
  uint8_t value;       // which of the dictionary's values: "4116"
  uint8_t board;       // Board
  uint8_t evidence;    // Evidence
  uint8_t detected;    // the faults of this part a probe can see: the ones in
                       // the classes (how many it has in all, the host tests
                       // read in the table's PART_FAULTS)
};

// A part's share of a class.
struct Member {
  uint8_t part;
  uint8_t faults;  // how many of the part's faults are in the class
};

// The tables of one board, all of them in flash. Four are too big for the
// first 64 KB and are read from far flash (FlashData.h): their addresses
// are 32-bit. The values and their texts stay near.
struct Dictionary {
  uint_farptr_t parts;  // partCount Parts
  const char* const* values;
  uint_farptr_t classProbes;   // classCount sets of Probes::Set::BYTES bytes
  uint_farptr_t classMembers;  // classCount + 1 uint16_t: where each class's members begin
  uint_farptr_t members;       // Members
  uint8_t partCount;
  uint16_t classCount;
};

inline void partAt(const Dictionary& dictionary, uint8_t index, Part& out) {
  memcpy_PF(&out, dictionary.parts + (uint32_t)index * sizeof(Part), sizeof(Part));
}

// The value of a part ("4116"; empty for a part that has none), into `out`.
inline void valueOf(const Dictionary& dictionary, const Part& part, char* out, uint8_t size) {
  const char* text;
  memcpy_P(&text, &dictionary.values[part.value], sizeof(text));
  strncpy_P(out, text, size);
  out[size - 1] = '\0';
}

// The probes a class fails.
inline void probesOf(const Dictionary& dictionary, uint16_t fault, Probes::Set& out) {
  memcpy_PF(out.bits, dictionary.classProbes + (uint32_t)fault * Probes::Set::BYTES,
            Probes::Set::BYTES);
}

// Whether a class fails a probe.
inline bool fails(const Dictionary& dictionary, uint16_t fault, uint8_t probe) {
  const uint8_t bits = pgm_read_byte_far(dictionary.classProbes +
                                         (uint32_t)fault * Probes::Set::BYTES + (probe >> 3));
  return (bits & (1 << (probe & 7))) != 0;
}

// The members of a class are members[first] to members[end - 1].
inline uint16_t firstMemberOf(const Dictionary& dictionary, uint16_t fault) {
  uint16_t first;
  memcpy_PF(&first, dictionary.classMembers + (uint32_t)fault * sizeof(first), sizeof(first));
  return first;
}

inline Member memberAt(const Dictionary& dictionary, uint16_t index) {
  Member member;
  memcpy_PF(&member, dictionary.members + (uint32_t)index * sizeof(member), sizeof(member));
  return member;
}

}  // namespace FaultDictionary

#endif  // FAULT_DICTIONARY_H
