#ifndef BOARDSIM_FLOPPY_CHIPS_H
#define BOARDSIM_FLOPPY_CHIPS_H

// The Expansion Interface's floppy controller as EI Writes meets it, and
// the one-shot that times its drive motors - each seen from its pins.
// BoardSim.h reads the pins and puts the outputs on their nets.
//
// No Arduino dependency. C++11.

#include <stdint.h>

#include "BoardDef.h"

namespace BoardSim {

// An FD1771 with no drive behind it: its four registers, its READY input
// and its interrupt request.
//
// What is modelled (Western Digital's data sheet):
//  - status bit 7, NOT READY, is the READY pin inverted; bit 0, BUSY, is
//    set from power-up - the restore the chip starts by itself cannot end
//    without a drive - until a Force Interrupt; no other status bit is;
//  - the track, sector and data registers, read while read enable is low
//    and written when write enable rises, with what the bus held while it
//    was low - on the board the buffers that bring the data let go of it
//    as write enable rises, in the same instant;
//  - a command written takes the interrupt request away; Force Interrupt
//    with no condition (D0) raises none and ends what was running; any
//    other command is "done" at once and leaves the request standing - no
//    command steps, seeks, reads or writes;
//  - a read of the status takes the request away; master reset clears it
//    and the registers.
struct FloppyController {
  static const uint8_t NOT_READY = 0x80;
  static const uint8_t BUSY = 0x01;
  static const uint8_t FORCE_INTERRUPT = 0xD0;

  uint8_t track;
  uint8_t sector;
  uint8_t data;
  bool busy;
  bool interruptRequest;
  uint8_t lastWrite;
  uint8_t written;  // what the bus held while write enable was low

  void powerUp() {
    track = 0xFF;
    sector = 0x01;
    data = 0x00;
    busy = true;
    interruptRequest = true;
    lastWrite = LEVEL_UNKNOWN;
    written = 0;
  }

  uint8_t status(bool ready) const {
    return (uint8_t)((ready ? 0 : NOT_READY) | (busy ? BUSY : 0));
  }

  // The levels are the pins': `read` and `write` are 0 while their strobe
  // is on. dataIn: what the bus holds, true (the chip's data pins are
  // inverted; whoever calls this turns them round). `ready`: the READY pin
  // high. Returns the register on the bus while it is read; `driving` says
  // whether.
  uint8_t step(bool selected, uint8_t read, uint8_t write, uint8_t address, uint8_t dataIn,
               bool reset, bool ready, bool& driving) {
    address = (uint8_t)(address & 3);
    if (reset) {
      track = 0;
      sector = 0;
      data = 0;
      busy = false;
      interruptRequest = false;
    } else if (selected && write == 0) {
      written = dataIn;
    } else if (selected && lastWrite == 0 && write == 1) {
      if (address == 0) {
        interruptRequest = written != FORCE_INTERRUPT;
        if (written == FORCE_INTERRUPT) {
          busy = false;
        }
      } else if (address == 1) {
        track = written;
      } else if (address == 2) {
        sector = written;
      } else {
        data = written;
      }
    }
    lastWrite = selected ? write : (uint8_t)1;
    driving = selected && read == 0 && !reset;
    const uint8_t value = address == 0   ? status(ready)
                          : address == 1 ? track
                          : address == 2 ? sector
                                         : data;
    if (driving && address == 0) {
      interruptRequest = false;
    }
    return value;
  }
};

// Half a 74LS123: a retriggerable one-shot. Q goes high, and stays high for
// the period its resistor and capacitor set (`periodNs`), when A falls with
// B high, when B rises with A low, or when CLR rises with A low and B high;
// each trigger starts the period again. CLR low holds Q low. It comes up
// low. Time is the board's, in nanoseconds: the pulse ends at `until`, and
// the board settles it then (Board::elapse).
struct Monostable123 {
  uint64_t periodNs;
  uint64_t until;  // when Q falls; 0: low
  uint8_t lastA;
  uint8_t lastB;
  uint8_t lastClr;

  void powerUp(uint64_t period) {
    periodNs = period;
    until = 0;
    lastA = LEVEL_UNKNOWN;
    lastB = LEVEL_UNKNOWN;
    lastClr = LEVEL_UNKNOWN;
  }

  bool q(uint64_t now) const {
    return until != 0 && now < until;
  }

  // The pins now; returns Q.
  bool step(uint8_t a, uint8_t b, uint8_t clr, uint64_t now) {
    if (until != 0 && now >= until) {
      until = 0;
    }
    if (clr == 0) {
      until = 0;
    } else {
      const bool aFalls = lastA == 1 && a == 0 && b == 1;
      const bool bRises = lastB == 0 && b == 1 && a == 0;
      const bool clrRises = lastClr == 0 && a == 0 && b == 1;
      if (aFalls || bRises || clrRises) {
        until = now + periodNs;
      }
    }
    lastA = a;
    lastB = b;
    lastClr = clr;
    return q(now);
  }
};

// A one-shot's period from its timing resistor and capacitor, as the data
// sheet gives it for large capacitors: 0.45 R C.
inline uint64_t monostablePeriodNs(double ohms, double farads) {
  return (uint64_t)(0.45 * ohms * farads * 1e9 + 0.5);
}

}  // namespace BoardSim

#endif  // BOARDSIM_FLOPPY_CHIPS_H
