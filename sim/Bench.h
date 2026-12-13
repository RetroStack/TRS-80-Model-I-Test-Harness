#ifndef SIM_BENCH_H
#define SIM_BENCH_H

// The simulated bench: the firmware image, as it is flashed, running in an
// AVR simulator (simavr) with its pins on a board model.
//
// What is real here: every instruction of the firmware and of the library it
// is built with, the Mega's ports, timers, UART, SPI and I2C as simavr has
// them. What is a model: everything outside the Mega. The boards are the
// ones of test/support/boardsim, generated from the netlists, and a cassette
// cable can be plugged in (CassetteCable.h); the shield's buttons
// are pressed by the caller; what the firmware sends to its display goes
// nowhere - only that it is sending is noted, because the firmware does not
// look at its buttons while it draws; a panel on I2C answers at its address,
// as the SH1106 does, and keeps nothing - and what it writes to the serial
// port is the bench's eyes.
//
// How the two are joined. A pin of the Mega is a direction bit and a latch
// bit. Whenever the firmware writes either, the pins of that port are put on
// the board model - driving high or low, or let go with or without the pull-
// up - and the board settles. After every instruction that changed something,
// the levels of the board's nets are put back into the Mega's pin registers,
// so the next read sees them. A read of a pin that is an output returns the
// level of its line as well, as on the chip: a line shorted to ground reads
// low however hard the pin drives it. Time is the Mega's cycle count: sixteen cycles
// are a microsecond, in which an Expansion Interface's oscillator turns over
// eight times.
//
// What this cannot show: anything electrical. See docs/simulated-bench.md.

extern "C" {
#include "avr_adc.h"
#include "avr_ioport.h"
#include "avr_spi.h"
#include "avr_twi.h"
#include "avr_uart.h"
#include "sim_avr.h"
}

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <fstream>
#include <string>
#include <vector>

#include "CassetteCable.h"
#include "ElfSymbols.h"
#include "PinMap.h"
#include "boardsim/ModelIMachine.h"
#include "boardsim/OpenCable.h"

namespace SimBench {

// What is on the other end of the harness's cable.
// EI_OUTWARD: the cable on the outward connector of an Expansion Interface
// (J3), where the interface's own buffers drive the address lines, RD* and
// WR*, and RAS*, CAS* and MUX are not connected.
enum class Target : uint8_t { NOTHING, MODEL_I, MODEL_I_WITH_EI, EI_ALONE, EI_OUTWARD };

// The shield's buttons.
enum class Button : uint8_t { MENU, SELECT, LEFT, RIGHT, DOWN, UP, COUNT };

const uint32_t CPU_HZ = 16000000;
const uint32_t CYCLES_PER_MS = CPU_HZ / 1000;
const uint32_t SUPPLY_MV = 5000;

// No figure: the image came without its ELF (heapAndStackMost()).
const uint32_t RAM_UNKNOWN = 0xFFFFFFFF;
// No figure yet: the firmware has not run (heapAndStackMost()).
const uint32_t RAM_NOT_MEASURED = 0xFFFFFFFE;

// A board number for a board that is not on the bench.
const uint8_t NO_BOARD = 0xFF;

// Reads a firmware image in Intel HEX as avr-objcopy writes it, into one
// block that begins at `start`. Every line is checked: its form, its
// checksum, an address that continues the block, and the end-of-file record.
// On failure `why` says what was wrong. simavr's own reader stops quietly at
// the first bad line and keeps only the first block, so a truncated image
// would run as far as it went.
inline bool readIntelHex(const char* path, std::vector<uint8_t>& image, uint32_t& start,
                         std::string& why) {
  std::ifstream file(path);
  if (!file) {
    why = "cannot open it";
    return false;
  }
  image.clear();
  start = 0;
  uint32_t base = 0;
  uint32_t next = 0;
  bool ended = false;
  std::string line;
  for (unsigned number = 1; std::getline(file, line); number++) {
    if (!line.empty() && line[line.size() - 1] == '\r') {
      line.erase(line.size() - 1);
    }
    if (line.empty()) {
      continue;
    }
    const std::string where = "line " + std::to_string(number) + ": ";
    if (ended) {
      why = where + "data after the end-of-file record";
      return false;
    }
    if (line[0] != ':' || line.size() < 11 || line.size() % 2 == 0) {
      why = where + "not a record";
      return false;
    }
    std::vector<uint8_t> bytes;
    for (size_t i = 1; i + 1 < line.size(); i += 2) {
      char* end = nullptr;
      const std::string pair = line.substr(i, 2);
      const unsigned long value = strtoul(pair.c_str(), &end, 16);
      if (end != pair.c_str() + 2) {
        why = where + "not hexadecimal";
        return false;
      }
      bytes.push_back((uint8_t)value);
    }
    const uint8_t count = bytes[0];
    if (bytes.size() != (size_t)count + 5) {
      why = where + "its length does not match its byte count";
      return false;
    }
    uint8_t sum = 0;
    for (size_t i = 0; i < bytes.size(); i++) {
      sum = (uint8_t)(sum + bytes[i]);
    }
    if (sum != 0) {
      why = where + "wrong checksum";
      return false;
    }
    const uint16_t offset = (uint16_t)((bytes[1] << 8) | bytes[2]);
    const uint8_t type = bytes[3];
    if (type == 0x00) {
      const uint32_t address = base + offset;
      if (image.empty()) {
        start = address;
      } else if (address != next) {
        why = where + "a gap in the image: it is not one block";
        return false;
      }
      image.insert(image.end(), bytes.begin() + 4, bytes.begin() + 4 + count);
      next = address + count;
    } else if (type == 0x01) {
      ended = true;
    } else if (type == 0x02 && count == 2) {
      base = (uint32_t)((bytes[4] << 8) | bytes[5]) << 4;
    } else if (type == 0x04 && count == 2) {
      base = (uint32_t)((bytes[4] << 8) | bytes[5]) << 16;
    } else if (type == 0x03 || type == 0x05) {
      // a start address: the Mega starts at 0 whatever it says
    } else {
      why = where + "a record of a type this reader does not know";
      return false;
    }
  }
  if (!ended) {
    why = "no end-of-file record: the image is cut short";
    return false;
  }
  if (image.empty()) {
    why = "no data in it";
    return false;
  }
  return true;
}

// The boards on the cable, put together and powered.
struct Rig {
  Rig(Target rigTarget, BoardSim::Revision rigRevision)
      : target(rigTarget),
        revision(rigRevision),
        cable(0),
        connector("J1"),
        keyboard(NO_BOARD),
        ei(NO_BOARD),
        eiClock(-1) {
    const bool modelI = target == Target::MODEL_I || target == Target::MODEL_I_WITH_EI;
    const bool expansion = target == Target::MODEL_I_WITH_EI || target == Target::EI_ALONE ||
                           target == Target::EI_OUTWARD;
    if (modelI) {
      cable = board.add(BoardSim::mainBoardOf(revision));
      connector = "J4";
      keyboard = board.add(BoardAlps::DEF);
      board.join(cable, "J100", keyboard, "J1");
    }
    if (expansion) {
      ei = board.add(BoardEi::DEF);
      if (modelI) {
        board.join(cable, "J4", ei, "J2");
      } else {
        cable = ei;
        connector = target == Target::EI_OUTWARD ? "J3" : "J2";
      }
    }
    if (target == Target::NOTHING) {
      cable = board.add(BoardSim::OpenCable::DEF);
    }
    board.powerUp();
    if (expansion) {
      eiClock = board.clockOf(board.part("Z19", ei));
    }
    if (modelI) {
      // Rev G: 8K and 4K; before it two 4K parts told apart by A12
      // (ModelIMachine.h). Contents that say where they are, unless a ROM
      // image is loaded over them.
      const bool twoSelects = revision == BoardSim::Revision::G;
      for (uint16_t i = 0; i < sizeof(romA); i++) {
        romA[i] = BoardSim::romByteAt(i);
      }
      for (uint16_t i = 0; i < sizeof(romB); i++) {
        romB[i] = BoardSim::romByteAt((uint16_t)((twoSelects ? 0x2000 : 0x1000) + i));
      }
      board.setRom(board.part("Z33", cable), romA, twoSelects ? 0x2000 : 0x1000);
      board.setRom(board.part("Z34", cable), romB, sizeof(romB));
    }
  }

  // A Z80 behind an Expansion Interface that stands alone on the bench:
  // the two lines the harness listens to, RAS* and RD*, driven on the
  // interface's own bus connector as a running Model I drives them. The
  // models have no Z80; this is all of one that is needed to be heard. The
  // Model I's buffers let go of both while TEST* is held, and so do these.
  bool startZ80Behind() {
    if (target != Target::EI_ALONE && target != Target::EI_OUTWARD) {
      return false;
    }
    z80Ras = board.addDriver(board.connectorNet(ei, "J2", busLine("RAS*")->connectorPin));
    z80Rd = board.addDriver(board.connectorNet(ei, "J2", busLine("RD*")->connectorPin));
    z80Test = board.connectorNet(ei, "J2", busLine("TEST*")->connectorPin);
    board.drive(z80Ras, BoardSim::L1);
    board.drive(z80Rd, BoardSim::L1);
    return true;
  }

  // Whether TEST* is held on the connector that Z80 is behind.
  bool z80Gated() const {
    return z80Test != 0 && board.level(z80Test) == BoardSim::L0;
  }

  // One step of that Z80: a read cycle of two microseconds, then two of
  // rest; nothing while TEST* is held.
  void turnZ80(bool reading) {
    const bool gated = z80Gated();
    board.hold();
    board.drive(z80Ras, gated ? BoardSim::LZ : reading ? BoardSim::L0 : BoardSim::L1);
    board.drive(z80Rd, gated ? BoardSim::LZ : reading ? BoardSim::L0 : BoardSim::L1);
    board.release();
  }

  // The Z80 of a Model I on the bench, on its own side of the buffers:
  // its address lines, MREQ* (the board's ZRAS*) and RD*, with WR* and
  // IORQ* high. The board model carries them to the connector through its
  // buffers, as the board does, and lets go of them while TEST* is held -
  // all but a Rev A's RAS*, which goes on (docs/constraints.md, section
  // 19). What it runs is the shape of the ROM's keyboard scan: see
  // turnZ80OnBoard().
  bool startZ80OnBoard() {
    if (target != Target::MODEL_I && target != Target::MODEL_I_WITH_EI) {
      return false;
    }
    char name[24];
    for (uint8_t i = 0; i < 16; i++) {
      snprintf(name, sizeof(name), "/CPU Gating/ZA%u", (unsigned)i);
      const uint16_t net = board.net(name, cable);
      if (net == 0) {
        return false;
      }
      z80Address[i] = board.addDriver(net);
    }
    const uint16_t mreq = board.net("/CPU Gating/~{ZRAS}", cable);
    const uint16_t rd = board.net("Net-(Z40-~{RD})", cable);
    const uint16_t wr = board.net("Net-(Z40-~{WR})", cable);
    const uint16_t iorq = board.net("Net-(Z40-~{IORQ})", cable);
    z80BoardTest = board.net("/CPU Gating/~{TEST}", cable);
    if (mreq == 0 || rd == 0 || wr == 0 || iorq == 0 || z80BoardTest == 0) {
      return false;
    }
    z80Mreq = board.addDriver(mreq);
    z80CpuRd = board.addDriver(rd);
    board.drive(z80Mreq, BoardSim::L1);
    board.drive(z80CpuRd, BoardSim::L1);
    board.drive(board.addDriver(wr), BoardSim::L1);
    board.drive(board.addDriver(iorq), BoardSim::L1);
    z80OnBoard = true;
    return true;
  }

  // The cassette cable from the Model I's own socket to the shield
  // (CassetteCable.h), whether or not an interface is on the bus. False on
  // a target without a Model I.
  bool fitCassetteCable() {
    const bool modelI = target == Target::MODEL_I || target == Target::MODEL_I_WITH_EI;
    return modelI && cassette.fit(board, cable);
  }

  // A 4.7k resistor from each of D0-D7 of the connector the cable is on to
  // +5 V: the pack a Japanese main board has there (RP1 in the TEC 20 and 50
  // netlists), and no US board. The bench has no model of those boards yet;
  // this is the part of one that the bus check and the quick probes meet,
  // on the board that is on the cable. A weak pull: whatever drives a line
  // wins over it, the Mega's pin included, and it fights nothing. False on a
  // target without a Model I.
  bool fitDataPullUps() {
    if (target != Target::MODEL_I && target != Target::MODEL_I_WITH_EI) {
      return false;
    }
    for (uint8_t bit = 0; bit < 8; bit++) {
      const uint16_t net = board.connectorNet(cable, connector, dataLine(bit).connectorPin);
      board.drive(board.addDriver(net), BoardSim::LZ, true);
    }
    return true;
  }

  // Whether the Z80 on the board stands still: while TEST* is held its
  // buffers are off and nothing of it reaches the connector - but on a
  // Rev A, whose RAS* goes on.
  bool z80OnBoardStill() const {
    return revision != BoardSim::Revision::A && board.level(z80BoardTest) == BoardSim::L0;
  }

  // The Model I's clock: 10.6445 MHz divided by six.
  static constexpr double Z80_HZ = 1774080.0;

  // The next event of the Z80 on the board; returns how many half
  // T-states later the one after it comes. What it runs is a loop shaped
  // like the ROM's keyboard routine, once for each row: the instructions
  // LD A,(BC) - whose second machine cycle reads the row - LD E,A,
  // XOR (HL), AND E, JR NZ, INC D, INC L, RLC C and JP P, 55 T-states,
  // fetched from 0400 on. Where in the ROM does not matter to the harness,
  // which counts only reads between 3800 and 3BFF; (HL) is the RAM where
  // the ROM keeps the rows it read last (4036 on). Each machine cycle is
  // timed as the Z80's data sheet draws it, in half T-states: the address
  // at the start of T1, MREQ* and RD* low half a T-state later; a fetch
  // lets go of both at the start of T3 and makes a refresh cycle (MREQ*
  // alone, from half into T3 to half into T4, the refresh address on the
  // low lines); a read lets go half into T3. A read of the keyboard holds
  // RD* low for two T-states: 1.13 us.
  uint8_t turnZ80OnBoard() {
    static const struct {
      bool fetch;
      uint16_t address;  // 0x3800: the row; 0x4036: its copy in RAM
    } LOOP[] = {
        {true, 0x0400}, {false, 0x3800},                   // LD A,(BC)
        {true, 0x0401},                                    // LD E,A
        {true, 0x0402}, {false, 0x4036},                   // XOR (HL)
        {true, 0x0403},                                    // AND E
        {true, 0x0404}, {false, 0x0405},                   // JR NZ,e
        {true, 0x0406},                                    // INC D
        {true, 0x0407},                                    // INC L
        {true, 0x0408}, {true, 0x0409},                    // RLC C
        {true, 0x040A}, {false, 0x040B}, {false, 0x040C},  // JP P,nn
    };
    const uint8_t cycles = (uint8_t)(sizeof(LOOP) / sizeof(LOOP[0]));
    const bool fetch = LOOP[z80Cycle_].fetch;
    uint16_t address = LOOP[z80Cycle_].address;
    if (address == 0x3800) {
      address = (uint16_t)(0x3800 | (1u << z80Row_));
    } else if (address == 0x4036) {
      address = (uint16_t)(0x4036 + z80Row_);
    }
    uint8_t wait = 1;
    board.hold();
    if (z80Event_ == 0) {
      setZ80Address_(address);
    } else if (z80Event_ == 1) {
      board.drive(z80Mreq, BoardSim::L0);
      board.drive(z80CpuRd, BoardSim::L0);
      wait = fetch ? 3 : 4;
    } else if (z80Event_ == 2) {
      board.drive(z80Mreq, BoardSim::L1);
      board.drive(z80CpuRd, BoardSim::L1);
      if (fetch) {
        setZ80Address_(z80Refresh_);
        z80Refresh_ = (uint16_t)((z80Refresh_ + 1) & 0x7F);
      }
    } else if (z80Event_ == 3) {
      board.drive(z80Mreq, BoardSim::L0);
      wait = 2;
    } else {
      board.drive(z80Mreq, BoardSim::L1);
    }
    board.release();
    z80Event_++;
    if (z80Event_ == (fetch ? 5 : 3)) {
      z80Event_ = 0;
      z80Cycle_++;
      if (z80Cycle_ == cycles) {
        z80Cycle_ = 0;
        z80Row_ = (uint8_t)((z80Row_ + 1) % 8);
      }
    }
    return wait;
  }

  void setZ80Address_(uint16_t address) {
    for (uint8_t i = 0; i < 16; i++) {
      board.drive(z80Address[i], (address >> i) & 1 ? BoardSim::L1 : BoardSim::L0);
    }
  }

  // A line of text in the Model I's video RAM, as its ROM would have left
  // it there: written through the connector by a second pair of hands, the
  // Z80 this model does not have, which then lets go of every line. Only
  // before the firmware has run, while the Mega's pins are still inputs.
  bool printOnScreen(uint8_t line, const std::string& text) {
    const bool modelI = target == Target::MODEL_I || target == Target::MODEL_I_WITH_EI;
    if (!modelI || line >= 16 || text.size() > 64) {
      return false;
    }
    BoardSim::SimBus writer(board, cable, connector);
    writer.begin();
    writer.releaseSharedLines();
    if (!writer.takeBus()) {
      return false;
    }
    for (size_t i = 0; i < text.size(); i++) {
      writer.writeMemory((uint16_t)(0x3C00 + line * 64 + i), (uint8_t)text[i]);
    }
    writer.releaseBus();
    for (uint8_t l = 0; l < (uint8_t)BoardSim::BusLine::COUNT; l++) {
      writer.configLine((BoardSim::BusLine)l, false);
      writer.writeLine((BoardSim::BusLine)l, false);
    }
    writer.configAddressBus(false);
    writer.writeAddressBus(0x0000);
    writer.configDataBus(false);
    writer.writeDataBus(0x00);
    return true;
  }

  // The made-up contents changed in a few bytes at the end of each 4K, so
  // that the three areas sum - as ROM Detection sums them, the bytes added
  // in 16 bits - to a, b and c: a known set without its image, which is not
  // in the repository. Rev G only, as for loadRom().
  bool setRomSums(uint16_t a, uint16_t b, uint16_t c) {
    if (revision != BoardSim::Revision::G) {
      return false;
    }
    return sumTo(romA, a) && sumTo(romA + 0x1000, b) && sumTo(romB, c);
  }

  // Changes the bytes of one 4K area from its end, each toward 00 or FF,
  // until the area sums to `wanted`; the shorter way round. False when the
  // area cannot get there.
  static bool sumTo(uint8_t* area, uint16_t wanted) {
    uint16_t sum = 0;
    for (uint16_t i = 0; i < 0x1000; i++) {
      sum = (uint16_t)(sum + area[i]);
    }
    int32_t delta = (int16_t)(uint16_t)(wanted - sum);
    for (int i = 0x0FFF; i >= 0 && delta != 0; i--) {
      const int32_t room = delta > 0 ? 0xFF - area[i] : -(int32_t)area[i];
      const int32_t step =
          delta > 0 ? (delta < room ? delta : room) : (delta > room ? delta : room);
      area[i] = (uint8_t)(area[i] + step);
      delta -= step;
    }
    return delta == 0;
  }

  // A ROM image of 12K (Level II) over the made-up contents. Rev G only:
  // the older boards hold 8K in their two sockets.
  bool loadRom(const char* path) {
    if (revision != BoardSim::Revision::G) {
      return false;
    }
    FILE* file = fopen(path, "rb");
    if (file == nullptr) {
      return false;
    }
    uint8_t image[0x3000];
    const size_t got = fread(image, 1, sizeof(image), file);
    fclose(file);
    if (got != sizeof(image)) {
      return false;
    }
    memcpy(romA, image, sizeof(romA));
    memcpy(romB, image + sizeof(romA), sizeof(romB));
    return true;
  }

  Target target;
  BoardSim::Revision revision;
  BoardSim::Board board;
  uint8_t cable;          // the board the harness's cable is on
  const char* connector;  // and its connector
  uint8_t keyboard;       // the Model I's keyboard, or NO_BOARD
  uint8_t ei;             // the Expansion Interface, or NO_BOARD
  int eiClock;
  uint32_t eiCrystalHz = 4000000;  // what is fitted as the interface's Y1
  int z80Ras = -1;                 // the drivers of startZ80Behind(), or -1
  int z80Rd = -1;
  uint16_t z80Test = 0;     // and the TEST* they let go for, or 0
  bool z80OnBoard = false;  // startZ80OnBoard() has run
  uint16_t z80Address[16];  // its drivers
  uint16_t z80Mreq = 0;
  uint16_t z80CpuRd = 0;
  uint16_t z80BoardTest = 0;  // the board's TEST*
  uint8_t z80Row_ = 0;        // the row of the keyboard it reads next
  uint8_t z80Cycle_ = 0;      // its machine cycle in the loop
  uint8_t z80Event_ = 0;      // and the event in that cycle
  uint16_t z80Refresh_ = 0;   // its refresh address
  CassetteCable cassette;     // fitted by a step, or not
  uint8_t romA[0x2000];
  uint8_t romB[0x1000];
};

class Bench {
 public:
  // hexPath: the firmware image as PlatformIO writes it. The ELF next to it,
  // the same name ending in .elf, gives the heap's variables if it is there.
  Bench(const char* hexPath, Target target, BoardSim::Revision revision = BoardSim::Revision::G)
      : rig(target, revision),
        avr_(nullptr),
        dirty_(true),
        floatingReadsHigh_(false),
        pressed_(0),
        tickDebt_(0),
        nanosecondDebt_(0),
        lastDisplayByte_(0),
        lastButtonRead_(0),
        loaded_(false) {
    memset(pinsOfPort_, 0, sizeof(pinsOfPort_));
    avr_ = avr_make_mcu_by_name("atmega2560");
    if (avr_ == nullptr) {
      loadError_ = "simavr has no ATmega2560";
      return;
    }
    avr_init(avr_);
    avr_->frequency = CPU_HZ;
    avr_->log = LOG_ERROR;
    // The shield's supply, against which the ADC measures the joystick.
    avr_->vcc = SUPPLY_MV;
    avr_->avcc = SUPPLY_MV;
    avr_->aref = SUPPLY_MV;
    std::vector<uint8_t> image;
    uint32_t start = 0;
    if (!readIntelHex(hexPath, image, start, loadError_)) {
      return;
    }
    if (start + image.size() > (uint32_t)avr_->flashend + 1) {
      loadError_ = "larger than the ATmega2560's flash";
      return;
    }
    memcpy(avr_->flash + start, image.data(), image.size());
    avr_->codeend = avr_->flashend;
    loaded_ = true;
    // Both figures stand for the whole scenario, restarts included.
    lowestSp_ = avr_->ramend;
    findHeap_(hexPath);

    connectBus_();
    connectSerial_();
    connectI2cPanel_();
    feedJoystick_();
  }

  virtual ~Bench() {
    if (avr_ != nullptr) {
      avr_terminate(avr_);
      free(avr_);
    }
  }

  bool loaded() const {
    return loaded_;
  }

  // Why the image did not load.
  const std::string& loadError() const {
    return loadError_;
  }

  // What an input pin of the Mega reads on a line that nothing drives or
  // pulls. Not known on the real bus: a result must not depend on it.
  void setFloatingReadsHigh(bool high) {
    floatingReadsHigh_ = high;
    dirty_ = true;
    feedJoystick_();
  }

  // ---------------------------------------------------------------------
  // Time
  // ---------------------------------------------------------------------

  uint64_t cycles() const {
    return avr_->cycle;
  }
  uint32_t milliseconds() const {
    return (uint32_t)(avr_->cycle / CYCLES_PER_MS);
  }

  // The lowest the stack pointer has been since the image was loaded.
  uint16_t lowestStack() const {
    return lowestSp_;
  }

  // The fewest bytes there have been between the top of the heap and the
  // stack pointer at any one instruction, or RAM_UNKNOWN without the ELF.
  // 0: they have met. RAM_NOT_MEASURED before the firmware's first
  // instruction; from then on there is a figure, since simavr starts with
  // RAM cleared and __brkval reads 0 until the start-up code clears it.
  uint32_t closestHeapAndStack() const {
    if (!ran_) {
      return RAM_NOT_MEASURED;
    }
    return heapKnown_ ? closest_ : RAM_UNKNOWN;
  }

  // The most the heap and the stack have held together at any one
  // instruction: what static data leaves them, less the closest they came.
  // Static data growing does not change it. RAM_UNKNOWN without the ELF,
  // RAM_NOT_MEASURED before the firmware's first instruction.
  uint32_t heapAndStackMost() const {
    const uint32_t closest = closestHeapAndStack();
    if (closest == RAM_NOT_MEASURED || closest == RAM_UNKNOWN) {
      return closest;
    }
    return (uint32_t)(avr_->ramend + 1 - heapStart_) - closest;
  }

  // One instruction of the firmware, and what follows from it.
  void step() {
    const avr_cycle_count_t before = avr_->cycle;
    avr_run(avr_);
    ran_ = true;
    const uint16_t sp = (uint16_t)(avr_->data[R_SPL] | (avr_->data[R_SPH] << 8));
    if (sp < lowestSp_) {
      lowestSp_ = sp;
    }
    if (heapKnown_) {
      // avr-libc: __brkval is 0 until the first malloc().
      const uint16_t brk = (uint16_t)(avr_->data[brkvalAt_] | (avr_->data[brkvalAt_ + 1] << 8));
      const uint16_t top = brk != 0 ? brk : heapStart_;
      // Before the start-up code has cleared .bss, __brkval holds what RAM
      // held: no heap then.
      if (top >= heapStart_ && top <= avr_->ramend) {
        const uint16_t gap = sp > top ? (uint16_t)(sp - top) : (uint16_t)0;
        if (gap < closest_) {
          closest_ = gap;
        }
      }
    }
    bool moved = false;  // the board changed a line by itself
    if (rig.eiClock >= 0) {
      const uint64_t cycles = (uint64_t)(avr_->cycle - before);
      // The oscillator turns over twice in a period of its crystal: with
      // 4 MHz, once in two cycles of the Mega.
      tickDebt_ += cycles * 2 * rig.eiCrystalHz;
      const uint32_t ticks = (uint32_t)(tickDebt_ / CPU_HZ);
      if (ticks != 0) {
        tickDebt_ -= (uint64_t)ticks * CPU_HZ;
        rig.board.run(rig.eiClock, ticks);
        dirty_ = true;
        moved = true;
      }
      // The board's clock moves as far: the drive motors' one-shot ends by it.
      nanosecondDebt_ += cycles * 1000000000ULL;
      const uint64_t nanoseconds = nanosecondDebt_ / CPU_HZ;
      if (nanoseconds != 0) {
        nanosecondDebt_ -= nanoseconds * CPU_HZ;
        rig.board.elapse(nanoseconds);
        dirty_ = true;
        moved = true;
      }
    }
    if (rig.z80Ras >= 0 && avr_->cycle >= z80Next_) {
      z80Reading_ = !z80Reading_;
      rig.turnZ80(z80Reading_);
      z80Next_ = avr_->cycle + 2 * (CPU_HZ / 1000000);  // every two microseconds
      dirty_ = true;
      moved = true;
    } else if (rig.z80Ras >= 0 && rig.z80Gated() != z80Gated_) {
      // TEST* has just been taken or let go: the buffers follow at once.
      rig.turnZ80(z80Reading_);
      dirty_ = true;
      moved = true;
    }
    if (rig.z80Ras >= 0) {
      z80Gated_ = rig.z80Gated();
    }
    if (rig.z80OnBoard && (double)avr_->cycle >= z80At_) {
      if (rig.z80OnBoardStill()) {
        z80At_ = (double)avr_->cycle + 1;
      } else {
        z80At_ = std::max(z80At_, (double)avr_->cycle) +
                 rig.turnZ80OnBoard() * (CPU_HZ / Rig::Z80_HZ / 2);
        dirty_ = true;
        moved = true;
      }
    }
    if (moved) {
      boardChangedBySim_();
    }
    if (dirty_) {
      syncInputs_();
    }
  }

  void runFor(uint32_t ms) {
    const uint64_t until = avr_->cycle + (uint64_t)ms * CYCLES_PER_MS;
    while (avr_->cycle < until && running()) {
      step();
    }
  }

  // Runs until the serial log holds `text` after position `from`, or for
  // `timeoutMs`. Returns where the text begins, or npos.
  size_t runUntilLog(const char* text, uint32_t timeoutMs, size_t from = 0) {
    const uint64_t until = avr_->cycle + (uint64_t)timeoutMs * CYCLES_PER_MS;
    size_t scanned = from;
    for (;;) {
      const size_t at = log_.find(text, scanned);
      if (at != std::string::npos) {
        return at;
      }
      // Whatever arrives next can only complete a match that begins here.
      const size_t length = strlen(text);
      scanned = log_.size() > length ? log_.size() - length : 0;
      if (scanned < from) {
        scanned = from;
      }
      if (avr_->cycle >= until || !running()) {
        return std::string::npos;
      }
      for (uint16_t i = 0; i < 2000 && avr_->cycle < until; i++) {
        step();
      }
    }
  }

  // False once the simulated Mega has stopped: crashed, or done.
  bool running() const {
    return avr_->state == cpu_Running || avr_->state == cpu_Sleeping;
  }

  // How often the firmware started again after its first start: its first
  // log line came again. A program that runs away wraps around to the reset
  // vector and starts over; without this the bench would not notice.
  uint32_t restarts() const {
    return restarts_;
  }
  // That first line, without its line end; empty until it has ended.
  const std::string& firstLine() const {
    return firstLine_;
  }

  // The board's nets changed outside a port write of the firmware (a fault,
  // a key, RESET): the Mega's input pins read the new levels from the next
  // instruction on, not from the firmware's next port write.
  virtual void boardChanged() {
    dirty_ = true;
  }

  // The Mega's program counter set to the reset vector, nothing else reset:
  // what a jump into unprogrammed flash comes to once it wraps around.
  void jumpToStart() {
    avr_->pc = 0;
  }

  // The Mega reset, as by its reset button or by a terminal opening the
  // serial port. simavr clears the port registers without a write the bench
  // would hear, so every port is put on the board again: all pins inputs.
  void resetMega() {
    avr_reset(avr_);
    static const char ports[] = {'A', 'C', 'D', 'E', 'F', 'G', 'H', 'J', 'K', 'L'};
    for (size_t i = 0; i < sizeof(ports); i++) {
      applyPort_(ports[i], true, 0);
    }
  }

  // ---------------------------------------------------------------------
  // The operator
  // ---------------------------------------------------------------------

  // The shield's joystick, an optional module: not fitted unless a step
  // fits it. Fitted, its axes are where setJoystick() put them, centred
  // until then. Not fitted, nothing drives A12 and A13: each reads the
  // supply while the firmware has its pull-up on, and otherwise what an
  // undriven line reads (setFloatingReadsHigh) - 0 V unless said, which the
  // library would read as a stick held up and to the left.
  void fitJoystick() {
    joystickFitted_ = true;
    feedJoystick_();
  }
  bool joystickFitted() const {
    return joystickFitted_;
  }

  // Where the fitted stick is: x and y each -1, 0 or 1 (left, centre, right;
  // up, centre, down), as the library reads them: an axis below a quarter of
  // the supply or above three quarters is moved.
  void setJoystick(int x, int y) {
    joystickX_ = x;
    joystickY_ = y;
    feedJoystick_();
  }

  // The joystick's button, on Mega pin 39 with its pull-up: released unless
  // a step presses it.
  void setJoystickButton(bool down) {
    joystickDown_ = down;
    dirty_ = true;
  }

  void hold(Button button, bool down) {
    const uint8_t mask = (uint8_t)(1 << (uint8_t)button);
    pressed_ = down ? (uint8_t)(pressed_ | mask) : (uint8_t)(pressed_ & ~mask);
    dirty_ = true;
  }

  // Runs until the firmware has sent nothing to its display for `quietMs`:
  // the screen is drawn and the firmware is looking at its buttons again.
  // Gives up after `timeoutMs`, for the screens that never stop drawing.
  void waitForDisplay(uint32_t quietMs = 150, uint32_t timeoutMs = 6000) {
    const uint64_t until = avr_->cycle + (uint64_t)timeoutMs * CYCLES_PER_MS;
    const uint64_t quiet = (uint64_t)quietMs * CYCLES_PER_MS;
    const uint64_t from = avr_->cycle;
    while (avr_->cycle < until && running()) {
      const uint64_t last = lastDisplayByte_ > from ? lastDisplayByte_ : from;
      if (avr_->cycle - last >= quiet) {
        return;
      }
      step();
    }
  }

  // Runs until the firmware reads its buttons: a screen that computes before
  // it draws - the parts ledger is judged for most of a second - sends the
  // display nothing then, and does not look at them either. Gives up after
  // `timeoutMs`.
  void waitForButtons(uint32_t timeoutMs = 6000) {
    const uint64_t until = avr_->cycle + (uint64_t)timeoutMs * CYCLES_PER_MS;
    const uint64_t from = avr_->cycle;
    while (avr_->cycle < until && running() && lastButtonRead_ <= from) {
      step();
    }
  }

  // A press as an operator makes it: when the screen has been drawn, down
  // for a moment, up again. The firmware looks at its buttons between two
  // things it draws, and a screen takes from half a second to several to
  // draw: a press made while it draws, or computes, is lost - as it is on the
  // device.
  void press(Button button, uint32_t downMs = 200) {
    waitForDisplay();
    waitForButtons();
    hold(button, true);
    runFor(downMs);
    hold(button, false);
    runFor(50);
  }

  // ---------------------------------------------------------------------
  // What the firmware said
  // ---------------------------------------------------------------------

  const std::string& log() const {
    return log_;
  }

  // The Mega's registers, for whoever watches its pins. While a write is
  // being applied the register that is written reads as it will be: simavr
  // stores it only afterwards, and a monitor that looked at the stored value
  // would judge every write one write late - and miss what lasts from one
  // write to the next.
  uint8_t ddr(char port) const {
    return writing_ == port && writingDirection_ ? writingValue_
                                                 : avr_->data[pinAddress_(port) + 1];
  }
  uint8_t latch(char port) const {
    return writing_ == port && !writingDirection_ ? writingValue_
                                                  : avr_->data[pinAddress_(port) + 2];
  }

  Rig rig;

 protected:
  // Called after the pins of a port were put on the board: for monitors.
  // direction: the firmware wrote the port's direction register, not its
  // latch.
  virtual void portChanged_(char /*port*/, bool /*direction*/) {}

  // Called after the board changed lines by itself, between two port
  // writes: the interface's clock turned over, the board's time moved on (a
  // one-shot can end), or a Z80 took a step. For monitors of what the board
  // does against the Mega's pins as they stand.
  virtual void boardChangedBySim_() {}

  // Called when the firmware has ended a line of its serial log: the line,
  // without its line end.
  virtual void logLineEnded_(const std::string& /*line*/) {}

  // Called, once hearEveryPortWrite_() has run, for a write of the value the
  // register holds: nothing changes on the pins.
  virtual void portRewritten_(char /*port*/, bool /*direction*/) {}

  // From here on every write of a port's latch or direction is told, also
  // one that changes nothing: to portRewritten_(), not portChanged_().
  void hearEveryPortWrite_() {
    for (size_t i = 0; i < sizeof(hooks_) / sizeof(hooks_[0]); i++) {
      avr_irq_t* base = avr_io_getirq(avr_, AVR_IOCTL_IOPORT_GETIRQ(hooks_[i].port), 0);
      base[IOPORT_IRQ_DIRECTION_ALL].flags &= ~IRQ_FLAG_FILTERED;
      base[IOPORT_IRQ_REG_PORT].flags &= ~IRQ_FLAG_FILTERED;
    }
  }

 private:
  // The addresses of avr-libc's __brkval and __heap_start, from the ELF
  // next to the image. Without them closestHeapAndStack() has no figure.
  void findHeap_(const char* hexPath) {
    std::string elf = hexPath;
    const size_t dot = elf.rfind(".hex");
    if (dot == std::string::npos || dot + 4 != elf.size()) {
      return;
    }
    elf.replace(dot, 4, ".elf");
    std::vector<uint32_t> found;
    if (!ElfSymbols::find(elf, {"__brkval", "__heap_start"}, found) || found[0] == 0 ||
        found[1] == 0) {
      return;
    }
    // AVR data addresses are 0x800000 and up in an ELF file.
    brkvalAt_ = (uint16_t)(found[0] & 0xFFFF);
    heapStart_ = (uint16_t)(found[1] & 0xFFFF);
    heapKnown_ = brkvalAt_ + 1u <= avr_->ramend;
  }

  struct Pin {
    char port;
    uint8_t bit;
    uint16_t net;
    uint16_t driver;
  };
  struct PortHook {
    Bench* bench;
    char port;
    bool heard[2];  // a write of the latch [0], of the direction [1], since the start
  };
  struct ReadHook {
    Bench* bench;
    char port;
    avr_io_read_t inner;  // simavr's own handler, asked first
    void* innerParam;
  };

  static uint16_t pinAddress_(char port) {
    // PINx in the Mega's data space; DDRx and PORTx follow it.
    switch (port) {
      case 'A':
        return 0x20;
      case 'B':
        return 0x23;
      case 'C':
        return 0x26;
      case 'D':
        return 0x29;
      case 'E':
        return 0x2C;
      case 'F':
        return 0x2F;
      case 'G':
        return 0x32;
      case 'H':
        return 0x100;
      case 'J':
        return 0x103;
      case 'K':
        return 0x106;
      default:
        return 0x109;  // L
    }
  }

  void addPin_(char port, uint8_t bit, uint8_t connectorPin) {
    Pin pin;
    pin.port = port;
    pin.bit = bit;
    pin.net = rig.board.connectorNet(rig.cable, rig.connector, connectorPin);
    pin.driver = rig.board.addDriver(pin.net);
    pins_.push_back(pin);
  }

  // The pins of the library's port_config.h, and pin 17 on the edge
  // connector's pin 39.
  void connectBus_() {
    for (uint8_t i = 0; i < BUS_LINE_COUNT; i++) {
      addPin_(BUS_LINES[i].port, BUS_LINES[i].bit, BUS_LINES[i].connectorPin);
    }
    addPin_(EDGE_PIN_39.port, EDGE_PIN_39.bit, EDGE_PIN_39.connectorPin);

    // Every port that has a pin on the board or a button: told when the
    // firmware writes its direction or its latch.
    static const char ports[] = {'A', 'C', 'D', 'E', 'F', 'G', 'H', 'J', 'K', 'L'};
    for (size_t i = 0; i < sizeof(ports); i++) {
      hooks_[i].bench = this;
      hooks_[i].port = ports[i];
      hooks_[i].heard[0] = hooks_[i].heard[1] = false;
      avr_irq_t* base = avr_io_getirq(avr_, AVR_IOCTL_IOPORT_GETIRQ(ports[i]), 0);
      avr_irq_register_notify(base + IOPORT_IRQ_DIRECTION_ALL, onPortWrite_, &hooks_[i]);
      avr_irq_register_notify(base + IOPORT_IRQ_REG_PORT, onPortWrite_, &hooks_[i]);
    }
    for (size_t i = 0; i < pins_.size(); i++) {
      pinsOfPort_[pins_[i].port - 'A']++;
    }

    // Reads of those ports' pin registers come here first. simavr answers
    // an output pin with its latch; the chip answers with the pin.
    for (size_t i = 0; i < sizeof(ports); i++) {
      if (pinsOfPort_[ports[i] - 'A'] == 0) {
        continue;
      }
      const avr_io_addr_t io = AVR_DATA_TO_IO(pinAddress_(ports[i]));
      readHooks_[i].bench = this;
      readHooks_[i].port = ports[i];
      readHooks_[i].inner = avr_->io[io].r.c;
      readHooks_[i].innerParam = avr_->io[io].r.param;
      avr_->io[io].r.c = onPinRead_;
      avr_->io[io].r.param = &readHooks_[i];
    }

    // Reads of the buttons' pin registers are noted, after whatever answers
    // them: the firmware is looking at its buttons.
    static const char buttonPorts[] = {'G', 'K'};
    for (size_t i = 0; i < sizeof(buttonPorts); i++) {
      const avr_io_addr_t io = AVR_DATA_TO_IO(pinAddress_(buttonPorts[i]));
      buttonHooks_[i].bench = this;
      buttonHooks_[i].port = buttonPorts[i];
      buttonHooks_[i].inner = avr_->io[io].r.c;
      buttonHooks_[i].innerParam = avr_->io[io].r.param;
      avr_->io[io].r.c = onButtonRead_;
      avr_->io[io].r.param = &buttonHooks_[i];
    }
  }

  static uint8_t onButtonRead_(struct avr_t* avr, avr_io_addr_t address, void* param) {
    ReadHook* hook = static_cast<ReadHook*>(param);
    hook->bench->lastButtonRead_ = avr->cycle;
    return hook->inner(avr, address, hook->innerParam);
  }

  static uint8_t onPinRead_(struct avr_t* avr, avr_io_addr_t address, void* param) {
    ReadHook* hook = static_cast<ReadHook*>(param);
    uint8_t value = hook->inner(avr, address, hook->innerParam);
    const Bench* bench = hook->bench;
    const uint8_t outputs = avr->data[address + 1];
    for (size_t i = 0; i < bench->pins_.size(); i++) {
      const Pin& pin = bench->pins_[i];
      const uint8_t mask = (uint8_t)(1 << pin.bit);
      if (pin.port != hook->port || (outputs & mask) == 0) {
        continue;
      }
      const bool high = bench->rig.board.level(pin.net) == BoardSim::L1;
      value = high ? (uint8_t)(value | mask) : (uint8_t)(value & ~mask);
    }
    return value;
  }

  // simavr tells a write only when it changes the register - but its first -
  // unless hearEveryPortWrite_() has lifted that: then a write of the value
  // the register holds comes here too, and changes nothing on the pins. The
  // IRQ's value is still the one before (sim_irq.c).
  static void onPortWrite_(struct avr_irq_t* irq, uint32_t value, void* param) {
    PortHook* hook = static_cast<PortHook*>(param);
    const bool direction = irq->irq == IOPORT_IRQ_DIRECTION_ALL;
    if (hook->heard[direction] && value == irq->value) {
      hook->bench->portRewritten_(hook->port, direction);
      return;
    }
    hook->heard[direction] = true;
    hook->bench->applyPort_(hook->port, direction, (uint8_t)value);
  }

  // The firmware wrote DDRx or PORTx: the notification comes before simavr
  // has stored the value, so the new one is taken from the notification and
  // the other register from the Mega's memory.
  void applyPort_(char port, bool direction, uint8_t value) {
    dirty_ = true;
    if (port == JOYSTICK_AXES_PORT) {  // a pull-up of an axis, on or off
      const uint16_t address = pinAddress_(port);
      feedJoystick_(direction ? value : avr_->data[address + 1],
                    direction ? avr_->data[address + 2] : value);
    }
    if (port == CASSETTE_IN_PORT && rig.cassette.fitted()) {  // A14, the cassette input
      const uint16_t address = pinAddress_(port);
      const uint8_t outputs = direction ? value : avr_->data[address + 1];
      const uint8_t latches = direction ? avr_->data[address + 2] : value;
      rig.cassette.input(rig.board, ((outputs & latches) >> CASSETTE_IN_BIT) & 1);
    }
    if (pinsOfPort_[port - 'A'] == 0) {
      return;
    }
    const uint16_t address = pinAddress_(port);
    const uint8_t ddrNow = direction ? value : avr_->data[address + 1];
    const uint8_t latchNow = direction ? avr_->data[address + 2] : value;
    rig.board.hold();
    for (size_t i = 0; i < pins_.size(); i++) {
      const Pin& pin = pins_[i];
      if (pin.port != port) {
        continue;
      }
      const bool output = ((ddrNow >> pin.bit) & 1) != 0;
      const bool high = ((latchNow >> pin.bit) & 1) != 0;
      if (output) {
        rig.board.drive(pin.driver, high ? BoardSim::L1 : BoardSim::L0);
      } else {
        rig.board.drive(pin.driver, BoardSim::LZ, high);
      }
    }
    rig.board.release();
    writing_ = port;
    writingDirection_ = direction;
    writingValue_ = value;
    portChanged_(port, direction);
    writing_ = 0;
  }

  // The joystick's axes into the ADC (fitJoystick()), from the direction and
  // latch registers of their port: those the firmware is writing, or those
  // it has.
  void feedJoystick_(uint8_t ddr, uint8_t latch) {
    const int position[] = {joystickX_, joystickY_};
    const uint8_t bits[] = {JOYSTICK_X_BIT, JOYSTICK_Y_BIT};
    const int channels[] = {ADC_IRQ_ADC12, ADC_IRQ_ADC13};
    for (int i = 0; i < 2; i++) {
      uint32_t mv;
      if (joystickFitted_) {
        const uint32_t levels[] = {0, SUPPLY_MV / 2, SUPPLY_MV};
        mv = levels[position[i] + 1];
      } else {
        const bool pullUp = ((ddr >> bits[i]) & 1) == 0 && ((latch >> bits[i]) & 1) != 0;
        mv = pullUp || floatingReadsHigh_ ? SUPPLY_MV : 0;
      }
      avr_raise_irq(avr_io_getirq(avr_, AVR_IOCTL_ADC_GETIRQ, channels[i]), mv);
    }
  }
  void feedJoystick_() {
    const uint16_t address = pinAddress_(JOYSTICK_AXES_PORT);
    feedJoystick_(avr_->data[address + 1], avr_->data[address + 2]);
  }

  // The board's levels, and the buttons, into the Mega's pin registers.
  void syncInputs_() {
    dirty_ = false;
    for (size_t i = 0; i < pins_.size(); i++) {
      const Pin& pin = pins_[i];
      const BoardSim::Level level = rig.board.level(pin.net);
      setInput_(pin.port, pin.bit,
                level == BoardSim::LZ ? floatingReadsHigh_ : level == BoardSim::L1);
    }
    // A button pulls its pin to ground; let go, the pin's pull-up holds it high.
    for (uint8_t i = 0; i < (uint8_t)Button::COUNT; i++) {
      setInput_(BUTTON_PINS[i].port, BUTTON_PINS[i].bit, !isDown_((Button)i));
    }
    setInput_(JOYSTICK_BUTTON_PIN.port, JOYSTICK_BUTTON_PIN.bit, !joystickDown_);
    if (rig.cassette.fitted()) {
      syncCassette_();
    }
  }

  // The cassette cable's two remote pins, and its output into the ADC.
  void syncCassette_() {
    const uint16_t address = pinAddress_(RELAY_PORT);
    const uint8_t bits[] = {CR1_BIT, CR2_BIT};
    bool output[2];
    bool latch[2];
    for (int i = 0; i < 2; i++) {
      output[i] = ((avr_->data[address + 1] >> bits[i]) & 1) != 0;
      latch[i] = ((avr_->data[address + 2] >> bits[i]) & 1) != 0;
    }
    bool level[2];
    CassetteCable::remoteLevels(rig.cassette.relayClosed(rig.board), output, latch,
                                floatingReadsHigh_, level);
    setInput_(RELAY_PORT, CR1_BIT, level[0]);
    setInput_(RELAY_PORT, CR2_BIT, level[1]);
    const uint32_t mv = rig.cassette.outputMv(rig.board);
    if (mv != cassetteMv_) {
      cassetteMv_ = mv;
      avr_raise_irq(avr_io_getirq(avr_, AVR_IOCTL_ADC_GETIRQ, ADC_IRQ_ADC15), mv);
    }
  }

  bool isDown_(Button button) const {
    return (pressed_ & (1 << (uint8_t)button)) != 0;
  }

  void setInput_(char port, uint8_t bit, bool high) {
    const uint16_t address = pinAddress_(port);
    const uint8_t mask = (uint8_t)(1 << bit);
    if (avr_->data[address + 1] & mask) {
      return;  // an output: the Mega reads its own latch
    }
    avr_->data[address] =
        high ? (uint8_t)(avr_->data[address] | mask) : (uint8_t)(avr_->data[address] & ~mask);
  }

  void connectSerial_() {
    uint32_t flags = 0;
    avr_ioctl(avr_, AVR_IOCTL_UART_GET_FLAGS('0'), &flags);
    flags &= ~(uint32_t)(AVR_UART_FLAG_STDIO | AVR_UART_FLAG_POLL_SLEEP);
    avr_ioctl(avr_, AVR_IOCTL_UART_SET_FLAGS('0'), &flags);
    avr_irq_t* out = avr_io_getirq(avr_, AVR_IOCTL_UART_GETIRQ('0'), UART_IRQ_OUTPUT);
    avr_irq_register_notify(out, onSerial_, this);
    avr_irq_t* display = avr_io_getirq(avr_, AVR_IOCTL_SPI_GETIRQ(0), SPI_IRQ_OUTPUT);
    avr_irq_register_notify(display, onDisplay_, this);
  }

  static void onDisplay_(struct avr_irq_t*, uint32_t, void* param) {
    Bench* bench = static_cast<Bench*>(param);
    bench->lastDisplayByte_ = bench->avr_->cycle;
  }

  // The panel of an I2C display on the shield's pins 20 and 21, at the
  // address the library's Display_SH1106 gives it: it acknowledges that
  // address, written to, and every byte that follows it, and keeps none -
  // only that the firmware is sending is noted, as on SPI. Nothing else
  // answers on the bus: another address is not acknowledged, and neither is
  // a read, since the model has nothing to give and no driver the firmware
  // builds reads its panel. An image that does not drive its display on I2C
  // never starts a transfer, and nothing changes for it.
  static const uint8_t I2C_PANEL = 0x3C;

  void connectI2cPanel_() {
    i2cIn_ = avr_io_getirq(avr_, AVR_IOCTL_TWI_GETIRQ(0), TWI_IRQ_INPUT);
    avr_irq_register_notify(avr_io_getirq(avr_, AVR_IOCTL_TWI_GETIRQ(0), TWI_IRQ_OUTPUT), onI2c_,
                            this);
  }

  // simavr's TWI tells each step of a transfer the firmware makes as the
  // master, and takes the acknowledge in the same call (sim/avr_twi.c of
  // simavr): the address byte as TWI_COND_START, each byte written after it
  // as TWI_COND_WRITE, the end as TWI_COND_STOP. Without the acknowledge the
  // firmware reads a NACK, as from an empty bus.
  static void onI2c_(struct avr_irq_t*, uint32_t value, void* param) {
    Bench* bench = static_cast<Bench*>(param);
    avr_twi_msg_irq_t message;
    message.u.v = value;
    const uint8_t condition = message.u.twi.msg;
    if (condition & TWI_COND_STOP) {
      bench->i2cAddressed_ = false;
    }
    if (condition & TWI_COND_START) {
      // The address byte: seven bits of address, then 0 for a write.
      bench->i2cAddressed_ = message.u.twi.addr == (uint8_t)(I2C_PANEL << 1);
      if (bench->i2cAddressed_) {
        bench->acknowledgeI2c_(message.u.twi.addr);
      }
    } else if ((condition & TWI_COND_WRITE) && bench->i2cAddressed_) {
      bench->acknowledgeI2c_(message.u.twi.addr);
      bench->lastDisplayByte_ = bench->avr_->cycle;
    }
  }

  void acknowledgeI2c_(uint8_t address) {
    avr_raise_irq(i2cIn_, avr_twi_irq_msg(TWI_COND_ACK, address, 1));
  }

  static void onSerial_(struct avr_irq_t*, uint32_t value, void* param) {
    Bench* bench = static_cast<Bench*>(param);
    bench->log_.push_back((char)value);
    if (value != '\n') {
      return;
    }
    // A finished line. The first one the firmware writes comes again only
    // when it has started again: a crash that wrapped to the reset vector,
    // or a reset. It then ends a line, since a start can cut the line that
    // was being written.
    std::string line = bench->log_.substr(bench->lineStart_);
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
      line.pop_back();
    }
    bench->lineStart_ = bench->log_.size();
    bench->logLineEnded_(line);
    if (bench->firstLine_.empty()) {
      bench->firstLine_ = line;
    } else if (line.size() >= bench->firstLine_.size() &&
               line.compare(line.size() - bench->firstLine_.size(), std::string::npos,
                            bench->firstLine_) == 0) {
      bench->restarts_++;
    }
  }

 protected:
  avr_t* avr_;

 private:
  std::vector<Pin> pins_;
  PortHook hooks_[10];
  ReadHook readHooks_[10];
  ReadHook buttonHooks_[2];
  uint8_t pinsOfPort_[12];
  bool dirty_;
  uint64_t z80Next_ = 0;     // when the Z80 behind the interface turns next
  bool z80Reading_ = false;  // and whether it is in a read cycle
  bool z80Gated_ = false;    // and whether TEST* held it, when last looked
  double z80At_ = 0;         // when the Z80 on a Model I's board turns next
  char writing_ = 0;         // the port whose register is being written, see ddr()
  bool writingDirection_ = false;
  uint8_t writingValue_ = 0;
  bool floatingReadsHigh_;
  uint8_t pressed_;
  uint64_t tickDebt_;        // turns of the interface's oscillator still owed, times CPU_HZ
  uint64_t nanosecondDebt_;  // the board's time still owed, times CPU_HZ
  uint64_t lastDisplayByte_;
  uint64_t lastButtonRead_;     // the cycle the firmware last read a button
  avr_irq_t* i2cIn_ = nullptr;  // what the Mega's TWI hears from the bus
  bool i2cAddressed_ = false;   // the I2C panel was addressed, and no stop since
  bool loaded_;
  std::string loadError_;
  std::string log_;
  bool joystickDown_ = false;
  bool joystickFitted_ = false;
  int joystickX_ = 0;  // where a fitted stick is, -1 to 1
  int joystickY_ = 0;
  // What the ADC was last given on A15, the cassette's output; none yet.
  uint32_t cassetteMv_ = 0xFFFFFFFF;
  uint16_t lowestSp_ = 0xFFFF;  // see lowestStack()
  bool ran_ = false;            // an instruction of the firmware has run
  bool heapKnown_ = false;      // see closestHeapAndStack()
  uint16_t brkvalAt_ = 0;
  uint16_t heapStart_ = 0;
  uint16_t closest_ = 0xFFFF;
  size_t lineStart_ = 0;   // where the line being received begins in log_
  std::string firstLine_;  // the first line the firmware wrote
  uint32_t restarts_ = 0;  // how often that line came again
};

}  // namespace SimBench

#endif  // SIM_BENCH_H
