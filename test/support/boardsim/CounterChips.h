#ifndef BOARDSIM_COUNTER_CHIPS_H
#define BOARDSIM_COUNTER_CHIPS_H

// The two counters of the Expansion Interface's timer chain, and its floppy
// disk controller as far as a bus tester meets it - each seen from its pins.
// BoardSim.h reads the pins and puts the outputs on their nets.
//
// No Arduino dependency. C++11.

#include <stdint.h>

namespace BoardSim {

// "Not seen yet": the first step of a chip finds no edge, whatever the level.
const uint8_t LEVEL_UNKNOWN = 2;

// A 7490: a divide-by-two and a divide-by-five, each counting on the falling
// edge of its own clock. Wired output to clock they divide by ten.
struct Divider7490 {
  uint8_t q0;     // the divide-by-two
  uint8_t fives;  // the divide-by-five: 0 to 4 on Q1 (low bit), Q2, Q3
  uint8_t lastCp0;
  uint8_t lastCp1;

  void powerUp(uint32_t seed) {
    q0 = (uint8_t)(seed & 1);
    fives = (uint8_t)((seed >> 1) % 5);
    lastCp0 = LEVEL_UNKNOWN;
    lastCp1 = LEVEL_UNKNOWN;
  }

  // reset0: both "reset to 0" inputs high; set9: both "set to 9" inputs high,
  // which wins. Returns Q0 in bit 0 up to Q3 in bit 3.
  uint8_t step(uint8_t cp0, uint8_t cp1, bool reset0, bool set9) {
    if (set9) {
      q0 = 1;
      fives = 4;
    } else if (reset0) {
      q0 = 0;
      fives = 0;
    } else {
      if (lastCp0 == 1 && cp0 == 0) {
        q0 = (uint8_t)(q0 ^ 1);
      }
      if (lastCp1 == 1 && cp1 == 0) {
        fives = (uint8_t)((fives + 1) % 5);
      }
    }
    lastCp0 = cp0;
    lastCp1 = cp1;
    return (uint8_t)(q0 | (fives << 1));
  }
};

// Half a 4518: a decade counter that counts on the rising edge of its clock
// while its enable is high - or on the falling edge of its enable while the
// clock is low, which is how a chain of them is wired: Q4 of one stage into
// the enable of the next.
struct Counter4518 {
  uint8_t count;  // 0 to 9 on Q1 (low bit) to Q4
  uint8_t lastClock;
  uint8_t lastEnable;

  void powerUp(uint32_t seed) {
    count = (uint8_t)(seed % 10);
    lastClock = LEVEL_UNKNOWN;
    lastEnable = LEVEL_UNKNOWN;
  }

  uint8_t step(uint8_t clock, uint8_t enable, bool reset) {
    if (reset) {
      count = 0;
    } else if ((lastClock == 0 && clock == 1 && enable == 1) ||
               (lastEnable == 1 && enable == 0 && clock == 0)) {
      count = (uint8_t)((count + 1) % 10);
    }
    lastClock = clock;
    lastEnable = enable;
    return count;
  }
};

// An FD1771 with no drive behind it, as far as reading its registers goes.
//
// What is modelled: four registers at A1 A0 (status, track, sector, data),
// read while chip select and read enable are low; a write taken when write
// enable rises; and the interrupt request, which a read of the status
// register or a write of a command takes away. Master reset clears the
// registers.
//
// What is not: commands. Nothing seeks, reads or writes; a command written
// is "done" at once and leaves the interrupt request standing. The chip
// comes up with the request standing too, as after the restore it runs by
// itself and cannot finish without a drive - on a real board when and
// whether that happens is not known, so nothing may rely on it.
struct Fd1771 {
  static const uint8_t STATUS_NOT_READY = 0x80;

  uint8_t registers[4];  // status, track, sector, data
  bool interruptRequest;
  uint8_t lastWrite;

  void powerUp() {
    registers[0] = STATUS_NOT_READY;
    registers[1] = 0xFF;
    registers[2] = 0x01;
    registers[3] = 0x00;
    interruptRequest = true;
    lastWrite = LEVEL_UNKNOWN;
  }

  // The levels are the pins': 0 is low, so `read` and `write` are 0 while
  // their strobe is on. dataIn: what the bus holds, true (the chip's data
  // pins are inverted; whoever calls this turns them round). Returns the
  // register on the bus while it is read; `driving` says whether.
  uint8_t step(bool selected, uint8_t read, uint8_t write, uint8_t address, uint8_t dataIn,
               bool reset, bool& driving) {
    address = (uint8_t)(address & 3);
    if (reset) {
      registers[0] = STATUS_NOT_READY;
      registers[1] = 0;
      registers[2] = 0;
      registers[3] = 0;
      interruptRequest = false;
    } else if (selected && lastWrite == 0 && write == 1) {
      if (address == 0) {
        interruptRequest = true;  // the command is over as soon as it is given
      } else {
        registers[address] = dataIn;
      }
    }
    lastWrite = selected ? write : (uint8_t)1;
    driving = selected && read == 0 && !reset;
    const uint8_t value = registers[address];
    if (driving && address == 0) {
      interruptRequest = false;
    }
    return value;
  }
};

}  // namespace BoardSim

#endif  // BOARDSIM_COUNTER_CHIPS_H
