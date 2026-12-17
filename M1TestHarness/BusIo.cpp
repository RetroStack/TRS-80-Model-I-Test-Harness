#include "./BusIo.h"

#include "./Texts.h"
#include "./WriteGuard.h"
#include "./globals.h"

// Out of line: one copy of the check for every Io that writes, and a call no
// longer than the library's own. It runs with interrupts on, between the
// library's cycles, so the refresh is not held up by it.
void guardedWrite(uint16_t address, uint8_t value) {
  if (!WriteGuard::allows(address, value)) {
    logErr(TX("Bus: write to %04X refused"), address);
    return;
  }
  Model1.writeMemory(address, value);
}

// Model1.writeMemory()'s cycle with WR* moved before RAS*: the address and
// the data on the bus first, then WR*, RAS*, MUX and CAS*, and the same
// end. Only where the library would drive the bus (isMutable(): taken by a
// BusScope). Interrupts are off for the cycle, as in each of the library's:
// the refresh comes between two cycles, never inside one. The data lines
// are left as the library's write leaves them - inputs, their latches
// clear, so no pull-up on - and every other line as it was. The strobes are
// the library's port macros, one instruction or three each: its writeWR()
// and the others are functions the compiler may call instead, and a call
// more of writeWR() made it call one inside the library's own write cycle.
void guardedWriteWrFirst(uint16_t address, uint8_t value) {
  if (!WriteGuard::allowsWrFirst(address) || !Model1.isMutable()) {
    logErr(TX("Bus: write to %04X refused"), address);
    return;
  }
  const uint8_t oldSREG = SREG;
  noInterrupts();
  Model1LowLevel::writeAddressBus(address);
  Model1LowLevel::writeDataBus(value);
  Model1LowLevel::configWriteDataBus(0xFF);
  pinWrite(WR, LOW);
  pinWrite(RAS, LOW);
  asmNoop();
  asmNoop();
  asmNoop();
  pinWrite(MUX, HIGH);
  pinWrite(CAS, LOW);
  asmWait(1);
  pinWrite(WR, HIGH);
  pinWrite(CAS, HIGH);
  pinWrite(RAS, HIGH);
  pinWrite(MUX, LOW);
  Model1LowLevel::configWriteDataBus(0x00);
  Model1LowLevel::writeDataBus(0x00);
  SREG = oldSREG;
}
