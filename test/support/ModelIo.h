#ifndef MODEL_IO_H
#define MODEL_IO_H

// The "Io" the RAM test algorithms run on in the host tests: the memory model
// instead of the Model I, with everything the algorithm does counted.

#include <stdint.h>

#include "Model1Memory.h"
#include "RamTests.h"

struct ModelIo {
  // rangeStart: where the range under test begins, for per-bank attribution.
  explicit ModelIo(Model1Memory& model, uint8_t bitsUnderTest = 0xFF,
                   uint16_t rangeStart = Model1Memory::DRAM_START)
      : memory(model),
        tested(bitsUnderTest),
        start(rangeStart),
        reads(0),
        writes(0),
        steps(0),
        stopAtStep(0),
        pausedMs(0),
        faults(0),
        firstFault(0) {
    banks.clear();
  }

  uint8_t read(uint16_t address) {
    reads++;
    return memory.readMemory(address);
  }
  void write(uint16_t address, uint8_t value) {
    writes++;
    memory.writeMemory(address, value);
  }
  uint8_t testedBits() const {
    return tested;
  }
  void fault(uint16_t address, uint8_t diff) {
    if (faults++ == 0) {
      firstFault = address;
    }
    banks.add(RamTests::bankOf(start, address), diff);
  }
  // A phase begins. False when the test has asked for the pass to stop here
  // (stopAtStep), as an operator does by holding MENU.
  bool step() {
    steps++;
    return stopAtStep == 0 || steps < stopAtStep;
  }
  void pause(uint32_t ms) {
    pausedMs += ms;
  }

  Model1Memory& memory;
  uint8_t tested;  // the bits a difference is reported in
  uint16_t start;
  uint32_t reads;
  uint32_t writes;
  uint32_t steps;       // progress dots the console would have printed
  uint32_t stopAtStep;  // the step at which step() says "stop"; 0: never
  uint32_t pausedMs;    // time the algorithm asked to wait
  uint32_t faults;      // bytes reported wrong
  uint16_t firstFault;
  RamTests::BankTotals banks;
};

#endif  // MODEL_IO_H
