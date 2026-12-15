#ifndef MODEL_IO_H
#define MODEL_IO_H

// The "Io" the RAM test algorithms run on in the host tests: a model instead
// of the Model I, with everything the algorithm does counted.
//
// The model is anything with readMemory() and writeMemory(): the memory model
// of Model1Memory.h (ModelIo), or a board model behind the harness's bus pins
// (BasicModelIo<BoardSim::SimBus>). runPasses() runs passes of the RAM suite
// on one and says which bits they found wrong.

#include <stdint.h>

#include "Model1Memory.h"
#include "RamTests.h"

template <typename Memory>
struct BasicModelIo {
  // rangeStart: where the range under test begins, for per-bank attribution.
  explicit BasicModelIo(Memory& model, uint8_t bitsUnderTest = 0xFF,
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

  Memory& memory;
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

typedef BasicModelIo<Model1Memory> ModelIo;

// What a run of RAM test passes found: how many bytes read wrong, and the
// bits they were wrong in.
struct PassErrors {
  uint32_t total;
  uint8_t bits;
};

// Passes `first` to `last` of the RAM suite (RamTests::runPass) over
// `length` bytes from `start` of a model, the bits `tested` under test.
template <typename Memory>
PassErrors runPasses(Memory& memory, uint16_t start, uint16_t length, uint8_t first, uint8_t last,
                     uint8_t tested = 0xFF) {
  BasicModelIo<Memory> io(memory, tested, start);
  PassErrors errors = {0, 0};
  for (uint8_t pass = first; pass <= last; pass++) {
    const RamTests::Result result = RamTests::runPass(io, pass, start, length);
    errors.total += result.totalErrors;
    for (uint8_t bit = 0; bit < 8; bit++) {
      if (result.bitErrors[bit] != 0) {
        errors.bits = (uint8_t)(errors.bits | (1 << bit));
      }
    }
  }
  return errors;
}

#endif  // MODEL_IO_H
