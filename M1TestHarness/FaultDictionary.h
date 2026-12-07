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
  uint8_t value;       // which of the values: "4116" (DictionaryValues.h)
  uint8_t board;       // Board
  uint8_t evidence;    // Evidence
  uint8_t detected;    // the faults of this part a probe can see: the ones in
                       // the classes (how many it has in all, the host tests
                       // read in the table's PART_FAULTS)
};

// The letters a reference begins with, by their number in a PackedPart.
const uint8_t PREFIX_J = 0;
const uint8_t PREFIX_Q = 1;
const uint8_t PREFIX_R = 2;
const uint8_t PREFIX_SW = 3;
const uint8_t PREFIX_Y = 4;
const uint8_t PREFIX_Z = 5;

// A non-constant expression: a reference in a constexpr table that does not
// begin with a prefix above, or has no number of 1 to 255 after it, makes the
// table fail to compile.
inline uint8_t unknownReference() {
  return 0;
}

constexpr uint8_t prefixOf(const char* ref) {
  return ref[0] == 'S' && ref[1] == 'W' ? PREFIX_SW
         : ref[0] == 'J'                ? PREFIX_J
         : ref[0] == 'Q'                ? PREFIX_Q
         : ref[0] == 'R'                ? PREFIX_R
         : ref[0] == 'Y'                ? PREFIX_Y
         : ref[0] == 'Z'                ? PREFIX_Z
                                        : unknownReference();
}

constexpr uint8_t numberFrom(const char* digits, unsigned sum) {
  return *digits == '\0' ? (sum >= 1 && sum <= 255 ? (uint8_t)sum : unknownReference())
         : *digits >= '0' && *digits <= '9' ? numberFrom(digits + 1, sum * 10 + (*digits - '0'))
                                            : unknownReference();
}

// A part as the tables store it, in 4 bytes: the letters of its reference,
// its board and its evidence in one, then its number ("Z19": PREFIX_Z, 19),
// its value and its detected faults. Written as the Part it stands for:
// {"Z19", 17, MAIN_BOARD, NOT_REACHED, 68}.
struct PackedPart {
  uint8_t kind;  // prefix | board << 3 | evidence << 5
  uint8_t number;
  uint8_t value;
  uint8_t detected;

  constexpr PackedPart(const char* ref, uint8_t valueIndex, Board onBoard, Evidence otherwise,
                       uint8_t detectedFaults)
      : kind((uint8_t)(prefixOf(ref) | onBoard << 3 | otherwise << 5)),
        number(numberFrom(ref + (prefixOf(ref) == PREFIX_SW ? 2 : 1), 0)),
        value(valueIndex),
        detected(detectedFaults) {}
};
static_assert(sizeof(PackedPart) == 4, "a part is 4 bytes in flash");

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
static_assert(Probes::Set::BYTES > 8 * (PROBE_HEADER - 1) && Probes::Set::BYTES <= 8 * PROBE_HEADER,
              "probesOf() reads a header of three bytes, the last one not full");
static_assert(Probes::Set::BYTES <= 20, "a class's header has 20 bits for the bytes of its set");

// Where a walk through a table stands: class `at` begins at `offset`.
struct Cursor {
  uint16_t at;
  uint16_t offset;
};

// The tables of one board, all of them in flash. Four are too big for the
// first 64 KB and are read from far flash (FlashData.h): their addresses
// are 32-bit. The values, one list the three boards share, stay near.
//
// The firmware goes through the classes from the first to the last, so a
// class is found by walking on from the last one asked for; the two cursors
// keep where. Asked for an earlier class, the walk starts again at the first
// (one class back, for the members, is a step back).
struct Dictionary {
  uint_farptr_t parts;        // partCount PackedParts
  const char* values;         // every value, each ended by its 0 (DictionaryValues.h)
  uint_farptr_t classProbes;  // classCount records, see PROBE_HEADER
  uint_farptr_t classSizes;   // classCount bytes: how many members each class has
  uint_farptr_t members;      // Members, the classes' one after another
  uint8_t partCount;
  uint16_t classCount;
  mutable Cursor probeCursor;   // into classProbes
  mutable Cursor memberCursor;  // into members
};

__attribute__((noinline)) inline void partAt(const Dictionary& dictionary, uint8_t index,
                                             Part& out) {
  static const char LETTERS[] PROGMEM = "JQRSYZ";  // by PREFIX_; S stands for SW
  uint8_t packed[sizeof(PackedPart)];
  memcpy_PF(packed, dictionary.parts + (uint32_t)index * sizeof(PackedPart), sizeof(packed));
  const uint8_t prefix = (uint8_t)(packed[0] & 7);
  char* ref = out.ref;
  *ref++ = (char)pgm_read_byte(&LETTERS[prefix]);
  if (prefix == PREFIX_SW) {
    *ref++ = 'W';
  }
  uint8_t number = packed[1];
  if (number >= 100) {
    *ref++ = (char)('0' + number / 100);
    number = (uint8_t)(number % 100);
    *ref++ = (char)('0' + number / 10);
  } else if (number >= 10) {
    *ref++ = (char)('0' + number / 10);
  }
  *ref++ = (char)('0' + number % 10);
  *ref = '\0';
  out.board = (uint8_t)((packed[0] >> 3) & 3);
  out.evidence = (uint8_t)((packed[0] >> 5) & 3);
  out.value = packed[2];
  out.detected = packed[3];
}

// The value of a part ("4116"; empty for a part that has none), into `out`.
inline void valueOf(const Dictionary& dictionary, const Part& part, char* out, uint8_t size) {
  const char* text = dictionary.values;
  for (uint8_t skip = part.value; skip != 0; skip--) {
    while (pgm_read_byte(text++) != '\0') {}
  }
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
  // The header, then the bytes it keeps, in one copy; then each byte of the
  // set from the next kept byte where the header's bit says so.
  uint8_t record[PROBE_HEADER + Probes::Set::BYTES];
  const uint_farptr_t at = dictionary.classProbes + cursor.offset;
  memcpy_PF(record, at, (size_t)(PROBE_HEADER + (pgm_read_byte_far(at + 2) >> 4)));
  const uint8_t* next = record + PROBE_HEADER;
  uint8_t* bits = out.bits;
  for (uint8_t byte = 0; byte < PROBE_HEADER; byte++) {
    uint8_t mask = record[byte];
    uint8_t count = byte < PROBE_HEADER - 1 ? 8 : (uint8_t)(Probes::Set::BYTES - 16);
    do {
      *bits++ = (mask & 1) != 0 ? *next++ : 0;
      mask = (uint8_t)(mask >> 1);
    } while (--count != 0);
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

// How many members a class has: a loop that goes through the classes in
// order adds them up from 0, which is faster than asking firstMemberOf().
inline uint8_t classSize(const Dictionary& dictionary, uint16_t fault) {
  return pgm_read_byte_far(dictionary.classSizes + fault);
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
