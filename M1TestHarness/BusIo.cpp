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
