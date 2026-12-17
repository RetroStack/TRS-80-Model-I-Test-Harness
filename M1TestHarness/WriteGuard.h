#ifndef WRITE_GUARD_H
#define WRITE_GUARD_H

// The memory writes the harness may make, wherever they come from. None in
// the keyboard's window, 3800-3BFF, where the keyboard drives the data bus
// at RAS* and the address alone (docs/constraints.md, section 24); in the
// Expansion Interface's block, 37E0-37FF, only the writes EI Writes makes
// (EiWriteList.h; section 14) - anything else there selects a drive,
// strobes the printer or gives the floppy controller a command.
//
// Each writer keeps to this already: the RAM suites check their range
// first (MemoryMap::checkTestRange), the generator moves its address
// (SignalRules::addressForDrive), EiWrites::put() writes only what the list
// has, and the rest write at fixed addresses outside both blocks.
// Model1Io::write() (BusIo.h) holds every write through it to this once
// more, in one place, and Model1Io::writeWrFirst() to allowsWrFirst().
//
// No Arduino dependency: test/test_write_guard.

#include <stdint.h>

#include "./EiChecks.h"
#include "./EiWriteList.h"
#include "./memory_map.h"

namespace WriteGuard {

inline bool allows(uint16_t address, uint8_t value) {
  if (address >= MemoryMap::EI_IO_FIRST && address <= MemoryMap::EI_IO_LAST) {
    return EiWriteList::allowed(address, value);
  }
  return address < MemoryMap::KEYBOARD_FIRST || address > MemoryMap::KEYBOARD_LAST;
}

// The write with WR* low before RAS* falls (Model1Io::writeWrFirst(),
// EiWritePath.h): only in the Expansion Interface's RAM, its first bank
// (EiChecks.h) and up - 8000-FFFF. WR* goes low with the address already on
// the bus, nowhere near the two blocks above, nor the Model I's own memory.
const uint16_t WR_FIRST_FIRST =
    (uint16_t)(Probes::DRAM + EiChecks::FIRST_BANK * Probes::DRAM_BANK_BYTES);
inline bool allowsWrFirst(uint16_t address) {
  return address >= WR_FIRST_FIRST;
}

}  // namespace WriteGuard

#endif  // WRITE_GUARD_H
