#ifndef BOARDSIM_MODEL_I_MACHINE_H
#define BOARDSIM_MODEL_I_MACHINE_H

// A Model I for the host tests: a main board and its keyboard, each generated
// from its netlist, joined by their connectors, with ROMs in both sockets and
// the harness on the expansion connector.
//
// The ROMs' contents are not Radio Shack's. Every byte says where it is, so
// that a read from a wrong address shows, and the two chips differ.

#include <stdint.h>

#include "SimBus.h"
#include "boards/BoardAlps.h"
#include "boards/BoardRevA.h"
#include "boards/BoardRevD.h"
#include "boards/BoardRevE.h"
#include "boards/BoardRevG.h"

namespace BoardSim {

// The main boards there is a model of.
enum class Revision : uint8_t { A, D, E, G };

inline const BoardDef& mainBoardOf(Revision revision) {
  switch (revision) {
    case Revision::A:
      return BoardRevA::DEF;
    case Revision::D:
      return BoardRevD::DEF;
    case Revision::E:
      return BoardRevE::DEF;
    default:
      return BoardRevG::DEF;
  }
}

// What the machine's ROMs hold at an address, 0000 to 2FFF.
inline uint8_t romByteAt(uint16_t address) {
  return (uint8_t)((address * 7) ^ (address >> 8) ^ 0x5A);
}

struct ModelIMachine {
  // takeBus: whether the harness holds the bus when the constructor is done,
  // as it does inside every test of the firmware.
  explicit ModelIMachine(Revision boardRevision = Revision::G, bool takeBus = true)
      : revision(boardRevision),
        main(board.add(mainBoardOf(boardRevision))),
        keyboard(board.add(BoardAlps::DEF)),
        bus(board, main, "J4") {
    // Rev G: an 8K ROM at 0000 and a 4K ROM at 2000. Before it: two 4K ROMs
    // on one select, the first where A12 is low and the second where it is
    // high - so the first answers at 0000 and again at 2000.
    const bool twoSelects = revision == Revision::G;
    for (uint16_t i = 0; i < sizeof(romA); i++) {
      romA[i] = romByteAt(i);
    }
    for (uint16_t i = 0; i < sizeof(romB); i++) {
      romB[i] = romByteAt((uint16_t)((twoSelects ? 0x2000 : 0x1000) + i));
    }
    board.join(main, "J100", keyboard, "J1");
    board.powerUp();
    board.setRom(board.part("Z33"), romA, twoSelects ? 0x2000 : 0x1000);
    board.setRom(board.part("Z34"), romB, sizeof(romB));
    bus.begin();
    if (takeBus) {
      bus.takeBus();
    }
  }

  // What a read of ROM returns at an address, 0000 to 2FFF.
  uint8_t romAt(uint16_t address) const {
    if (revision != Revision::G && address >= 0x2000) {
      address = (uint16_t)(address - 0x2000);
    }
    return romByteAt(address);
  }

  // A part of the main board by its reference; the test fails to link a
  // fault to nothing if the reference is wrong, so it is checked here.
  int part(const char* ref) const {
    return board.part(ref, main);
  }

  // The keys with this legend (the keypad repeats some of the main keys).
  void press(const char* legend, bool down = true) {
    for (uint8_t nth = 0; nth < 4; nth++) {
      const int key = board.partByValue(legend, keyboard, nth);
      if (key >= 0) {
        board.setLink(key, 0, down);
      }
    }
  }

  // Which data bits something on the board drives at this address: a line
  // that nothing drives follows the Mega's pull-ups, so it reads 0 with the
  // data latch at 0x00 and 1 with it at 0xFF. A driven line does not care.
  uint8_t drivenBits(uint16_t address) {
    bus.writeDataBus(0x00);
    const uint8_t low = bus.readMemory(address);
    bus.writeDataBus(0xFF);
    const uint8_t high = bus.readMemory(address);
    return (uint8_t)~(low ^ high);
  }

  // A read cycle by hand, to leave a strobe out.
  uint8_t rawRead(uint16_t address, bool ras, bool rd) {
    bus.writeAddressBus(address);
    if (ras) {
      bus.writeLine(BusLine::RAS, false);
    }
    if (rd) {
      bus.writeLine(BusLine::RD, false);
    }
    const uint8_t data = bus.readDataBus();
    bus.writeLine(BusLine::RD, true);
    bus.writeLine(BusLine::RAS, true);
    return data;
  }

  // An IN cycle with a full 16-bit address (the library's puts 0 above the
  // port number).
  uint8_t rawIn(uint16_t address) {
    bus.writeAddressBus(address);
    bus.writeLine(BusLine::IN, false);
    const uint8_t data = bus.readDataBus();
    bus.writeLine(BusLine::IN, true);
    return data;
  }

  Revision revision;
  Board board;
  uint8_t main;
  uint8_t keyboard;
  SimBus bus;
  uint8_t romA[0x2000];
  uint8_t romB[0x1000];
};

// The board most of the tests are written for.
struct RevGMachine : ModelIMachine {
  explicit RevGMachine(bool takeBus = true) : ModelIMachine(Revision::G, takeBus) {}
};

}  // namespace BoardSim

#endif  // BOARDSIM_MODEL_I_MACHINE_H
