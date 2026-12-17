#ifndef EI_WRITE_PATH_H
#define EI_WRITE_PATH_H

// Three things EI Check shows and does not judge, beside the checks of
// EiChecks.h (docs/architecture/ei-test-design.md): the write path in both
// orders of WR* and RAS* (step 5), the printer's status read a hundred
// times (section 6), and with a Model I the overlap marker (section 2).
//
// The write path. The interface makes its RAM's RAS*, MUX and CAS* from the
// Model I's RAS* alone: J2 pin 1 through Z38 into Z37, a delay line
// (DDU-4-7835) whose three taps are its RAS*, the MUX of Z35/Z36 and CAS*;
// the bus's CAS* and MUX do not reach its sixteen 4116s. Their WE is the
// bus's WR* (Z30, Z27), their data in the bus's lines through the half of
// Z29/Z31 that is always on; the other half drives the bus only while RD*
// is low (TRS80_M1_Info: netlists/ei.md, docs/schematics-model-1-ei-rev-d.md
// sheets 2, 11 and 12). The library's write (Model1.writeMemory) lowers WR*
// about half a microsecond after RAS*: on the interface CAS* may have fallen
// by then, a late write, which a 4116 takes as well - the data are on the
// bus before RAS* falls, and the chips' output fights nothing while RD* is
// high. WR*
// before RAS* (Model1Io::writeWrFirst()) is the early write, the data
// latched as CAS* falls: a 4116 does not look at WE as RAS* falls, and the
// address is on the bus before WR* goes low, so no decode of 37E0-37FF can
// see it (constraints, section 14). Both are cycles a 4116 takes on paper;
// which one a board keeps depends on the taps' delays, which the reference
// does not give - that is what the check is for. The reference has one
// interface, the Rev D reconstruction; a later "Redesigned PCB" is not
// drawn. The Model I's board does not change the order: on Rev D, E and G
// TEST* turns off its RAS* buffer and the harness's RAS* reaches J2 as it
// is; a Rev A keeps driving the line (constraints, section 19).
//
// What is read. A byte written in either order is read back with the bus
// pulled to the byte before it: a line nothing drives reads that, and a
// write that nothing kept reads as not kept, whatever the bus's charge
// (ei-test-design.md, "never use a RAM write/read-back as a presence
// probe"). Kept is five bits of eight or more, as EiChecks::memoryAnswers()
// counts: a chip out of its socket leaves seven, and EI Check's bank check
// names it.
//
// Where neither order is kept, the reads still say whether memory is
// there: a chip drives its cell's 0 bits, and Z29/Z31 drive FF for empty
// sockets - their inputs float high. So "reads answer, writes do not" is a
// line driven LOW at the cell. A cell that holds FF reads as an empty
// socket: one cell cannot tell them apart.
//
// `io` runs the bus while the harness holds it:
//   read(address), write(address, value), pull(value)   as in Probes.h
//   writeWrFirst(address, value)   the write with WR* low before RAS* falls
//
// No Arduino dependency: test/test_ei_write_path runs it on fake banks.

#include <stdint.h>

#include "./Bits.h"
#include "./EiChecks.h"
#include "./Probes.h"

namespace EiWritePath {

// What one bank's cell keeps.
enum class Kept : uint8_t {
  BOTH,        // either order
  RAS_FIRST,   // only the library's: RAS*, then WR*
  WR_FIRST,    // only WR* before RAS*: the library's writes - EI RAM's, EI
               // Check's own - do not reach the chips. The Rev D risk
  READS_ONLY,  // neither, and the reads answer: reads answer, writes do not
  NOTHING      // neither, and no memory answers a read
};

struct Bank {
  bool rasFirst;   // a byte written RAS* first was kept
  bool wrFirst;    // and one written WR* first
  uint8_t driven;  // the data lines something drives at the cell
  uint8_t value;   // the cell, read with the pull-ups on
};

const uint8_t KEPT_BITS = 5;

// A write of the inverse of `before` kept: five bits or more changed.
inline bool kept(uint8_t before, uint8_t after) {
  return bitCount((uint8_t)(before ^ after)) >= KEPT_BITS;
}

// A line driven LOW at the cell: a chip puts out a 0 there.
inline bool readsAnswer(const Bank& bank) {
  return (bank.driven & (uint8_t)~bank.value) != 0;
}

inline Kept keptOf(const Bank& bank) {
  if (bank.rasFirst) {
    return bank.wrFirst ? Kept::BOTH : Kept::RAS_FIRST;
  }
  if (bank.wrFirst) {
    return Kept::WR_FIRST;
  }
  return readsAnswer(bank) ? Kept::READS_ONLY : Kept::NOTHING;
}

// Whether it says more than EI Check's bank line: one order lost, or reads
// that answer where no write was kept. Both kept is a working path, and
// nothing at all a bank with no memory - "nothing answers" says that.
inline bool notable(Kept kept) {
  return kept != Kept::BOTH && kept != Kept::NOTHING;
}

// One bank, 0 or 1, at its first byte; what the cell held is put back, in
// an order it keeps. The WR*-first byte is the inverse of what the cell
// holds then: where the library's order was kept, the byte it had - so
// that write puts it back. Out of line: EI Check calls it for each bank.
template <typename Io>
__attribute__((noinline)) void check(Io& io, uint8_t bank, Bank& result) {
  const uint16_t cell = EiChecks::bankStart(bank);
  result.driven = Probes::drivenBits(io, cell);  // leaves the pull-ups on
  const uint8_t saved = io.read(cell);
  result.value = saved;
  io.write(cell, (uint8_t)~saved);
  io.pull(saved);
  const uint8_t between = io.read(cell);
  result.rasFirst = kept(saved, between);
  io.writeWrFirst(cell, (uint8_t)~between);
  io.pull(between);
  result.wrFirst = kept(between, io.read(cell));
  if (!result.rasFirst && result.wrFirst) {
    io.writeWrFirst(cell, saved);
  } else {
    io.write(cell, saved);
  }
}

// ---------------------------------------------------------------------------
// The printer's status, a hundred times
// ---------------------------------------------------------------------------

const uint8_t STATUS_READS = 100;

// How many of a hundred more reads of a status register differ from `first`
// in what they read or in the lines driven: a buffer that comes and goes.
template <typename Io>
uint8_t statusDiffers(Io& io, uint16_t address, const EiChecks::Status& first) {
  uint8_t differ = 0;
  for (uint8_t i = 0; i < STATUS_READS; i++) {
    const EiChecks::Status again = EiChecks::statusAt(io, address);
    if (again.value != first.value || again.driven != first.driven) {
      differ++;
    }
  }
  return differ;
}

// ---------------------------------------------------------------------------
// The overlap marker
// ---------------------------------------------------------------------------

// Two markers at once: at 4000, the Model I's first byte of DRAM, and at
// 8000, the interface's. An interface that also takes 4000-7FFF - its
// decoder's output for that range (Z40 pin 5) is not connected - writes the
// second into the cell it gives 4000 too, and both drive the bus there.
// Each read follows the other marker on the bus, so a cell that does not
// answer cannot read as its own. Asked where 8000 answers; false, with
// nothing read, where 4000 does not keep its marker alone - no Model I
// memory there to speak of. Both cells are put back.
const uint16_t MODEL_I_CELL = Probes::DRAM;
const uint8_t MODEL_I_MARK = 0x5A;
const uint8_t EI_MARK = 0xA5;

struct Overlap {
  uint8_t modelI;  // 4000, read after both were written
  uint8_t ei;      // 8000
};

template <typename Io>
bool overlap(Io& io, Overlap& read) {
  const uint16_t eiCell = EiChecks::bankStart(0);
  const uint8_t modelI = io.read(MODEL_I_CELL);
  const uint8_t ei = io.read(eiCell);
  io.write(MODEL_I_CELL, MODEL_I_MARK);
  io.pull(EI_MARK);
  const bool answers = io.read(MODEL_I_CELL) == MODEL_I_MARK;
  if (answers) {
    io.write(eiCell, EI_MARK);
    read.modelI = io.read(MODEL_I_CELL);
    read.ei = io.read(eiCell);
    io.write(eiCell, ei);
  }
  io.write(MODEL_I_CELL, modelI);
  return answers;
}

inline bool independent(const Overlap& read) {
  return read.modelI == MODEL_I_MARK && read.ei == EI_MARK;
}

}  // namespace EiWritePath

#endif  // EI_WRITE_PATH_H
