#ifndef SIM_RIG_H
#define SIM_RIG_H

// What is on the other end of the harness's cable: the boards of
// test/support/boardsim put together and powered, and what the bench has
// in place of what the models lack - a Z80 behind an Expansion Interface,
// the Z80 of a Model I running the shape of the ROM's keyboard scan, a
// ROM's contents, a line on the screen. No simavr here, so the host tests
// read it too (test/test_sim_rig); Bench.h puts the Mega's pins on it.

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include "CassetteCable.h"
#include "PinMap.h"
#include "Rs232Card.h"
#include "boardsim/ModelIMachine.h"
#include "boardsim/OpenCable.h"

namespace SimBench {

// What is on the other end of the harness's cable.
// EI_OUTWARD: the cable on the outward connector of an Expansion Interface
// (J3), where the interface's own buffers drive the address lines, RD* and
// WR*, and RAS*, CAS* and MUX are not connected.
enum class Target : uint8_t { NOTHING, MODEL_I, MODEL_I_WITH_EI, EI_ALONE, EI_OUTWARD };

// Whether a Model I is on the bench, and whether an Expansion Interface is.
inline bool hasModelI(Target target) {
  return target == Target::MODEL_I || target == Target::MODEL_I_WITH_EI;
}
inline bool hasEi(Target target) {
  return target == Target::MODEL_I_WITH_EI || target == Target::EI_ALONE ||
         target == Target::EI_OUTWARD;
}

// A board number for a board that is not on the bench.
const uint8_t NO_BOARD = 0xFF;

// The boards on the cable, put together and powered.
class Rig {
 public:
  // The Model I's clock: 10.6445 MHz divided by six.
  static constexpr double Z80_HZ = 1774080.0;

  Rig(Target rigTarget, BoardSim::Revision rigRevision)
      : target(rigTarget),
        revision(rigRevision),
        cable(0),
        connector("J1"),
        keyboard(NO_BOARD),
        ei(NO_BOARD),
        eiClock_(-1) {
    const bool modelI = hasModelI(target);
    const bool expansion = hasEi(target);
    if (modelI) {
      cable = board.add(BoardSim::mainBoardOf(revision));
      connector = "J4";
      keyboard = board.add(BoardAlps::DEF);
      BoardSim::joinKeyboard(board, revision, cable, keyboard);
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
      eiClock_ = board.clockOf(board.part("Z19", ei));
    }
    if (modelI) {
      // Rev G and the Japanese board: 8K and 4K; before Rev G two 4K parts
      // told apart by A12 (ModelIMachine.h). Contents that say where they
      // are, unless a ROM image is loaded over them.
      const BoardSim::RomSockets sockets = BoardSim::romSocketsOf(revision);
      const bool twoSelects = sockets.twoSelects;
      for (uint16_t i = 0; i < sizeof(romA_); i++) {
        romA_[i] = BoardSim::romByteAt(i);
      }
      for (uint16_t i = 0; i < sizeof(romB_); i++) {
        romB_[i] = BoardSim::romByteAt((uint16_t)((twoSelects ? 0x2000 : 0x1000) + i));
      }
      board.setRom(board.part(sockets.first, cable), romA_, twoSelects ? 0x2000 : 0x1000);
      board.setRom(board.part(sockets.second, cable), romB_, sizeof(romB_));
    }
  }

  // The interface's oscillator, which the bench turns over by the Mega's
  // clock (Board::run()), or -1 on a target without an interface.
  int eiClock() const {
    return eiClock_;
  }

  // What is fitted as the interface's Y1: 4 MHz unless a step says.
  uint32_t eiCrystalHz() const {
    return eiCrystalHz_;
  }
  void setEiCrystalHz(uint32_t hz) {
    eiCrystalHz_ = hz;
  }

  // A Z80 behind an Expansion Interface that stands alone on the bench:
  // the two lines the harness listens to, RAS* and RD*, driven on the
  // interface's own bus connector as a running Model I drives them. The
  // models have no Z80; this is all of one that is needed to be heard. The
  // Model I's buffers let go of both while TEST* is held, and so do these.
  bool startZ80Behind() {
    if (!hasEi(target) || hasModelI(target)) {
      return false;
    }
    z80Ras_ = board.addDriver(board.connectorNet(ei, "J2", busLine("RAS*")->connectorPin));
    z80Rd_ = board.addDriver(board.connectorNet(ei, "J2", busLine("RD*")->connectorPin));
    z80Test_ = board.connectorNet(ei, "J2", busLine("TEST*")->connectorPin);
    board.drive(z80Ras_, BoardSim::L1);
    board.drive(z80Rd_, BoardSim::L1);
    return true;
  }

  // Whether startZ80Behind() has run.
  bool z80Behind() const {
    return z80Ras_ >= 0;
  }

  // Whether TEST* is held on the connector that Z80 is behind.
  bool z80Gated() const {
    return z80Test_ != 0 && board.level(z80Test_) == BoardSim::L0;
  }

  // One step of that Z80: a read cycle of two microseconds, then two of
  // rest; nothing while TEST* is held.
  void turnZ80(bool reading) {
    const bool gated = z80Gated();
    board.hold();
    board.drive(z80Ras_, gated ? BoardSim::LZ : reading ? BoardSim::L0 : BoardSim::L1);
    board.drive(z80Rd_, gated ? BoardSim::LZ : reading ? BoardSim::L0 : BoardSim::L1);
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
    if (!hasModelI(target)) {
      return false;
    }
    char name[24];
    for (uint8_t i = 0; i < 16; i++) {
      snprintf(name, sizeof(name), "/CPU Gating/ZA%u", (unsigned)i);
      const uint16_t net = board.net(name, cable);
      if (net == 0) {
        return false;
      }
      z80Address_[i] = board.addDriver(net);
    }
    const uint16_t mreq = board.net("/CPU Gating/~{ZRAS}", cable);
    const uint16_t rd = board.net("Net-(Z40-~{RD})", cable);
    const uint16_t wr = board.net("Net-(Z40-~{WR})", cable);
    const uint16_t iorq = board.net("Net-(Z40-~{IORQ})", cable);
    z80BoardTest_ = board.net("/CPU Gating/~{TEST}", cable);
    if (mreq == 0 || rd == 0 || wr == 0 || iorq == 0 || z80BoardTest_ == 0) {
      return false;
    }
    z80Mreq_ = board.addDriver(mreq);
    z80CpuRd_ = board.addDriver(rd);
    board.drive(z80Mreq_, BoardSim::L1);
    board.drive(z80CpuRd_, BoardSim::L1);
    board.drive(board.addDriver(wr), BoardSim::L1);
    board.drive(board.addDriver(iorq), BoardSim::L1);
    z80OnBoard_ = true;
    return true;
  }

  // Whether startZ80OnBoard() has run.
  bool z80OnBoard() const {
    return z80OnBoard_;
  }

  // The cassette cable from the Model I's own socket to the shield
  // (CassetteCable.h), whether or not an interface is on the bus. False on
  // a target without a Model I.
  bool fitCassetteCable() {
    return hasModelI(target) && cassette.fit(board, cable);
  }

  // The RS-232 card in the interface's J10 (Rs232Card.h). False on a target
  // without an interface.
  bool fitRs232Card() {
    if (!hasEi(target)) {
      return false;
    }
    rs232.fit(board, ei);
    return true;
  }

  // A 4.7k resistor from each of D0-D7 of the connector the cable is on to
  // +5 V: the pack a Japanese main board has there (RP1 in the TEC 20 and 50
  // netlists), and no US board. The model of the Japanese board (target
  // model-i jap20) has its own; this one, on any board on the cable, is that
  // part of one without the rest - what the bus check and the quick probes
  // meet of it. A weak pull: whatever drives a line wins over it, the Mega's
  // pin included, and it fights nothing. False on a target without a Model I.
  bool fitDataPullUps() {
    if (!hasModelI(target)) {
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
    return revision != BoardSim::Revision::A && board.level(z80BoardTest_) == BoardSim::L0;
  }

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
      board.drive(z80Mreq_, BoardSim::L0);
      board.drive(z80CpuRd_, BoardSim::L0);
      wait = fetch ? 3 : 4;
    } else if (z80Event_ == 2) {
      board.drive(z80Mreq_, BoardSim::L1);
      board.drive(z80CpuRd_, BoardSim::L1);
      if (fetch) {
        setZ80Address_(z80Refresh_);
        z80Refresh_ = (uint16_t)((z80Refresh_ + 1) & 0x7F);
      }
    } else if (z80Event_ == 3) {
      board.drive(z80Mreq_, BoardSim::L0);
      wait = 2;
    } else {
      board.drive(z80Mreq_, BoardSim::L1);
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

  // A line of text in the Model I's video RAM, as its ROM would have left
  // it there: written through the connector by a second pair of hands, the
  // Z80 this model does not have, which then lets go of every line. Only
  // before the firmware has run, while the Mega's pins are still inputs.
  bool printOnScreen(uint8_t line, const std::string& text) {
    if (!hasModelI(target) || line >= 16 || text.size() > 64) {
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
  // in the repository. Rev G and the Japanese board only, as for loadRom().
  bool setRomSums(uint16_t a, uint16_t b, uint16_t c) {
    if (!BoardSim::romSocketsOf(revision).twoSelects) {
      return false;
    }
    return sumTo(romA_, a) && sumTo(romA_ + 0x1000, b) && sumTo(romB_, c);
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

  // A ROM image of 12K (Level II) over the made-up contents. Rev G and the
  // Japanese board only: the older boards hold 8K in their two sockets.
  bool loadRom(const char* path) {
    if (!BoardSim::romSocketsOf(revision).twoSelects) {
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
    memcpy(romA_, image, sizeof(romA_));
    memcpy(romB_, image + sizeof(romA_), sizeof(romB_));
    return true;
  }

  Target target;
  BoardSim::Revision revision;
  BoardSim::Board board;
  uint8_t cable;           // the board the harness's cable is on
  const char* connector;   // and its connector
  uint8_t keyboard;        // the Model I's keyboard, or NO_BOARD
  uint8_t ei;              // the Expansion Interface, or NO_BOARD
  CassetteCable cassette;  // fitted by a step, or not
  Rs232Card rs232;         // the same

 private:
  void setZ80Address_(uint16_t address) {
    for (uint8_t i = 0; i < 16; i++) {
      board.drive(z80Address_[i], (address >> i) & 1 ? BoardSim::L1 : BoardSim::L0);
    }
  }

  int eiClock_;                     // see eiClock()
  uint32_t eiCrystalHz_ = 4000000;  // see eiCrystalHz()
  int z80Ras_ = -1;                 // the drivers of startZ80Behind(), or -1
  int z80Rd_ = -1;
  uint16_t z80Test_ = 0;     // and the TEST* they let go for, or 0
  bool z80OnBoard_ = false;  // startZ80OnBoard() has run
  uint16_t z80Address_[16];  // its drivers
  uint16_t z80Mreq_ = 0;
  uint16_t z80CpuRd_ = 0;
  uint16_t z80BoardTest_ = 0;  // the board's TEST*
  uint8_t z80Row_ = 0;         // the row of the keyboard it reads next
  uint8_t z80Cycle_ = 0;       // its machine cycle in the loop
  uint8_t z80Event_ = 0;       // and the event in that cycle
  uint16_t z80Refresh_ = 0;    // its refresh address
  uint8_t romA_[0x2000];
  uint8_t romB_[0x1000];
};

}  // namespace SimBench

#endif  // SIM_RIG_H
