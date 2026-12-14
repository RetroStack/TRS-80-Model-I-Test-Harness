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
// more, in one place.
//
// No Arduino dependency: test/test_write_guard.

#include <stdint.h>

#include "./EiWriteList.h"
#include "./memory_map.h"

namespace WriteGuard {

inline bool allows(uint16_t address, uint8_t value) {
  if (address >= MemoryMap::EI_IO_FIRST && address <= MemoryMap::EI_IO_LAST) {
    return EiWriteList::allowed(address, value);
  }
  return address < MemoryMap::KEYBOARD_FIRST || address > MemoryMap::KEYBOARD_LAST;
}

}  // namespace WriteGuard

#endif  // WRITE_GUARD_H
