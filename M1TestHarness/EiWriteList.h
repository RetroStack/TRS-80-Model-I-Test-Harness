#ifndef EI_WRITE_LIST_H
#define EI_WRITE_LIST_H

// The only writes the harness makes at the Expansion Interface's latches
// (37E0-37FF), and only in EI Writes, after the operator has agreed to them
// (docs/constraints.md, section 14). Everything else there stays forbidden:
// the mirrors (37E1-37E3, 37E5-37E7, 37E9-37EB, 37F0-37FF) answer as the
// latches do, and a write to 37EC is a command to the floppy controller.
//
// - 37E0, the drive-select latch: no drive, or one drive at a time. A drive
//   selected starts its motor for some three seconds.
// - 37E4, the cassette-select latch: 00, which leaves the relay off.
// - 37E8, the printer latch: 00, 0F and one bit at a time - the values the
//   loopback plug test reads back. Every write strobes the printer, so EI
//   Writes writes here only when the operator says the plug is fitted.
// - 37EC: Force Interrupt with no condition (D0), the one command that is
//   safe whatever the controller is doing.
// - 37ED and 37EF, the track and data registers: any value.
// - 37EE, the sector register: 00 to 1F. On a Radio Shack doubler a write
//   here with any of the top three bits set changes density, side or
//   precompensation (TRS80_M1_Info, floppy.md).
//
// The bench holds a scenario that allows these writes to exactly this list
// (sim/Rules.h). No Arduino dependency, for the host tests.

#include <stdint.h>

namespace EiWriteList {

inline bool allowed(uint16_t address, uint8_t value) {
  if (address == 0x37E0) {
    return value == 0x00 || value == 0x01 || value == 0x02 || value == 0x04 || value == 0x08;
  }
  if (address == 0x37E4) {
    return value == 0x00;
  }
  if (address == 0x37E8) {
    return value == 0x00 || value == 0x0F || value == 0x01 || value == 0x02 || value == 0x04 ||
           value == 0x08;
  }
  if (address == 0x37EC) {
    return value == 0xD0;
  }
  if (address == 0x37ED || address == 0x37EF) {
    return true;
  }
  if (address == 0x37EE) {
    return value <= 0x1F;
  }
  return false;
}

}  // namespace EiWriteList

#endif  // EI_WRITE_LIST_H
