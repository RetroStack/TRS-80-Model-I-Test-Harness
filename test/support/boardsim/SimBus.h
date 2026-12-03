#ifndef BOARDSIM_SIM_BUS_H
#define BOARDSIM_SIM_BUS_H

// The harness's end of the expansion cable: the Mega's bus pins, and the bus
// cycles the TRS-80 Model I Arduino library makes with them.
//
// The pins are the AVR's. Each has a direction and an output latch: as an
// output it drives the latch's level; as an input it lets go, and pulls up
// weakly while its latch is 1. The library clears the data port's latch each
// time it switches the port back to input after a write, so no pull-up is
// left on by a write: what a data line that nothing drives reads is what the
// firmware asks for with pull(), or what the test sets for a floating line
// (docs/constraints.md, section 20). The model keeps no charge.
//
// The cycles are the library's (Model1.cpp at commit
// 75512219b9c167e1e0170a01bd9b33a315f189f4, 2.2.1, which platformio.ini pins;
// scripts/check.sh rule 5 holds the two together), one pin change at a time
// and in its order, so that what a board model makes of them is what it
// would make of the library. A write that leaves a pin as it was is left
// out. A new library commit is checked against these cycles, and the
// dictionaries computed again, before this line changes.

#include <stdint.h>

#include "BoardSim.h"

namespace BoardSim {

// The control lines of the expansion connector.
enum class BusLine : uint8_t {
  RAS,
  CAS,
  MUX,
  RD,
  WR,
  IN,
  OUT,
  TEST,
  WAIT,
  INT,
  INT_ACK,
  SYS_RES,
  COUNT
};

class SimBus {
 public:
  // The harness on a 40-pin connector of a board, numbered as the Model I's
  // expansion connector is.
  SimBus(Board& board, uint8_t boardNumber, const char* connector)
      : board_(board), held_(false), floatingReadsHigh_(false), refreshRow_(0) {
    for (uint8_t i = 0; i < 16; i++) {
      attach_(address_[i], boardNumber, connector, pinOfAddress(i));
    }
    for (uint8_t i = 0; i < 8; i++) {
      attach_(data_[i], boardNumber, connector, pinOfData(i));
    }
    for (uint8_t i = 0; i < (uint8_t)BusLine::COUNT; i++) {
      attach_(line_[i], boardNumber, connector, pinOfLine((BusLine)i));
    }
  }

  // What an input pin reads on a net that nothing drives or pulls. Unknown
  // on the real bus; a result that depends on it is not a result.
  void setFloatingReadsHigh(bool high) {
    floatingReadsHigh_ = high;
  }

  // ---------------------------------------------------------------------
  // The pins, as Model1LowLevel offers them.
  // ---------------------------------------------------------------------

  void configLine(BusLine line, bool output) {
    Pin& pin = line_[(uint8_t)line];
    pin.output = output;
    apply_(pin);
  }
  void writeLine(BusLine line, bool high) {
    Pin& pin = line_[(uint8_t)line];
    pin.latch = high;
    apply_(pin);
  }
  bool readLine(BusLine line) const {
    return read_(line_[(uint8_t)line]);
  }

  // The address bus is two ports of the Mega, the low byte and the high
  // byte: the pins of one port change together, the low byte first.
  void configAddressBus(bool output) {
    for (uint8_t port = 0; port < 2; port++) {
      board_.hold();
      for (uint8_t i = (uint8_t)(port * 8); i < (uint8_t)(port * 8 + 8); i++) {
        address_[i].output = output;
        apply_(address_[i]);
      }
      board_.release();
    }
  }
  void writeAddressBus(uint16_t value) {
    for (uint8_t port = 0; port < 2; port++) {
      board_.hold();
      for (uint8_t i = (uint8_t)(port * 8); i < (uint8_t)(port * 8 + 8); i++) {
        address_[i].latch = ((value >> i) & 1) != 0;
        apply_(address_[i]);
      }
      board_.release();
    }
  }
  uint16_t readAddressBus() const {
    uint16_t value = 0;
    for (uint8_t i = 0; i < 16; i++) {
      value = (uint16_t)(value | ((read_(address_[i]) ? 1 : 0) << i));
    }
    return value;
  }

  // Some pins of a bus as outputs and the others as inputs, as
  // Model1LowLevel::configWriteDataBus(mask) does: the bus check drives one
  // line at a time.
  void configDataPins(uint8_t outputs) {
    board_.hold();
    for (uint8_t i = 0; i < 8; i++) {
      data_[i].output = ((outputs >> i) & 1) != 0;
      apply_(data_[i]);
    }
    board_.release();
  }
  void configAddressPins(uint16_t outputs) {
    for (uint8_t port = 0; port < 2; port++) {
      board_.hold();
      for (uint8_t i = (uint8_t)(port * 8); i < (uint8_t)(port * 8 + 8); i++) {
        address_[i].output = ((outputs >> i) & 1) != 0;
        apply_(address_[i]);
      }
      board_.release();
    }
  }

  // The data bus is one port: its eight pins change together.
  void configDataBus(bool output) {
    board_.hold();
    for (uint8_t i = 0; i < 8; i++) {
      data_[i].output = output;
      apply_(data_[i]);
    }
    board_.release();
  }
  void writeDataBus(uint8_t value) {
    board_.hold();
    for (uint8_t i = 0; i < 8; i++) {
      data_[i].latch = ((value >> i) & 1) != 0;
      apply_(data_[i]);
    }
    board_.release();
  }
  // The pull(value) of Probes.h, as the firmware does it: the value driven
  // for a moment, then let go with the pull-ups of its 1 bits. The model
  // keeps no charge; what the moment of driving shows here is whether
  // anything else drives the bus between two cycles, which counts as a
  // contention.
  void pull(uint8_t value) {
    writeDataBus(value);
    configDataBus(true);
    configDataBus(false);
  }
  uint8_t readDataBus() const {
    uint8_t value = 0;
    for (uint8_t i = 0; i < 8; i++) {
      value = (uint8_t)(value | ((read_(data_[i]) ? 1 : 0) << i));
    }
    return value;
  }

  // ---------------------------------------------------------------------
  // The library's sequences.
  // ---------------------------------------------------------------------

  // Model1.end(), the short way the firmware takes it: while the library
  // does not hold the bus - in enterLowLevelMode() (BusScope.h), and at the
  // start of begin(). The strobes become inputs, then every latch is
  // cleared: the strobes', the buses' and those of INT*, TEST* and WAIT*,
  // which become inputs first. No pull-up is left on, and nothing is driven.
  void end() {
    releaseControl_();
    writeLine(BusLine::RAS, false);
    writeLine(BusLine::MUX, false);
    writeLine(BusLine::CAS, false);
    writeLine(BusLine::RD, false);
    writeLine(BusLine::WR, false);
    writeLine(BusLine::IN, false);
    writeLine(BusLine::OUT, false);
    configAddressBus(false);
    writeAddressBus(0x0000);
    configDataBus(false);
    writeDataBus(0x00);
    configLine(BusLine::INT, false);
    configLine(BusLine::TEST, false);
    configLine(BusLine::WAIT, false);
    writeLine(BusLine::INT, false);
    writeLine(BusLine::TEST, false);
    writeLine(BusLine::WAIT, false);
    held_ = false;
  }

  // Model1.begin(): end() first, then SYS_RES* and INT_ACK* inputs, the
  // pull-ups of INT*, TEST* and WAIT* on (begin() reads the three there), and
  // those of the strobes but MUX, so that they rest high. Nothing is driven.
  void begin() {
    end();
    writeLine(BusLine::SYS_RES, false);
    writeLine(BusLine::INT_ACK, false);
    configLine(BusLine::SYS_RES, false);
    configLine(BusLine::INT_ACK, false);
    writeLine(BusLine::INT, true);
    writeLine(BusLine::TEST, true);
    writeLine(BusLine::WAIT, true);
    writeLine(BusLine::RAS, true);
    writeLine(BusLine::CAS, true);
    writeLine(BusLine::RD, true);
    writeLine(BusLine::WR, true);
    writeLine(BusLine::IN, true);
    writeLine(BusLine::OUT, true);
  }

  // What the firmware does after every begin() (BusScope.h): INT* and WAIT*
  // back to inputs with their pull-ups off; what reads them chooses its own.
  void releaseSharedLines() {
    configLine(BusLine::INT, false);
    writeLine(BusLine::INT, false);
    configLine(BusLine::WAIT, false);
    writeLine(BusLine::WAIT, false);
  }

  // activateTestSignal(), behind the check the firmware makes first
  // (BusScope.h): refused, with no pin changed, when TEST* already reads LOW.
  // Then TEST* asserted - the latch LOW, then an output - and read
  // back: a line that something drives HIGH is let go again, an input with
  // its pull-up, and the bus refused, as the library does 5 us later. Then
  // the address an output, the data an input, and the strobes at their idle
  // levels before they become outputs. Returns whether the bus is held
  // afterwards.
  bool takeBus() {
    if (!readLine(BusLine::TEST)) {
      return false;
    }
    writeLine(BusLine::TEST, false);
    configLine(BusLine::TEST, true);
    if (readLine(BusLine::TEST)) {
      configLine(BusLine::TEST, false);
      writeLine(BusLine::TEST, true);
      return false;
    }
    configAddressBus(true);
    configDataBus(false);
    writeLine(BusLine::RAS, true);
    writeLine(BusLine::MUX, false);
    writeLine(BusLine::CAS, true);
    configLine(BusLine::RAS, true);
    configLine(BusLine::MUX, true);
    configLine(BusLine::CAS, true);
    writeLine(BusLine::RD, true);
    writeLine(BusLine::WR, true);
    writeLine(BusLine::IN, true);
    writeLine(BusLine::OUT, true);
    configLine(BusLine::RD, true);
    configLine(BusLine::WR, true);
    configLine(BusLine::IN, true);
    configLine(BusLine::OUT, true);
    held_ = true;
    return true;
  }

  // deactivateTestSignal(): the strobes and the buses inputs, then TEST*
  // released - an input, then its pull-up on.
  void releaseBus() {
    if (!held_) {
      return;
    }
    releaseControl_();
    configDataBus(false);
    configAddressBus(false);
    configLine(BusLine::TEST, false);
    writeLine(BusLine::TEST, true);
    held_ = false;
  }

  bool holdsBus() const {
    return held_;
  }

  // readMemory(). Like the library's, it returns 0 while the bus is not held.
  uint8_t readMemory(uint16_t address) {
    if (!held_) {
      return 0;
    }
    writeAddressBus(address);
    writeLine(BusLine::RAS, false);
    writeLine(BusLine::RD, false);
    writeLine(BusLine::MUX, true);
    writeLine(BusLine::CAS, false);
    const uint8_t data = readDataBus();
    writeLine(BusLine::CAS, true);
    writeLine(BusLine::RD, true);
    writeLine(BusLine::RAS, true);
    writeLine(BusLine::MUX, false);
    return data;
  }

  // writeMemory(). The data pins become inputs again at its end, and then
  // their latch is cleared.
  void writeMemory(uint16_t address, uint8_t data) {
    if (!held_) {
      return;
    }
    configDataBus(true);
    writeAddressBus(address);
    writeDataBus(data);
    writeLine(BusLine::RAS, false);
    writeLine(BusLine::WR, false);
    writeLine(BusLine::MUX, true);
    writeLine(BusLine::CAS, false);
    writeLine(BusLine::WR, true);
    writeLine(BusLine::CAS, true);
    writeLine(BusLine::RAS, true);
    writeLine(BusLine::MUX, false);
    configDataBus(false);
    writeDataBus(0x00);
  }

  // readIO(): the port number on the low address byte, zero above it.
  uint8_t readIO(uint8_t port) {
    if (!held_) {
      return 0;
    }
    writeAddressBus(port);
    writeLine(BusLine::IN, false);
    writeLine(BusLine::MUX, true);
    writeLine(BusLine::CAS, false);
    const uint8_t data = readDataBus();
    writeLine(BusLine::CAS, true);
    writeLine(BusLine::IN, true);
    writeLine(BusLine::MUX, false);
    return data;
  }

  // writeIO(), which leaves the data pins as writeMemory() does.
  void writeIO(uint8_t port, uint8_t data) {
    if (!held_) {
      return;
    }
    configDataBus(true);
    writeAddressBus(port);
    writeDataBus(data);
    writeLine(BusLine::OUT, false);
    writeLine(BusLine::MUX, true);
    writeLine(BusLine::CAS, false);
    writeLine(BusLine::CAS, true);
    writeLine(BusLine::OUT, true);
    writeLine(BusLine::MUX, false);
    configDataBus(false);
    writeDataBus(0x00);
  }

  // One step of the refresh interrupt: the next of 128 rows, RAS* alone.
  void refreshNextRow() {
    if (!held_) {
      return;
    }
    writeAddressBus(refreshRow_);
    refreshRow_ = (uint8_t)((refreshRow_ + 1) & 0x7F);
    writeLine(BusLine::RAS, false);
    writeLine(BusLine::RAS, true);
  }

  // Which data bits something drives at this address: a line that nothing
  // drives follows the Mega's pull-ups, so it reads 0 with the data latch at
  // 0x00 and 1 with it at 0xFF. A driven line does not care.
  uint8_t drivenBits(uint16_t address) {
    writeDataBus(0x00);
    const uint8_t low = readMemory(address);
    writeDataBus(0xFF);
    const uint8_t high = readMemory(address);
    return (uint8_t)~(low ^ high);
  }

  // The pins of the Model I's expansion connector, from its documentation.
  // A board model's own net names are checked against these in the tests.
  static uint8_t pinOfAddress(uint8_t bit) {
    static const uint8_t pins[16] = {25, 27, 40, 34, 31, 35, 38, 36, 11, 17, 4, 9, 5, 6, 10, 7};
    return pins[bit];
  }
  static uint8_t pinOfData(uint8_t bit) {
    static const uint8_t pins[8] = {30, 22, 32, 26, 18, 28, 24, 20};
    return pins[bit];
  }
  static uint8_t pinOfLine(BusLine line) {
    static const uint8_t pins[(uint8_t)BusLine::COUNT] = {
        1,   // RAS*
        3,   // CAS*
        16,  // MUX
        15,  // RD*
        13,  // WR*
        19,  // IN*
        12,  // OUT*
        23,  // TEST*
        33,  // WAIT*
        21,  // INT*
        14,  // INT_ACK*
        2,   // SYS_RES*
    };
    return pins[(uint8_t)line];
  }
  uint16_t netOfLine(BusLine line) const {
    return line_[(uint8_t)line].net;
  }
  uint16_t netOfData(uint8_t bit) const {
    return data_[bit].net;
  }
  uint16_t netOfAddress(uint8_t bit) const {
    return address_[bit].net;
  }

 private:
  struct Pin {
    uint16_t net;
    uint16_t driver;
    bool output;
    bool latch;
  };

  void attach_(Pin& pin, uint8_t boardNumber, const char* connector, uint8_t connectorPin) {
    pin.net = board_.connectorNet(boardNumber, connector, connectorPin);
    pin.driver = board_.addDriver(pin.net);
    pin.output = false;
    pin.latch = false;
  }

  void apply_(const Pin& pin) {
    if (pin.output) {
      board_.drive(pin.driver, pin.latch ? L1 : L0);
    } else {
      board_.drive(pin.driver, LZ, pin.latch);
    }
  }

  bool read_(const Pin& pin) const {
    const Level level = board_.level(pin.net);
    return level == LZ ? floatingReadsHigh_ : level == L1;
  }

  void releaseControl_() {
    configLine(BusLine::RD, false);
    configLine(BusLine::WR, false);
    configLine(BusLine::IN, false);
    configLine(BusLine::OUT, false);
    configLine(BusLine::RAS, false);
    configLine(BusLine::MUX, false);
    configLine(BusLine::CAS, false);
  }

  Board& board_;
  bool held_;
  bool floatingReadsHigh_;
  uint8_t refreshRow_;
  Pin address_[16];
  Pin data_[8];
  Pin line_[(uint8_t)BusLine::COUNT];
};

}  // namespace BoardSim

#endif  // BOARDSIM_SIM_BUS_H
