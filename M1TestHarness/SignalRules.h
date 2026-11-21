#ifndef SIGNAL_RULES_H
#define SIGNAL_RULES_H

// Rules the Signal Generator applies before it drives the bus.
//
// Pure functions with no Arduino dependency, so the host tests in
// test/test_signal_rules run them as they are.
//
// Drive modes of a control line, as AdvancedSignalController stores them:
//   0 = floating   1 = driven LOW   2 = driven HIGH
// A press on a line's menu row moves it floating -> LOW -> HIGH -> floating.
// Bus patterns: 0 = floating, 1-5 = driven; a press moves to the next one and
// from the last back to floating.

#include <stdint.h>

namespace SignalRules {

// 0x37E0-0x37FF is the Expansion Interface's memory-mapped I/O block: drive
// select, printer latch, and the floppy controller with its command register
// at 0x37EC (repeated at 0x37FC). The write strobe there is pure address
// decode, so with WR* held low the address alone issues the command. See
// docs/constraints.md, section 14.
const uint16_t GUARDED_FIRST = 0x37E0;
const uint16_t GUARDED_LAST = 0x37FF;
const uint16_t GUARDED_RESUME = 0x3800;  // first address past the block

// What a press would start, for the screen to ask about first.
enum class SignalHazard : uint8_t {
  None,
  WriteStrobe,     // WR* or OUT* asserted: a write to the Model I
  ReadContention,  // data bus driven while the Model I is told to drive it
};

// The address to drive while WR* is asserted: unchanged, except that an
// address inside the guarded block moves to the first one past it.
inline uint16_t addressForWrite(uint16_t address) {
  return (address >= GUARDED_FIRST && address <= GUARDED_LAST) ? GUARDED_RESUME : address;
}

// The next address of the address counter. While WR* is asserted the counter
// steps over the guarded block; otherwise it is a plain 16-bit increment.
inline uint16_t nextCountAddress(uint16_t current, bool writeAsserted) {
  const uint16_t next = (uint16_t)(current + 1);
  return writeAsserted ? addressForWrite(next) : next;
}

// A press on the WR* or OUT* row. Only the press that takes the line from
// floating to LOW asserts it.
inline SignalHazard writeStrobePressHazard(uint8_t strobeMode) {
  return strobeMode == 0 ? SignalHazard::WriteStrobe : SignalHazard::None;
}

// A press on the RD* or IN* row. Asserting it makes the Model I drive the
// data bus, which is a conflict only if the harness drives it as well.
inline SignalHazard readStrobePressHazard(uint8_t strobeMode, uint8_t dataMode) {
  return (strobeMode == 0 && dataMode != 0) ? SignalHazard::ReadContention : SignalHazard::None;
}

// A press on the Data row. Leaving floating while RD* or IN* is asserted
// starts the same conflict from the other side.
inline SignalHazard dataPressHazard(uint8_t dataMode, uint8_t readMode, uint8_t inMode) {
  return (dataMode == 0 && (readMode == 1 || inMode == 1)) ? SignalHazard::ReadContention
                                                          : SignalHazard::None;
}

}  // namespace SignalRules

#endif  // SIGNAL_RULES_H
