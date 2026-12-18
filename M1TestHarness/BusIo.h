#ifndef BUS_IO_H
#define BUS_IO_H

// The Model I as the host-tested checks see it. Each check is a template
// over an `Io` that it calls for what it needs - Detection.h, Target.h,
// EiChecks.h, RamTests.h, BusCanary.h, SeenWorking.h, Presence.h - and the
// host tests hand it a model of the machine. On the machine these two are
// that Io: a screen uses one as it is, or derives from it and adds what is
// its own (RAMTestSuiteConsole). Inline and without virtual functions: the
// calls are the library's calls, and cost nothing more - but for write(),
// which goes through guardedWrite() below.
//
// Model1Io is the bus through the library, with the bus held: memory and
// ports, the time, and two things the library has no call for. BusListener
// reads the lines a running Model I moves, with nothing held and nothing
// driven.

#include <Arduino.h>
#include <Model1.h>
#include <Model1LowLevel.h>
#include <utils.h>

#include "./ControlLines.h"

// A memory write through the library, unless WriteGuard.h refuses it: then
// nothing is written, and the log says "Bus: write to 37EC refused". The
// one place every write of a check passes (BusIo.cpp).
void guardedWrite(uint16_t address, uint8_t value);

// The same write with WR* low before RAS* falls - the order the library's
// is not - in the Expansion Interface's RAM alone (WriteGuard::
// allowsWrFirst(); EiWritePath.h says why both orders are asked).
void guardedWriteWrFirst(uint16_t address, uint8_t value);

struct Model1Io {
  uint8_t read(uint16_t address) {
    return Model1.readMemory(address);
  }
  // Nothing in the keyboard's window, in the Expansion Interface's block
  // only what EI Writes may write (WriteGuard.h). The RAM suites, whose
  // range is checked before they start, write past it (RAMTestSuiteConsole).
  void write(uint16_t address, uint8_t value) {
    guardedWrite(address, value);
  }
  void writeWrFirst(uint16_t address, uint8_t value) {
    guardedWriteWrFirst(address, value);
  }
  void out(uint8_t port, uint8_t value) {
    Model1.writeIO(port, value);
  }
  void pause(uint32_t ms) {
    delay(ms);
  }
  void pauseMicros(uint16_t us) {
    delayMicroseconds(us);
  }
  uint32_t millis() const {
    return ::millis();
  }

  // A port read for the quick probes (Probes.h). The library's readIO()
  // samples the data bus 1.25 us after IN* falls (docs/constraints.md,
  // section 16), and the ledger judges port FF by this read. It is the same
  // cycle with the wait readMemory() has before it samples, 1.75 us; whether
  // a board needs that long or longer has not been measured (TODO.md, "To
  // check on real hardware": port 0xFF read with the two settle times).
  // Interrupts are off for about a microsecond, as in every library cycle.
  uint8_t in(uint8_t port) {
    const uint8_t oldSREG = SREG;
    noInterrupts();
    Model1LowLevel::writeAddressBus(port);
    Model1LowLevel::writeIN(LOW);
    Model1LowLevel::writeMUX(HIGH);
    Model1LowLevel::writeCAS(LOW);
    asmWait(3);
    const uint8_t data = Model1LowLevel::readDataBus();
    Model1LowLevel::writeCAS(HIGH);
    Model1LowLevel::writeIN(HIGH);
    Model1LowLevel::writeMUX(LOW);
    SREG = oldSREG;
    return data;
  }

  // What an undriven data line reads next. Between two cycles the pins are
  // inputs: they drive the value for two instructions - a line with nothing
  // on it keeps that as its charge - and are inputs again, with their
  // pull-ups on for the 1 bits. Nothing on the Model I drives the data bus
  // between cycles while RAS* is high, and no refresh cycle, which pulls
  // RAS* low with the address as the last cycle left it (section 24), can
  // fall into those two instructions.
  void pull(uint8_t value) {
    const uint8_t oldSREG = SREG;
    noInterrupts();
    Model1LowLevel::writeDataBus(value);
    Model1LowLevel::configWriteDataBus(0xFF);
    Model1LowLevel::configWriteDataBus(0x00);
    SREG = oldSREG;
  }

  // INT*, which the Expansion Interface pulls low; the Mega's pull-up holds
  // it high otherwise.
  bool intLow() {
    return ControlLines::read(ControlLine::INT) == LOW;
  }

  // WR*, which the library drives HIGH while it holds the bus: read back
  // LOW, the line is held low by something else - a short, another driver -
  // and every read at 37E0-37FF is a write to the Expansion Interface
  // (docs/constraints.md, section 14). The pin's level, as the bus check's
  // read-back of a driven line has it.
  bool wrLow() {
    return ControlLines::read(ControlLine::WR) == LOW;
  }
};

// The lines a running Model I moves, read without driving anything: the Io
// of Presence::listen() and SeenWorking::listenForKeyboardScan(), for the
// bus check and for Target. The lines are inputs whenever these are asked.
//
// Each read is the library's port macro, forced inline. Its readRAS() and
// readRD() are functions in an image built for size, and a call and a
// return around each of the four reads made a sample of the keyboard scan
// some 50 cycles of the Mega long - where a Z80 at 1.774 MHz holds RD* low
// for two T-states in a read, 18 cycles: on the bench's running Z80
// (sim/Rig.h, timed as the Z80's data sheet draws it), not one read in
// 20000 samples was heard. Whether a real Model I is heard is for a real
// machine to say (TODO.md).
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

#endif  // BUS_IO_H
