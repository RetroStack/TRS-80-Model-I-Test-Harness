#ifndef EI_CHECKS_H
#define EI_CHECKS_H

// The checks of an Expansion Interface, with or without a Model I on its
// cable.
//
// Two rules shape them (docs/constraints.md, sections 15 and 20):
//
//  - Nothing is written to 37E0-37FF. A write there selects drives, sends a
//    byte to a printer or a command to the floppy controller. Everything
//    here is a read, and the RAM is at 8000-FFFF.
//  - A bus that nothing drives reads whatever the harness's pull-ups make
//    of it, so a register that merely reads "the right value" proves
//    nothing. What is judged is what a floating bus cannot do: a bit that
//    changes with time, a line that moves with it, and memory that keeps two
//    different bytes. The printer's and the floppy controller's status are
//    read and shown, not judged.
//
// The clock: a 4 MHz crystal divided down to 40 Hz sets a latch every
// 25 ms. The latch pulls INT* low and shows as bit 7 of 37E0; the end of a
// read of 37E0 clears it. A0, A1 and A4 are not decoded there, so 37F0 is
// the same register. The floppy controller's own request is on the same
// INT* line and shows as bit 6; reading its status at 37EC answers it.
//
// `io` runs the bus while the harness holds it:
//   read(address), write(address, value), pull(value)   as in Probes.h
//   pause(ms), millis()                                  time passing
//   intLow()        whether INT* is low, read with the harness's own pull-up
//                   on: with no Model I nothing else pulls the line up
//
// No Arduino dependency: test/test_ei_checks runs them on the model of the
// interface generated from its netlist.

#include <stdint.h>

#include "./Probes.h"

namespace EiChecks {

const uint16_t STATUS =
    MemoryMap::EI_IO_FIRST;             // bit 7: the clock asks. Bit 6: the floppy controller
const uint16_t STATUS_MIRROR = 0x37F0;  // the same register, A4 set
const uint16_t NO_REGISTER = 0x37E4;    // nothing is read here
const uint16_t PRINTER = 0x37E8;        // the printer's status, bits 7 to 4
const uint16_t FLOPPY = 0x37EC;         // the floppy controller's status
const uint8_t CLOCK_BIT = 0x80;
const uint8_t TICK_WAIT_MS = 30;  // a tick comes every 25 ms
const uint16_t RATE_WINDOW_MS = 1000;
const uint8_t RATE = 40;
const uint8_t RATE_SLACK = 2;  // the window is cut by the harness's own clock

struct Clock {
  bool clears;       // bit 7 of 37E0 is 0 right after a read of it
  bool sets;         // and 1 again within 30 ms
  bool mirror;       // both, at 37F0
  bool keptAsked;    // false when the bit never came: nothing to keep
  bool kept;         // reads of 37E4, 37E8 and 37EC leave the bit set
  bool decoded;      // so do reads that differ from 37E0 in one decoded line
  bool highLines;    // and reads of 3FE0, 77E0 and B7E0
  bool intFollows;   // INT* goes low when the clock asks
  bool intReleased;  // and is let go by the read that answers it
  uint16_t ticks;    // times INT* asked in one second
};

// The bit right after a read: 0, unless a tick fell just then - so once
// more. Asked with the pull-ups on: a line nothing drives reads 1.
template <typename Io>
bool clearsAt(Io& io, uint16_t address) {
  io.pull(0xFF);
  io.read(address);
  return (io.read(address) & CLOCK_BIT) == 0 || (io.read(address) & CLOCK_BIT) == 0;
}

// The bit within 30 ms of having been cleared: 1. Asked with the lines
// discharged and the pull-ups off: a line nothing drives reads 0.
//
// Read once, after the 30 ms: a tick latches until it is read, and a read
// in the meantime would lose one. Its strobe holds the first flip-flop set,
// so a 40 Hz edge that falls during it never sets the bit, and the next one
// can come after the 30 ms (docs/reference/expansion-interface.md).
template <typename Io>
bool setsAt(Io& io, uint16_t address) {
  io.pull(0x00);
  io.pause(TICK_WAIT_MS);
  return (io.read(address) & CLOCK_BIT) != 0;
}

// The clock, its bit and its interrupt: about 1.2 seconds.
template <typename Io>
void checkClock(Io& io, Clock& clock) {
  // The floppy controller comes up with a request of its own on INT*.
  // Answered, the line is the clock's alone.
  io.read(FLOPPY);

  clock.clears = clearsAt(io, STATUS);
  clock.sets = setsAt(io, STATUS);
  clock.mirror = clearsAt(io, STATUS_MIRROR) && setsAt(io, STATUS_MIRROR);

  // Reading the registers next to it must not answer the clock. Answered,
  // then 30 ms in which a tick has to fall: the clock is asking again, and
  // has to go on asking through those reads. That says something only of a
  // bit that comes and goes. INT* is not asked what the bit is doing: a
  // line that is held would say "asking" at once.
  clock.keptAsked = clock.clears && clock.sets;
  clock.kept = false;
  if (clock.keptAsked) {
    io.read(STATUS);
    io.pause(TICK_WAIT_MS);
    io.read(NO_REGISTER);
    io.read(PRINTER);
    io.read(FLOPPY);
    io.pull(0x00);
    clock.kept = (io.read(STATUS) & CLOCK_BIT) != 0;
  }

  // The same with each line that is high in 37E0 - A5 to A10, A12 and A13,
  // which its select decodes - low once: 37C0, 37A0, 3760, 36E0, 35E0,
  // 33E0, 27E0, 17E0. Where one of them is not decoded, that read is a read
  // of 37E0 and answers the clock. None of them is in 37E0-37FF: they are
  // between the ROM and the keyboard, or in the ROM.
  clock.decoded = false;
  if (clock.keptAsked) {
    io.read(STATUS);
    io.pause(TICK_WAIT_MS);
    for (uint8_t line = 0; line < 16; line++) {
      const uint16_t bit = (uint16_t)(1U << line);
      if ((STATUS & bit) != 0) {
        io.read((uint16_t)(STATUS & ~bit));
      }
    }
    io.pull(0x00);
    clock.decoded = (io.read(STATUS) & CLOCK_BIT) != 0;
  }

  // And each line that is low in 37E0 and decoded all the same - A11, A14
  // and A15 - high once: 3FE0, 77E0, B7E0. Video RAM, the main board's
  // memory and the interface's own answer there, or nothing does.
  clock.highLines = false;
  if (clock.keptAsked) {
    static const uint16_t HIGH_LINES[] PROGMEM = {0x0800, 0x4000, 0x8000};
    io.read(STATUS);
    io.pause(TICK_WAIT_MS);
    for (uint8_t i = 0; i < 3; i++) {
      io.read((uint16_t)(STATUS | pgm_read_word(&HIGH_LINES[i])));
    }
    io.pull(0x00);
    clock.highLines = (io.read(STATUS) & CLOCK_BIT) != 0;
  }

  // INT*: let go by a read of 37E0 - unless a tick fell just then, so once
  // more - and low again within 30 ms.
  io.read(STATUS);
  clock.intReleased = !io.intLow();
  if (!clock.intReleased) {
    io.read(STATUS);
    clock.intReleased = !io.intLow();
  }
  clock.intFollows = false;
  for (uint8_t ms = 0; ms < TICK_WAIT_MS && !clock.intFollows; ms++) {
    io.pause(1);
    clock.intFollows = io.intLow();
  }

  // How often it asks in a second, counted on INT*, each request answered.
  clock.ticks = 0;
  io.read(STATUS);
  const uint32_t start = io.millis();
  while ((uint32_t)(io.millis() - start) < RATE_WINDOW_MS) {
    if (io.intLow()) {
      clock.ticks++;
      io.read(STATUS);
    }
    io.pause(1);
  }
}

// What the count says.
enum class Rate : uint8_t {
  RIGHT,   // 40, give or take what the window's edges cost
  NONE,    // INT* never asked: the clock's chain, or the gate that drives the line
  ALWAYS,  // INT* asked every time it was looked at: it is held low
  WRONG    // it asks, at another rate: a divider
};

inline Rate rateOf(uint16_t ticks) {
  if (ticks >= RATE - RATE_SLACK && ticks <= RATE + RATE_SLACK) {
    return Rate::RIGHT;
  }
  if (ticks == 0) {
    return Rate::NONE;
  }
  return ticks >= RATE_WINDOW_MS / 2 ? Rate::ALWAYS : Rate::WRONG;
}

inline bool passed(const Clock& clock) {
  return clock.clears && clock.sets && clock.mirror && clock.keptAsked && clock.kept &&
         clock.decoded && clock.highLines && clock.intFollows && clock.intReleased &&
         rateOf(clock.ticks) == Rate::RIGHT;
}

inline void note(const Clock& clock, Probes::Findings& findings) {
  findings.note(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_CLEARS), clock.clears);
  findings.note(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_SETS), clock.sets);
  findings.note(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_MIRROR), clock.mirror);
  if (clock.keptAsked) {
    findings.note(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_KEPT), clock.kept);
    findings.note(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_DECODED), clock.decoded);
    findings.note(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_HIGH_LINES), clock.highLines);
  }
  findings.note(Probes::id(Probes::EI_CHECK, Probes::EI_INT_FOLLOWS), clock.intFollows);
  findings.note(Probes::id(Probes::EI_CHECK, Probes::EI_INT_RELEASED), clock.intReleased);
  findings.note(Probes::id(Probes::EI_CHECK, Probes::EI_TIMER_RATE),
                rateOf(clock.ticks) == Rate::RIGHT);
}

// ---------------------------------------------------------------------------
// RAM
// ---------------------------------------------------------------------------

// The interface's two banks, as Probes.h counts banks of DRAM from 4000.
const uint8_t FIRST_BANK = 1;  // 8000
const uint8_t BANKS = 2;       // and C000

inline uint16_t bankStart(uint8_t bank) {
  return (uint16_t)(Probes::DRAM + (FIRST_BANK + bank) * Probes::DRAM_BANK_BYTES);
}

struct Bank {
  bool answers;   // memory is there
  uint8_t wrong;  // and these bits of it did not keep what was written
};

// Whether memory answers at an address at all. Two bytes that differ in
// every bit go to two cells next to each other. Memory returns them, but
// for a bit that is at fault. A bus that nothing drives returns the same for
// both: what its lines hold, the last byte written as their charge or
// nothing (docs/constraints.md, section 20). With five bits
// or more of the eight coming back different, it is memory. What the cells
// held is put back.
template <typename Io>
bool memoryAnswers(Io& io, uint16_t address) {
  const uint8_t first = io.read(address);
  const uint8_t second = io.read((uint16_t)(address + 1));
  io.write(address, 0xA5);
  io.write((uint16_t)(address + 1), 0x5A);
  uint8_t differ = (uint8_t)(io.read(address) ^ io.read((uint16_t)(address + 1)));
  io.write(address, first);
  io.write((uint16_t)(address + 1), second);
  uint8_t count = 0;
  for (; differ != 0; differ = (uint8_t)(differ & (differ - 1))) {
    count++;
  }
  return count >= 5;
}

// One bank, 0 or 1. A bank where nothing answers is not judged: an
// interface may have 32K, 16K or no memory at all, and nothing here knows
// which. Where memory answers, each bit of it is a probe of Probes.h.
template <typename Io>
void checkBank(Io& io, uint8_t bank, Bank& result, Probes::Findings& findings) {
  result.answers = memoryAnswers(io, bankStart(bank));
  result.wrong = 0;
  if (result.answers) {
    result.wrong = Probes::cellFaults(io, bankStart(bank), Probes::DRAM_ADDRESS_LINES);
    findings.noteBits(Probes::DRAM_BIT, (uint8_t)((FIRST_BANK + bank) * 8), 0xFF, result.wrong);
  }
}

// ---------------------------------------------------------------------------
// Shown, not judged
// ---------------------------------------------------------------------------

// The printer's status at 37E8: four bits, all active low, and four lines
// nobody drives. With no printer the inputs of the buffer float high and
// the read is F0 in its top four bits: "busy, out of paper, not selected,
// fault". That is the reading of no printer, not of a fault.
struct Status {
  uint8_t value;   // read with the pull-ups on
  uint8_t driven;  // the bits something drives
};

template <typename Io>
Status statusAt(Io& io, uint16_t address) {
  Status status;
  status.driven = Probes::drivenBits(io, address);  // leaves the pull-ups on
  status.value = io.read(address);
  return status;
}

}  // namespace EiChecks

#endif  // EI_CHECKS_H
