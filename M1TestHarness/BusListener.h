#ifndef BUS_LISTENER_H
#define BUS_LISTENER_H

// The lines a running Model I moves, read without driving anything: the Io
// of Presence::listen() and SeenWorking::listenForKeyboardScan(), for the
// bus check and for Target. The lines are inputs whenever these are asked.
//
// Each read is the library's port macro, forced inline. Its readRAS() and
// readRD() are functions in an image built for size, and a call and a
// return around each of the four reads made a sample of the keyboard scan
// some 50 cycles of the Mega long - where a Z80 at 1.774 MHz holds RD* low
// for two T-states in a read, 18 cycles: on the bench's running Z80
// (sim/Bench.h, timed as the Z80's data sheet draws it), not one read in
// 20000 samples was heard. Whether a real Model I is heard is for a real
// machine to say (TODO.md).

#include <Arduino.h>
#include <Model1LowLevel.h>

struct BusListener {
  __attribute__((always_inline)) bool ras() {
    return pinRead(RAS) != LOW;
  }
  __attribute__((always_inline)) bool rd() {
    return pinRead(RD) != LOW;
  }
  // The high byte first, as the library's readAddressBus() reads it.
  __attribute__((always_inline)) uint16_t address() {
    const uint8_t high = busRead(ADDR_HIGH);
    return (uint16_t)((high << 8) | busRead(ADDR_LOW));
  }
};

#endif  // BUS_LISTENER_H
