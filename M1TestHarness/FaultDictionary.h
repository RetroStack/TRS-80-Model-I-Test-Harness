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

// The probes of a class are stored without the bytes of its set that are 0:
// a header of PROBE_HEADER bytes, then the set's other bytes in order. The
// header, little-endian, holds in its low 20 bits which bytes of the set
// follow (bit i for byte i) and in its top 4 bits how many, so a class is
// passed over by reading its last byte.
const uint8_t PROBE_HEADER = 3;
static_assert(Probes::Set::BYTES <= 20, "a class's header has 20 bits for the bytes of its set");

// Where a walk through a table stands: class `at` begins at `offset`.
struct Cursor {
  uint16_t at;
  uint16_t offset;
};

// The tables of one board, all of them in flash. Four are too big for the
// first 64 KB and are read from far flash (FlashData.h): their addresses
// are 32-bit. The values and their texts stay near.
//
// The firmware goes through the classes from the first to the last, so a
// class is found by walking on from the last one asked for; the two cursors
// keep where. Asked for an earlier class, the walk starts again at the first
// (one class back, for the members, is a step back).
struct Dictionary {
  uint_farptr_t parts;  // partCount Parts
  const char* const* values;
  uint_farptr_t classProbes;  // classCount records, see PROBE_HEADER
  uint_farptr_t classSizes;   // classCount bytes: how many members each class has
  uint_farptr_t members;      // Members, the classes' one after another
  uint8_t partCount;
  uint16_t classCount;
  mutable Cursor probeCursor;   // into classProbes
  mutable Cursor memberCursor;  // into members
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
__attribute__((noinline)) inline void probesOf(const Dictionary& dictionary, uint16_t fault,
                                               Probes::Set& out) {
  Cursor& cursor = dictionary.probeCursor;
  if (fault < cursor.at) {
    cursor.at = 0;
    cursor.offset = 0;
  }
  while (cursor.at < fault) {
    const uint8_t last = pgm_read_byte_far(dictionary.classProbes + cursor.offset + 2);
    cursor.offset = (uint16_t)(cursor.offset + PROBE_HEADER + (last >> 4));
    cursor.at++;
  }
  uint8_t record[PROBE_HEADER + Probes::Set::BYTES];
  const uint_farptr_t at = dictionary.classProbes + cursor.offset;
  memcpy_PF(record, at, PROBE_HEADER);
  memcpy_PF(record + PROBE_HEADER, at + PROBE_HEADER, record[2] >> 4);
  const uint8_t* next = record + PROBE_HEADER;
  uint8_t* bits = out.bits;
  for (uint8_t byte = 0; byte < PROBE_HEADER; byte++) {
    uint8_t mask = record[byte];
    const int left = Probes::Set::BYTES - 8 * byte;
    for (int bit = 0; bit < left && bit < 8; bit++, mask >>= 1) {
      *bits++ = (mask & 1) != 0 ? *next++ : 0;
    }
  }
}

#ifndef __AVR__
// A class's record as the generator writes it, into `out`; returns its
// length. For the host tests that build tables of their own.
inline uint8_t packProbes(const Probes::Set& set, uint8_t* out) {
  uint32_t mask = 0;
  uint8_t kept = 0;
  for (uint8_t i = 0; i < Probes::Set::BYTES; i++) {
    if (set.bits[i] != 0) {
      mask |= (uint32_t)1 << i;
      out[PROBE_HEADER + kept++] = set.bits[i];
    }
  }
  mask |= (uint32_t)kept << 20;
  out[0] = (uint8_t)mask;
  out[1] = (uint8_t)(mask >> 8);
  out[2] = (uint8_t)(mask >> 16);
  return (uint8_t)(PROBE_HEADER + kept);
}
#endif

// Whether a class fails a probe. Host tests only.
inline bool fails(const Dictionary& dictionary, uint16_t fault, uint8_t probe) {
  Probes::Set set;
  probesOf(dictionary, fault, set);
  return set.has(probe);
}

// The members of a class are members[first] to members[end - 1], where end
// is the first of the next class.
__attribute__((noinline)) inline uint16_t firstMemberOf(const Dictionary& dictionary,
                                                        uint16_t fault) {
  Cursor& cursor = dictionary.memberCursor;
  if ((uint16_t)(fault + 1) == cursor.at) {
    cursor.at = fault;
    cursor.offset = (uint16_t)(cursor.offset - pgm_read_byte_far(dictionary.classSizes + fault));
    return cursor.offset;
  }
  if (fault < cursor.at) {
    cursor.at = 0;
    cursor.offset = 0;
  }
  while (cursor.at < fault) {
    cursor.offset =
        (uint16_t)(cursor.offset + pgm_read_byte_far(dictionary.classSizes + cursor.at));
    cursor.at++;
  }
  return cursor.offset;
}

inline Member memberAt(const Dictionary& dictionary, uint16_t index) {
  Member member;
  memcpy_PF(&member, dictionary.members + (uint32_t)index * sizeof(member), sizeof(member));
  return member;
}

}  // namespace FaultDictionary

#endif  // FAULT_DICTIONARY_H
