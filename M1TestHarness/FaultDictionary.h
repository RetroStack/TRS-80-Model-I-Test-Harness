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

#include "./Bits.h"
#include "./FlashData.h"
#include "./FlashList.h"
#include "./Probes.h"

namespace FaultDictionary {

const uint8_t REF_SIZE = 6;  // "SW65" and its end

// BOARD_COUNT: how many boards there are, for a loop over them (the ledger,
// the board map).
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

// The members of the classes are stored one after another, a class's in
// the order of their parts, in one to three bytes each (readMember()):
//  - a part with one fault in the class is its number, below the table's
//    part count;
//  - with more, a code comes first - the part count plus the faults less 2
//    (countCode()) - and then the part's number;
//  - with too many for the codes below 255, MANY_FAULTS, the part's number
//    and how many.
const uint8_t MANY_FAULTS = 255;

// The code of a member with `faults` faults, 2 or more, in a table of
// `partCount` parts.
constexpr uint8_t countCode(uint8_t partCount, uint8_t faults) {
  return partCount + faults - 2 < MANY_FAULTS ? (uint8_t)(partCount + faults - 2) : MANY_FAULTS;
}

// The probes of a class are stored without the bytes of its set that are 0.
// Some bytes of a set are 0 in every class of a table. The table's records
// begin with PROBE_FORMAT bytes: how many bytes a class's header has, then
// which bytes of a set a class of the table can have - three bytes,
// little-endian, bit i for byte i. A class's header has a bit for each of
// those bytes in their order, bit 0 of its first byte for the first, set
// where the class has the byte; the bytes follow in that order. A class is
// passed over by counting its header's bits.
const uint8_t PROBE_FORMAT = 4;
const uint8_t PROBE_HEADER_MOST = 3;
static_assert(Probes::Set::BYTES <= 8 * PROBE_HEADER_MOST, "a header has a bit for every byte");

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
  uint_farptr_t classProbes;  // PROBE_FORMAT, then classCount records
  uint_farptr_t classSizes;   // classCount bytes: how many bytes of `members` each class has
  uint_farptr_t members;      // the classes' members one after another, see MANY_FAULTS
  uint8_t partCount;
  uint16_t classCount;
  mutable Cursor probeCursor;   // into classProbes' records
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
  strncpy_P(out, FlashList::nth(dictionary.values, part.value), size);
  out[size - 1] = '\0';
}

// The probes a class fails.
__attribute__((noinline)) inline void probesOf(const Dictionary& dictionary, uint16_t fault,
                                               Probes::Set& out) {
  const uint_farptr_t records = dictionary.classProbes + PROBE_FORMAT;
  const uint8_t header = pgm_read_byte_far(dictionary.classProbes);
  Cursor& cursor = dictionary.probeCursor;
  if (fault < cursor.at) {
    cursor.at = 0;
    cursor.offset = 0;
  }
  while (cursor.at < fault) {
    uint8_t length = header;
    for (uint8_t i = 0; i < header; i++) {
      length = (uint8_t)(length + bitCount(pgm_read_byte_far(records + cursor.offset + i)));
    }
    cursor.offset = (uint16_t)(cursor.offset + length);
    cursor.at++;
  }
  // The header's bits, then each byte of the set: from the next stored byte
  // where the table has the byte and the class's bit says so, else 0. Both
  // little-endian, as the AVR and the hosts are.
  uint_farptr_t at = records + cursor.offset;
  uint32_t has = 0;
  memcpy_PF(&has, at, header);
  at += header;
  uint32_t bytes = 0;
  memcpy_PF(&bytes, dictionary.classProbes + 1, PROBE_FORMAT - 1);
  for (uint8_t i = 0; i < Probes::Set::BYTES; i++) {
    uint8_t value = 0;
    if ((bytes & 1) != 0) {
      if ((has & 1) != 0) {
        value = pgm_read_byte_far(at++);
      }
      has >>= 1;
    }
    bytes >>= 1;
    out.bits[i] = value;
  }
}

#ifndef __AVR__
// The beginning of a table's records as the generator writes it, into `out`:
// PROBE_FORMAT bytes. For the host tests that build tables of their own.
inline void packProbeFormat(uint32_t probeBytes, uint8_t probeHeader, uint8_t* out) {
  out[0] = probeHeader;
  out[1] = (uint8_t)probeBytes;
  out[2] = (uint8_t)(probeBytes >> 8);
  out[3] = (uint8_t)(probeBytes >> 16);
}

// A class's record as the generator writes it for a table whose classes have
// the bytes `probeBytes` of a set, with a header of `probeHeader` bytes, into
// `out`; returns its length.
inline uint8_t packProbes(const Probes::Set& set, uint32_t probeBytes, uint8_t probeHeader,
                          uint8_t* out) {
  uint32_t has = 0;
  uint8_t bit = 0;
  uint8_t length = probeHeader;
  for (uint8_t i = 0; i < Probes::Set::BYTES; i++) {
    if (((probeBytes >> i) & 1) != 0) {
      if (set.bits[i] != 0) {
        has |= (uint32_t)1 << bit;
        out[length++] = set.bits[i];
      }
      bit++;
    }
  }
  for (uint8_t i = 0; i < probeHeader; i++) {
    out[i] = (uint8_t)(has >> (8 * i));
  }
  return length;
}

// Every byte of a set: a table built by hand with packProbes().
const uint32_t EVERY_PROBE_BYTE = ((uint32_t)1 << Probes::Set::BYTES) - 1;

// A member as the generator writes it in a table of `partCount` parts, into
// `out`; returns its length.
inline uint8_t packMember(uint8_t part, uint8_t faults, uint8_t partCount, uint8_t* out) {
  if (faults == 1) {
    out[0] = part;
    return 1;
  }
  out[0] = countCode(partCount, faults);
  out[1] = part;
  if (out[0] != MANY_FAULTS) {
    return 2;
  }
  out[2] = faults;
  return 3;
}
#endif

// Whether a class fails a probe. Host tests only.
inline bool fails(const Dictionary& dictionary, uint16_t fault, uint8_t probe) {
  Probes::Set set;
  probesOf(dictionary, fault, set);
  return set.has(probe);
}

// How many bytes of the members a class has: a loop that goes through the
// classes in order adds them up from 0, which is faster than asking
// firstMemberOf().
inline uint8_t classSize(const Dictionary& dictionary, uint16_t fault) {
  return pgm_read_byte_far(dictionary.classSizes + fault);
}

// The members of a class are those from its first byte of the members up to
// the first of the next class, read with readMember().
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

// The member at byte `at` of the members; `at` moves on past it.
__attribute__((noinline)) inline Member readMember(const Dictionary& dictionary, uint16_t& at) {
  const uint_farptr_t from = dictionary.members + at;
  const uint8_t code = pgm_read_byte_far(from);
  Member member = {code, 1};
  uint8_t length = 1;
  if (code >= dictionary.partCount) {
    member.part = pgm_read_byte_far(from + 1);
    length = 2;
    if (code != MANY_FAULTS) {
      member.faults = (uint8_t)(code - dictionary.partCount + 2);
    } else {
      member.faults = pgm_read_byte_far(from + 2);
      length = 3;
    }
  }
  at = (uint16_t)(at + length);
  return member;
}

}  // namespace FaultDictionary

#endif  // FAULT_DICTIONARY_H
