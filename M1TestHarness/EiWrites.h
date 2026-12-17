#ifndef EI_WRITES_H
#define EI_WRITES_H

// EI Writes: the checks of an Expansion Interface that have to write to its
// latches at 37E0-37FF - the floppy controller's registers, the drive
// select and its motor timer, and with a loopback plug the printer port.
// They run only after the operator has agreed to them (EiCheckConsole, its
// ASK mode), and write only what EiWriteList.h lists (docs/constraints.md,
// section 14).
//
// What keeps a write that goes astray harmless is that no drive is selected
// while the controller's registers are written. The FD1771 runs Restore,
// Seek and Step whether a drive is ready or not; with no drive selected a
// step pulse reaches none. So the registers are written only after a
// status that is driven says NOT READY with 37E0 cleared; anything else and
// they are left alone (`refused`).
//
// The paths (TRS80_M1_Info, schematics-model-1-ei-rev-d.md):
//  - the controller's registers: Z39's 37EC strobes, Z45's A0 and A1, and
//    the data through Z50 (bits 0-3) and Z51 (bits 4-7), two inversions
//    that cancel around the FD1771's inverted bus;
//  - the drive select: a write to 37E0 clocks Z47, whose outputs Z46A
//    gathers into the controller's READY - status bit 7, NOT READY, is 0
//    while a drive is selected; the same write triggers Z33B, whose 3 s
//    pulse holds Z47 out of reset (a drive's motor timer);
//  - the printer: a write to 37E8 latches D0-D3 into Z48, onto the port's
//    DATA1-4; the plug (3-21, 5-23, 7-25, 9-28) takes them to BUSY, OUT OF
//    PAPER, UNIT SELECT and FAULT, which Z49 puts on D7-D4 of a read of
//    37E8 - D0 comes back on D7, D3 on D4.
//
// `io` runs the bus while the harness holds it:
//   read(address), write(address, value), pull(value)   as in Probes.h
//   pause(ms), millis()                                  time passing
//
// No Arduino dependency: test/test_ei_writes runs them on a model of the
// interface that can be given faults.

#include <stdint.h>

#include "./EiWriteList.h"
#include "./Probes.h"
#include "./memory_map.h"

namespace EiWrites {

const uint16_t DRIVE_SELECT = MemoryMap::EI_DRIVE_SELECT;
const uint16_t CASSETTE_SELECT = MemoryMap::EI_CASSETTE_SELECT;
const uint16_t PRINTER = MemoryMap::EI_PRINTER;
const uint16_t COMMAND = MemoryMap::EI_FDC_COMMAND;  // written: a command; read: the status
const uint16_t TRACK = MemoryMap::EI_FDC_TRACK;
const uint16_t SECTOR = MemoryMap::EI_FDC_SECTOR;
const uint16_t DATA = MemoryMap::EI_FDC_DATA;

const uint8_t FORCE_INTERRUPT = 0xD0;
const uint8_t NOT_READY = 0x80;  // status bit 7
const uint8_t BUSY = 0x01;       // status bit 0
const uint8_t SECTOR_LIMIT = 0x1F;
const uint8_t SECTOR_RESTORED = 0x01;  // in place of a sector number above the limit
const uint8_t DRIVES = 4;
const uint8_t PRINTER_BITS = 4;

const uint16_t MOTOR_HOLDS_MS = 1500;     // READY still there this long after the select
const uint16_t MOTOR_RELEASES_MS = 5000;  // and gone within this long (2.97 s nominal)
const uint8_t MOTOR_POLL_MS = 20;

// What a run found.
struct Result {
  bool unlisted;        // a write the list does not have was asked for, and not made
  bool statusDriven;    // with 37E0 cleared and Force Interrupt sent, the status drives
                        // all eight lines, says NOT READY and is not busy
  bool refused;         // the registers were not written: the status is not that
  bool walked;          // the registers were written
  uint8_t badBits;      // the data bits that did not read back, from the track, sector
                        // and data registers (the sector register's bits 5-7 not asked)
  bool apart;           // the three registers held three values at once
  bool busyClears;      // after the walk Force Interrupt leaves the controller idle
  bool writesApart;     // writes to 37ED-37EF (and 37E8) leave READY alone
  uint8_t drives;       // bit n: selecting drive n alone makes READY, and 00 undoes it
  bool cassetteApart;   // a write to 37E4 leaves READY alone
  bool printerAsked;    // the operator said the plug is fitted
  bool printerSeen;     // and the port answered: not every read F0
  uint8_t printerBits;  // bit n: D(n) written came back on D(7-n), in every pattern
  bool motorHolds;      // READY still there 1.5 s after the select
  bool motorReleases;   // and gone within 5 s
  uint16_t motorMs;     // when it went; MOTOR_RELEASES_MS when it did not
};

// A write, if the list has it: never anything else.
template <typename Io>
void put(Io& io, Result& result, uint16_t address, uint8_t value) {
  if (!EiWriteList::allowed(address, value)) {
    result.unlisted = true;
    return;
  }
  io.write(address, value);
}

// The status, and whether every line of it is driven.
template <typename Io>
uint8_t status(Io& io, bool& driven) {
  driven = Probes::drivenBits(io, COMMAND) == 0xFF;
  return io.read(COMMAND);
}

template <typename Io>
bool ready(Io& io) {
  bool driven = false;
  const uint8_t value = status(io, driven);
  return driven && (value & NOT_READY) == 0;
}

// A register written and read back: the bits that came back wrong or not
// driven.
template <typename Io>
uint8_t writeBack(Io& io, Result& result, uint16_t address, uint8_t value) {
  put(io, result, address, value);
  const uint8_t driven = Probes::drivenBits(io, address);
  const uint8_t read = io.read(address);
  return (uint8_t)((read ^ value) | (uint8_t)~driven);
}

// The registers one by one: walking ones and zeros, all clear, all set and
// the two checkerboards on track and data; the same within five bits on
// the sector register. Then all three at once, twice.
template <typename Io>
void walkRegisters(Io& io, Result& result) {
  static const uint8_t SECTOR_VALUES[] PROGMEM = {0x01, 0x02, 0x04, 0x08, 0x10, 0x1E, 0x1D,
                                                  0x1B, 0x17, 0x0F, 0x00, 0x1F, 0x15, 0x0A};
  uint8_t bad = 0;
  for (uint8_t bit = 0; bit < 8; bit++) {
    const uint8_t one = (uint8_t)(1 << bit);
    bad = (uint8_t)(bad | writeBack(io, result, TRACK, one) | writeBack(io, result, DATA, one));
    bad = (uint8_t)(bad | writeBack(io, result, TRACK, (uint8_t)~one) |
                    writeBack(io, result, DATA, (uint8_t)~one));
  }
  static const uint8_t WHOLE[] PROGMEM = {0x00, 0xFF, 0x55, 0xAA};
  for (uint8_t i = 0; i < sizeof(WHOLE); i++) {
    const uint8_t value = pgm_read_byte(&WHOLE[i]);
    bad = (uint8_t)(bad | writeBack(io, result, TRACK, value) | writeBack(io, result, DATA, value));
  }
  for (uint8_t i = 0; i < sizeof(SECTOR_VALUES); i++) {
    const uint8_t value = pgm_read_byte(&SECTOR_VALUES[i]);
    bad = (uint8_t)(bad | (writeBack(io, result, SECTOR, value) & SECTOR_LIMIT));
  }
  result.badBits = bad;

  // A0 and A1 tell the three apart: three values at once, then three others.
  static const uint8_t APART[2][3] PROGMEM = {{0x5A, 0x15, 0xA5}, {0xA5, 0x0A, 0x5A}};
  bool apart = true;
  for (uint8_t round = 0; round < 2; round++) {
    put(io, result, TRACK, pgm_read_byte(&APART[round][0]));
    put(io, result, SECTOR, pgm_read_byte(&APART[round][1]));
    put(io, result, DATA, pgm_read_byte(&APART[round][2]));
    apart = apart && io.read(TRACK) == pgm_read_byte(&APART[round][0]) &&
            (io.read(SECTOR) & SECTOR_LIMIT) == pgm_read_byte(&APART[round][1]) &&
            io.read(DATA) == pgm_read_byte(&APART[round][2]);
  }
  result.apart = apart;
}

// Writes elsewhere that must not reach 37E0: values with D0-D3 set, which
// would select drives there and make READY.
template <typename Io>
bool writesStayApart(Io& io, Result& result, bool plug) {
  static const uint16_t ELSEWHERE[] PROGMEM = {TRACK, SECTOR, DATA};
  bool apart = true;
  for (uint8_t i = 0; i < 3; i++) {
    put(io, result, pgm_read_word(&ELSEWHERE[i]), 0x0F);
    apart = apart && !ready(io);
  }
  if (plug) {  // every write to 37E8 strobes the printer: only with the plug
    put(io, result, PRINTER, 0x0F);
    apart = apart && !ready(io);
    put(io, result, PRINTER, 0x00);
  }
  return apart;
}

// The printer port through the plug: D(n) written comes back on D(7-n).
template <typename Io>
void loopPrinter(Io& io, Result& result) {
  static const uint8_t PATTERNS[] PROGMEM = {0x00, 0x0F, 0x01, 0x02, 0x04, 0x08};
  uint8_t good = 0x0F;
  bool allF0 = true;
  for (uint8_t i = 0; i < sizeof(PATTERNS); i++) {
    const uint8_t value = pgm_read_byte(&PATTERNS[i]);
    put(io, result, PRINTER, value);
    io.pull(0xFF);
    const uint8_t read = io.read(PRINTER);
    allF0 = allF0 && (read & 0xF0) == 0xF0;
    for (uint8_t bit = 0; bit < PRINTER_BITS; bit++) {
      const bool wrote = ((value >> bit) & 1) != 0;
      const bool came = ((read >> (7 - bit)) & 1) != 0;
      if (wrote != came) {
        good = (uint8_t)(good & ~(1 << bit));
      }
    }
  }
  put(io, result, PRINTER, 0x00);
  result.printerSeen = !allF0;
  result.printerBits = allF0 ? 0 : good;
}

// The whole run: about six seconds, most of it the motor timer.
template <typename Io>
void run(Io& io, bool plug, Result& result) {
  result.unlisted = false;
  result.walked = false;
  result.badBits = 0xFF;
  result.apart = false;
  result.busyClears = false;
  result.writesApart = false;
  result.drives = 0;
  result.cassetteApart = false;
  result.printerAsked = plug;
  result.printerSeen = false;
  result.printerBits = 0;
  result.motorHolds = false;
  result.motorReleases = false;
  result.motorMs = MOTOR_RELEASES_MS;

  // No drive, the controller idle: the status has to say NOT READY.
  put(io, result, DRIVE_SELECT, 0x00);
  put(io, result, COMMAND, FORCE_INTERRUPT);
  io.pause(1);
  bool driven = false;
  const uint8_t first = status(io, driven);
  result.statusDriven = driven && (first & NOT_READY) != 0 && (first & BUSY) == 0;
  result.refused = !result.statusDriven;

  if (!result.refused) {
    const uint8_t track = io.read(TRACK);
    const uint8_t sector = io.read(SECTOR);
    const uint8_t data = io.read(DATA);
    walkRegisters(io, result);
    result.walked = true;
    put(io, result, COMMAND, FORCE_INTERRUPT);
    io.pause(1);
    const uint8_t after = status(io, driven);
    result.busyClears = driven && (after & BUSY) == 0;
    result.writesApart = writesStayApart(io, result, plug);
    // What the registers held, put back: a sector number above the limit
    // as 01 - it is not a value the list allows.
    put(io, result, TRACK, track);
    put(io, result, SECTOR, sector <= SECTOR_LIMIT ? sector : SECTOR_RESTORED);
    put(io, result, DATA, data);
  }

  // One drive at a time; 37E4 while one is selected; then none.
  bool cassetteApart = true;
  for (uint8_t drive = 0; drive < DRIVES; drive++) {
    put(io, result, DRIVE_SELECT, (uint8_t)(1 << drive));
    const bool selected = ready(io);
    if (drive == 0 && selected) {
      put(io, result, CASSETTE_SELECT, 0x00);
      cassetteApart = ready(io);
    }
    put(io, result, DRIVE_SELECT, 0x00);
    if (selected && !ready(io)) {
      result.drives = (uint8_t)(result.drives | (1 << drive));
    }
  }
  result.cassetteApart = (result.drives & 1) != 0 && cassetteApart;

  if (plug) {
    loopPrinter(io, result);
  }

  // The motor timer, last: drive 0 selected, and nothing written to 37E0
  // again - each write starts the timer anew. READY has to hold for 1.5 s
  // and go within 5.
  put(io, result, DRIVE_SELECT, 0x01);
  const uint32_t start = io.millis();
  bool held = ready(io);
  bool released = false;
  uint16_t at = MOTOR_RELEASES_MS;
  while (!released) {
    const uint32_t elapsed = io.millis() - start;
    if (elapsed >= MOTOR_RELEASES_MS) {
      break;
    }
    if (!ready(io)) {
      released = true;
      at = (uint16_t)elapsed;
      break;
    }
    io.pause(MOTOR_POLL_MS);
  }
  result.motorHolds = held && at >= MOTOR_HOLDS_MS;
  result.motorReleases = held && released;
  result.motorMs = at;
}

// What a run says to the parts ledger. The registers' probes only where
// they were written; the motor's only where drive 0 made READY, without
// which there is no timer to watch; the printer's only where the plug was
// fitted and seen. 37E4 counts with the other writes where drive 0 was
// there to show it.
inline void note(const Result& result, Probes::Findings& findings) {
  findings.note(Probes::EI_FLOPPY, Probes::FDC_STATUS_DRIVEN, result.statusDriven);
  if (result.walked) {
    findings.note(Probes::EI_FLOPPY, Probes::FDC_LOW_BITS, (result.badBits & 0x0F) == 0);
    findings.note(Probes::EI_FLOPPY, Probes::FDC_HIGH_BITS, (result.badBits & 0xF0) == 0);
    findings.note(Probes::EI_FLOPPY, Probes::FDC_APART, result.apart && result.busyClears);
    findings.note(Probes::EI_FLOPPY, Probes::FDC_WRITES_APART,
                  result.writesApart && ((result.drives & 1) == 0 || result.cassetteApart));
  }
  for (uint8_t drive = 0; drive < DRIVES; drive++) {
    findings.note(Probes::EI_FLOPPY, (uint8_t)(Probes::FDC_DRIVE_0 + drive),
                  (result.drives & (1 << drive)) != 0);
  }
  if ((result.drives & 1) != 0) {
    findings.note(Probes::EI_FLOPPY, Probes::FDC_MOTOR_HOLDS, result.motorHolds);
    findings.note(Probes::EI_FLOPPY, Probes::FDC_MOTOR_RELEASES, result.motorReleases);
  }
  if (result.printerAsked && result.printerSeen) {
    findings.noteBits(Probes::EI_FLOPPY, Probes::PRINTER_LOOP_0, 0x0F,
                      (uint8_t)(~result.printerBits & 0x0F));
  }
}

}  // namespace EiWrites

#endif  // EI_WRITES_H
