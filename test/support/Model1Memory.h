#ifndef MODEL1_MEMORY_H
#define MODEL1_MEMORY_H

// A model of the Model I's memory as the harness sees it while it holds the
// bus: what readMemory() returns and what writeMemory() changes.
//
// The memory tests and the detection probes are logic over "read a byte,
// write a byte". Run against this model they can be tested on the host,
// including against faults no healthy machine will show on request.
//
// Each rule below is a fact about the machine, not a convenience:
//
//  - ROM (0000-2FFF) ignores writes.
//  - Keyboard (3800-3BFF) reads 00 while no key is down.
//  - Video RAM (3C00-3FFF) on a stock US board stores seven bits. Bit 6 has
//    no memory chip; on a read it is generated as NOR(bit 5, bit 7). Writing
//    00 reads back 40, FF reads back BF. With the lower-case modification all
//    eight bits are stored.
//  - DRAM starts at 4000 and is 4, 16, 32 or 48 KB long.
//  - Everywhere else nothing answers. The US data bus has no pull-ups, and
//    the harness's own data pins keep pull-ups on for the bits of the last
//    byte it wrote, so such a read returns that byte. This last rule comes
//    from the shield and the library, not from the Model I.
//
// scripts/emu_facts.py asserts the Model I rules against the RetroStack
// emulator, so the model and the emulator cannot quietly disagree.
//
// Faults can be injected:
//  - a bit stuck at 0 or 1 over an address range (a dead chip is one bit over
//    a whole bank);
//  - an address line that is not decoded (the memory repeats);
//  - a coupling fault: a 0-to-1 write to a bit of one cell sets the same bit
//    of another cell;
//  - a read-disturb fault: a cell loses a bit when it is read several times
//    without being written in between.

#include <stdint.h>
#include <string.h>

class Model1Memory {
 public:
  static const uint16_t ROM_END = 0x3000;  // first address after the ROM
  static const uint16_t KEYBOARD_START = 0x3800;
  static const uint16_t VIDEO_START = 0x3C00;
  static const uint16_t DRAM_START = 0x4000;

  explicit Model1Memory(uint16_t dramKB = 16, bool lowerCaseMod = false)
      : _dramEnd(DRAM_START + (uint32_t)dramKB * 1024),
        _lowerCaseMod(lowerCaseMod),
        _repeatBytes(0),
        _lastWritten(0xFF),
        _videoFitted(true),
        _stuckCount(0),
        _coupled(false),
        _disturbed(false) {
    memset(_cells, 0, sizeof(_cells));
    for (uint32_t address = 0; address < ROM_END; address++) {
      _cells[address] = romByte((uint16_t)address);
    }
  }

  // What the ROM holds at an address: any fixed, non-trivial pattern will do.
  static uint8_t romByte(uint16_t address) {
    return (uint8_t)(address * 31u + (address >> 8) + 7u);
  }

  uint8_t readMemory(uint16_t address) const {
    if (address < ROM_END) {
      return _cells[address];
    }
    if (_isVideo(address) && _videoFitted) {
      uint8_t value = _cells[address];
      if (!_lowerCaseMod) {
        // Bit 6 is not stored: it is NOR(bit 5, bit 7).
        value = (uint8_t)((value & 0xBF) | (((value & 0xA0) == 0) ? 0x40 : 0x00));
      }
      return _applyStuck(address, value);
    }
    if (address >= KEYBOARD_START && address < VIDEO_START) {
      return 0x00;
    }
    if (_isVideo(address)) {
      return _lastWritten;  // no video RAM answering
    }
    if (_isDram(address)) {
      const uint16_t cell = _dramCell(address);
      if (_disturbed && cell == _disturbCell && _disturbReadsLeft > 0) {
        if (--_disturbReadsLeft == 0) {
          _cells[cell] ^= _disturbMask;  // this read returns the damaged value
        }
      }
      return _applyStuck(address, _cells[cell]);
    }
    return _lastWritten;  // nothing drives the bus
  }

  void writeMemory(uint16_t address, uint8_t value) {
    _lastWritten = value;
    if (_isVideo(address)) {
      if (_videoFitted) {
        _cells[address] = _lowerCaseMod ? value : (uint8_t)(value & 0xBF);
      }
    } else if (_isDram(address)) {
      const uint16_t cell = _dramCell(address);
      const uint8_t rising = (uint8_t)(~_cells[cell] & value);
      _cells[cell] = value;
      if (_coupled && cell == _aggressor && (rising & _couplingMask) != 0) {
        _cells[_victim] |= _couplingMask;
      }
      if (_disturbed && cell == _disturbCell) {
        _disturbReadsLeft = _disturbAfterReads;  // a write restores the cell
      }
    }
  }

  // ---- fault injection ----

  // No video RAM answers at all: reads there return the last byte written.
  void removeVideoRam() {
    _videoFitted = false;
  }

  // One data bit reads as `level` for every address in first..last, whatever
  // was written. A dead memory chip is one bit over its whole bank.
  void stickBit(uint16_t first, uint16_t last, uint8_t bit, bool level) {
    if (_stuckCount < MAX_STUCK) {
      _stuck[_stuckCount].first = first;
      _stuck[_stuckCount].last = last;
      _stuck[_stuckCount].mask = (uint8_t)(1 << bit);
      _stuck[_stuckCount].level = level;
      _stuckCount++;
    }
  }

  // The DRAM repeats every `bytes` bytes, as it does when the address lines
  // above that size are not decoded. 0 switches the repeat off.
  void repeatDramEvery(uint16_t bytes) {
    _repeatBytes = bytes;
  }

  // Idempotent coupling fault between two DRAM cells: a write that takes
  // `bit` of the aggressor from 0 to 1 also sets that bit of the victim.
  void couple(uint16_t aggressor, uint16_t victim, uint8_t bit) {
    _coupled = true;
    _aggressor = aggressor;
    _victim = victim;
    _couplingMask = (uint8_t)(1 << bit);
  }

  // Read-disturb fault in one DRAM cell: the `reads`-th read after a write
  // flips `bit`, and it stays flipped until the cell is written again.
  void disturbOnRead(uint16_t address, uint8_t bit, uint8_t reads) {
    _disturbed = true;
    _disturbCell = address;
    _disturbMask = (uint8_t)(1 << bit);
    _disturbAfterReads = reads;
    _disturbReadsLeft = reads;
  }

 private:
  static const uint8_t MAX_STUCK = 4;
  struct Stuck {
    uint16_t first;
    uint16_t last;
    uint8_t mask;
    bool level;
  };

  static bool _isVideo(uint16_t address) {
    return address >= VIDEO_START && address < DRAM_START;
  }
  bool _isDram(uint16_t address) const {
    return address >= DRAM_START && address < _dramEnd;
  }

  uint16_t _dramCell(uint16_t address) const {
    if (_repeatBytes == 0) {
      return address;
    }
    return (uint16_t)(DRAM_START + ((address - DRAM_START) % _repeatBytes));
  }

  uint8_t _applyStuck(uint16_t address, uint8_t value) const {
    for (uint8_t i = 0; i < _stuckCount; i++) {
      if (address >= _stuck[i].first && address <= _stuck[i].last) {
        value = _stuck[i].level ? (uint8_t)(value | _stuck[i].mask)
                                : (uint8_t)(value & (uint8_t)~_stuck[i].mask);
      }
    }
    return value;
  }

  // readMemory() is const for its callers, but a read-disturb fault changes
  // the cell it reads.
  mutable uint8_t _cells[0x10000];
  uint32_t _dramEnd;  // first address after the DRAM; 0x10000 for 48 KB
  bool _lowerCaseMod;
  uint16_t _repeatBytes;
  uint8_t _lastWritten;
  bool _videoFitted;
  Stuck _stuck[MAX_STUCK];
  uint8_t _stuckCount;

  bool _coupled;
  uint16_t _aggressor;
  uint16_t _victim;
  uint8_t _couplingMask;

  bool _disturbed;
  uint16_t _disturbCell;
  uint8_t _disturbMask;
  uint8_t _disturbAfterReads;
  mutable uint8_t _disturbReadsLeft;
};

#endif  // MODEL1_MEMORY_H
