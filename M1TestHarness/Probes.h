#ifndef PROBES_H
#define PROBES_H

// What the harness can find out about the machine, one yes or no at a time.
//
// A probe is one outcome of a test: "data line 3 is not held low", "bit 3 of
// the main board's memory keeps what is written to it", "the mode latch reads
// back". A test produces several. The diagnosis (Diagnosis.h) works on
// probes: which of them passed, which failed, and - from a table computed
// with a model of the board - which fault of which part each of them would
// have caught.
//
// The quick probes at the end of this file are what that table is computed
// from, and what the firmware runs: the same code in both places, a few
// hundred bus cycles each, on a fixed set of addresses. They are no
// substitute for the test suites. They are what can be said for certain
// about a fault on a pin, quickly.
//
// No Arduino dependency (FlashData.h stands in for flash access on the
// host): test/test_probes runs the quick probes on the board model.

#include <stdint.h>

#include "./FlashData.h"
#include "./memory_map.h"

namespace Probes {

// The probes come in groups, each a run of numbers: the group and an index
// into it name a probe.
enum Group : uint8_t {
  DATA_NOT_HIGH,     // data line n is not held high          (bus check)
  DATA_NOT_LOW,      // data line n is not held low
  ADDRESS_NOT_HIGH,  // address line n
  ADDRESS_NOT_LOW,
  CONTROL_NOT_HIGH,  // RAS*, MUX, CAS*, RD*, WR*, IN*, OUT*, as ControlLine counts them
  CONTROL_NOT_LOW,
  OTHER_LINE,      // the lines the bus is not run with: see OtherLine
  ROM_AREA,        // ROM area A, B, C reads the contents of a known ROM
  ROM_DRIVEN,      // where the ROM is, all eight data lines are driven
  VIDEO_BIT,       // video RAM keeps bit n at every address - or, for a bit
                   // that is not stored, makes it from bits 5 and 7
  DRAM_BIT,        // bank * 8 + n: that bank of DRAM keeps bit n
  MODE_LATCH,      // port FF: the display width written reads back
  CASSETTE_LATCH,  // port FF: the cassette flip-flop is clear after a write
  KEYBOARD_REST,   // with no key down, bit n of every keyboard row reads 0, driven
  GAP_3000,        // nothing answers at 3000-37DF
  EI_CHECK,        // the Expansion Interface's clock and interrupt: see EiProbe
  GAP_3400,        // nothing answers at 3400-37DF: asked in place of GAP_3000 on
                   // the Japanese boards, whose ROM socket D is at 3000-33FF
  EI_FLOPPY,       // the Expansion Interface's floppy controller, drive select and
                   // printer port, written to: see EiFloppy (EI Writes)
  KEY_ROW,         // a key of row n went down (the keyboard test)
  KEY_COLUMN,      // a key of column n went down
  GROUP_COUNT
};

// The probes of OTHER_LINE. The first is asked before anything is driven:
// with TEST* held low by something else the bus cannot be taken, and no
// other probe runs.
enum OtherLine : uint8_t {
  TEST_NOT_LOW,     // before the harness drives it, TEST* is high
  TEST_NOT_HIGH,    // driven low by the harness, TEST* reads low
  WAIT_NOT_LOW,     // WAIT*, let go, is high
  INT_NOT_LOW,      // INT*, let go, is high (not so while an Expansion Interface asks)
  INT_ACK_NOT_LOW,  // INT_ACK*, which the Model I drives at all times, is high
  SYS_RES_NOT_LOW,  // SYS_RES* is high with nobody at the RESET button
  OTHER_LINE_COUNT
};

// The probes of EI_CHECK, which EiChecks.h asks. None of them can be passed
// by a bus that nothing drives: each needs a bit, or a line, that changes
// with time.
enum EiProbe : uint8_t {
  EI_TIMER_CLEARS,      // bit 7 of 37E0 is 0 right after a read of 37E0
  EI_TIMER_SETS,        // and 1 again within 30 ms
  EI_TIMER_MIRROR,      // both, at 37F0: A4 is not decoded
  EI_TIMER_KEPT,        // reads of 37E4, 37E8 and 37EC leave the bit set
  EI_TIMER_DECODED,     // so do reads of 37C0, 37A0, 3760, 36E0, 35E0, 33E0, 27E0
                        // and 17E0: each line that is high in 37E0 is decoded
  EI_INT_FOLLOWS,       // INT* goes low when the clock asks
  EI_INT_RELEASED,      // and is let go by the read that answers it
  EI_TIMER_RATE,        // the clock asks 40 times in a second
  EI_TIMER_HIGH_LINES,  // reads of 3FE0, 77E0 and B7E0 leave the bit set: A11, A14
                        // and A15, low in 37E0, are decoded as well
  EI_CHECK_COUNT
};

// The probes of EI_FLOPPY, which EiWrites.h asks after the operator has
// agreed to its writes. The printer's four need the loopback plug.
enum EiFloppy : uint8_t {
  FDC_STATUS_DRIVEN,  // no drive selected, Force Interrupt sent: the controller's
                      // status drives all eight lines, NOT READY and not busy
  FDC_LOW_BITS,       // the track, sector and data registers keep bits 0-3 (Z50)
  FDC_HIGH_BITS,      // and bits 4-7 (Z51)
  FDC_APART,          // the three hold three values at once, and the controller is
                      // idle after Force Interrupt
  FDC_DRIVE_0,        // selecting drive n alone makes READY, and none undoes it
  FDC_DRIVE_1,
  FDC_DRIVE_2,
  FDC_DRIVE_3,
  FDC_MOTOR_HOLDS,     // READY still there 1.5 s after drive 0 was selected
  FDC_MOTOR_RELEASES,  // and gone within 5 s: the motor timer
  FDC_WRITES_APART,    // writes to 37E4 and 37ED-37EF (and 37E8) leave READY alone
  PRINTER_LOOP_0,      // through the loopback plug: D(n) written to 37E8 comes back
  PRINTER_LOOP_1,      // on D(7-n) of a read of it
  PRINTER_LOOP_2,
  PRINTER_LOOP_3,
  EI_FLOPPY_COUNT
};

const uint8_t DRAM_BANKS = 3;

const uint8_t GROUP_SIZE[GROUP_COUNT] PROGMEM = {
    8, 8,  16, 16, 7, 7, OTHER_LINE_COUNT, 3, 1,
    8, 24, 1,  1,  8, 1, EI_CHECK_COUNT,   1, EI_FLOPPY_COUNT,
    8, 8};

const uint8_t COUNT = 156;

// The number of a probe.
inline uint8_t id(Group group, uint8_t index = 0) {
  uint8_t first = 0;
  for (uint8_t g = 0; g < (uint8_t)group; g++) {
    first = (uint8_t)(first + pgm_read_byte(&GROUP_SIZE[g]));
  }
  return (uint8_t)(first + index);
}

// The group a probe is in, and its index there.
inline Group groupOf(uint8_t probe, uint8_t& index) {
  uint8_t g = 0;
  for (; g < GROUP_COUNT - 1; g++) {
    const uint8_t size = pgm_read_byte(&GROUP_SIZE[g]);
    if (probe < size) {
      break;
    }
    probe = (uint8_t)(probe - size);
  }
  index = probe;
  return (Group)g;
}

// A set of probes.
struct Set {
  static const uint8_t BYTES = (COUNT + 7) / 8;
  uint8_t bits[BYTES];

  void clear() {
    for (uint8_t i = 0; i < BYTES; i++) {
      bits[i] = 0;
    }
  }
  __attribute__((noinline)) void add(uint8_t probe) {
    bits[probe >> 3] = (uint8_t)(bits[probe >> 3] | (1 << (probe & 7)));
  }
  void remove(uint8_t probe) {
    bits[probe >> 3] = (uint8_t)(bits[probe >> 3] & ~(1 << (probe & 7)));
  }
  bool has(uint8_t probe) const {
    return (bits[probe >> 3] & (1 << (probe & 7))) != 0;
  }
  bool empty() const {
    for (uint8_t i = 0; i < BYTES; i++) {
      if (bits[i] != 0) {
        return false;
      }
    }
    return true;
  }
  bool meets(const Set& other) const {
    for (uint8_t i = 0; i < BYTES; i++) {
      if ((bits[i] & other.bits[i]) != 0) {
        return true;
      }
    }
    return false;
  }
  // How many probes are in the set.
  uint8_t count() const {
    uint8_t n = 0;
    for (uint8_t i = 0; i < BYTES; i++) {
      for (uint8_t b = bits[i]; b != 0; b = (uint8_t)(b & (b - 1))) {
        n++;
      }
    }
    return n;
  }
  // Only the probes that `other` has as well.
  void keep(const Set& other) {
    for (uint8_t i = 0; i < BYTES; i++) {
      bits[i] = (uint8_t)(bits[i] & other.bits[i]);
    }
  }
  // Without the probes of `other`.
  void remove(const Set& other) {
    for (uint8_t i = 0; i < BYTES; i++) {
      bits[i] = (uint8_t)(bits[i] & ~other.bits[i]);
    }
  }
  // With the probes of `other` as well.
  void addAll(const Set& other) {
    for (uint8_t i = 0; i < BYTES; i++) {
      bits[i] = (uint8_t)(bits[i] | other.bits[i]);
    }
  }
  bool operator==(const Set& other) const {
    for (uint8_t i = 0; i < BYTES; i++) {
      if (bits[i] != other.bits[i]) {
        return false;
      }
    }
    return true;
  }
};

// What a run of probes found: which of them ran, and which of those failed.
struct Findings {
  Set ran;
  Set failed;

  void clear() {
    ran.clear();
    failed.clear();
  }
  void note(uint8_t probe, bool passed) {
    ran.add(probe);
    if (!passed) {
      failed.add(probe);
    }
  }
  // The probe of a group by its index there.
  void note(Group group, uint8_t index, bool passed) {
    note(id(group, index), passed);
  }
  // One probe per bit of `wrong`: bit n of a group whose index is base + n.
  void noteBits(Group group, uint8_t base, uint8_t tested, uint8_t wrong) {
    for (uint8_t bit = 0; bit < 8; bit++) {
      if (tested & (1 << bit)) {
        note(id(group, (uint8_t)(base + bit)), (wrong & (1 << bit)) == 0);
      }
    }
  }
};

// ---------------------------------------------------------------------------
// The quick probes
//
// `bus` reads and writes memory and ports while the harness holds the bus:
//   read(address), write(address, value), in(port), out(port, value)
//   pull(value): what a data line that nothing drives will read next:
//       the Mega's pins put `value` on the lines for a moment and let go,
//       with their pull-ups on for the 1 bits. A line that is driven does
//       not care (docs/constraints.md, section 20). Switching the pull-ups
//       off is not enough for a 0: a line with nothing on it keeps its
//       charge, and would go on reading 1.
// ---------------------------------------------------------------------------

const uint16_t VIDEO_RAM = MemoryMap::VIDEO_RAM_START;
const uint8_t VIDEO_ADDRESS_LINES = 10;
const uint16_t DRAM = MemoryMap::DRAM_START;
const uint16_t DRAM_BANK_BYTES = 0x4000;
const uint8_t DRAM_ADDRESS_LINES = 14;
const uint8_t MODE_PORT = 0xFF;
const uint16_t KEYBOARD_ALL_ROWS = MemoryMap::KEYBOARD_FIRST | 0xFF;

// The data lines something drives at an address.
template <typename Bus>
uint8_t drivenBits(Bus& bus, uint16_t address) {
  bus.pull(0x00);
  const uint8_t low = bus.read(address);
  bus.pull(0xFF);
  const uint8_t high = bus.read(address);
  return (uint8_t)~(low ^ high);
}

// The cells at `base` and at `base` with one address line set, for each of
// `lines` address lines: a mask of the data bits that did not keep what was
// written. What the cells held is put back.
//
// Eight rounds. In round j of the first four, cell k gets all ones or all
// zeros by bit j of k, so that no two cells get the same four values: two
// that are the same cell through an address fault show. On top of that
// lies a pattern that sets any two data lines apart in one of the rounds,
// for two lines that are shorted to each other. The last four rounds are
// the first four inverted, so that every cell holds both values.
template <typename Bus>
uint8_t cellFaults(Bus& bus, uint16_t base, uint8_t lines) {
  static const uint8_t apart[4] PROGMEM = {0x00, 0x55, 0x33, 0x0F};
  const uint8_t cells = (uint8_t)(lines + 1);
  uint8_t saved[17];
  for (uint8_t k = 0; k < cells; k++) {
    saved[k] = bus.read(k == 0 ? base : (uint16_t)(base | (1U << (k - 1))));
  }
  uint8_t wrong = 0;
  for (uint8_t round = 0; round < 8; round++) {
    const uint8_t j = (uint8_t)(round & 3);
    const uint8_t flip = (uint8_t)(pgm_read_byte(&apart[j]) ^ (round >= 4 ? 0xFF : 0x00));
    for (uint8_t k = 0; k < cells; k++) {
      const uint8_t value = (uint8_t)((((k >> j) & 1) ? 0xFF : 0x00) ^ flip);
      bus.write(k == 0 ? base : (uint16_t)(base | (1U << (k - 1))), value);
    }
    for (uint8_t k = 0; k < cells; k++) {
      const uint8_t value = (uint8_t)((((k >> j) & 1) ? 0xFF : 0x00) ^ flip);
      wrong =
          (uint8_t)(wrong | (bus.read(k == 0 ? base : (uint16_t)(base | (1U << (k - 1)))) ^ value));
    }
  }
  for (uint8_t k = 0; k < cells; k++) {
    bus.write(k == 0 ? base : (uint16_t)(base | (1U << (k - 1))), saved[k]);
  }
  return wrong;
}

// Whether bit 6 of video RAM is what a stock board makes it: the NOR of
// bits 5 and 7 of the same byte, whatever was written to it.
template <typename Bus>
bool videoBit6IsMade(Bus& bus) {
  static const uint8_t values[6] PROGMEM = {0x00, 0x40, 0x20, 0x60, 0x80, 0xE0};
  const uint8_t saved = bus.read(VIDEO_RAM);
  bool made = true;
  for (uint8_t i = 0; i < 6; i++) {
    const uint8_t value = pgm_read_byte(&values[i]);
    bus.write(VIDEO_RAM, value);
    const bool expected = (value & 0xA0) == 0;
    made = made && ((bus.read(VIDEO_RAM) & 0x40) != 0) == expected;
  }
  bus.write(VIDEO_RAM, saved);
  return made;
}

// Video RAM. storesBit6: whether the board keeps bit 6 (a lower-case
// modification, or a Japanese board).
template <typename Bus>
void probeVideoRam(Bus& bus, bool storesBit6, Findings& findings) {
  const uint8_t wrong = cellFaults(bus, VIDEO_RAM, VIDEO_ADDRESS_LINES);
  findings.noteBits(VIDEO_BIT, 0, storesBit6 ? 0xFF : 0xBF, wrong);
  if (!storesBit6) {
    findings.note(VIDEO_BIT, 6, videoBit6IsMade(bus));
  }
}

// One 16K bank of DRAM, counted from 0 at 4000.
template <typename Bus>
void probeDram(Bus& bus, uint8_t bank, Findings& findings) {
  const uint8_t wrong =
      cellFaults(bus, (uint16_t)(DRAM + bank * DRAM_BANK_BYTES), DRAM_ADDRESS_LINES);
  findings.noteBits(DRAM_BIT, (uint8_t)(bank * 8), 0xFF, wrong);
}

// Port FF: the display width that is written reads back in bit 6, inverted,
// and the write clears the cassette flip-flop, bit 7. The width is left as
// it was found; cassette output and motor are written off, as they are at
// rest.
//
// A port that does not answer reads what its undriven lines hold: on the
// Mega's pins that can be the byte just written, kept as their charge, with
// bit 7 clear - the flip-flop would pass by silence. It is asked about only
// when the width has shown that the port answers.
template <typename Bus>
void probeModePort(Bus& bus, Findings& findings) {
  const uint8_t before = bus.in(MODE_PORT);
  bus.out(MODE_PORT, 0x08);
  const uint8_t wide = bus.in(MODE_PORT);
  bus.out(MODE_PORT, 0x00);
  const uint8_t normal = bus.in(MODE_PORT);
  bus.out(MODE_PORT, (before & 0x40) ? 0x00 : 0x08);
  const bool answers = (wide & 0x40) == 0 && (normal & 0x40) != 0;
  findings.note(MODE_LATCH, 0, answers);
  if (answers) {
    findings.note(CASSETTE_LATCH, 0, ((wide | normal) & 0x80) == 0);
  }
}

// The keyboard with nobody at it: all rows at once read 00, and driven so.
// A bit that reads 1 is a key held down, a column that is stuck - or no
// keyboard at all, where every bit follows the pull-ups. Read four times,
// at 38FF, 39FF, 3AFF and 3BFF: the keyboard answers in all of 3800-3BFF,
// whatever A8 and A9 are.
template <typename Bus>
void probeKeyboardAtRest(Bus& bus, Findings& findings) {
  uint8_t wrong = 0;
  for (uint8_t page = 0; page < 4; page++) {
    bus.pull(0xFF);
    wrong = (uint8_t)(wrong | bus.read((uint16_t)(KEYBOARD_ALL_ROWS | (page << 8))));
  }
  findings.noteBits(KEYBOARD_REST, 0, 0xFF, wrong);
}

// Where the ROM is, something drives all eight data lines; between the ROM
// and the keyboard nothing drives any. The second says something only on a
// machine that answers at all, so it is noted only when the first holds.
// `socketDAt3000`: a Japanese board, whose ROM socket D answers at
// 3000-33FF. The gap is 3400-37DF there, and a probe of its own.
template <typename Bus>
void probeDecoding(Bus& bus, Findings& findings, bool socketDAt3000 = false) {
  const bool romDrives = drivenBits(bus, MemoryMap::ROM_START) == 0xFF;
  findings.note(ROM_DRIVEN, 0, romDrives);
  if (!romDrives) {
    return;
  }
  if (socketDAt3000) {
    findings.note(GAP_3400, 0, drivenBits(bus, MemoryMap::ROM_END) == 0x00);
  } else {
    findings.note(GAP_3000, 0,
                  drivenBits(bus, MemoryMap::ROM_ABC_END) == 0x00 &&
                      drivenBits(bus, MemoryMap::ROM_END) == 0x00);
  }
}

}  // namespace Probes

#endif  // PROBES_H
