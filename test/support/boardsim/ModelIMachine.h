#ifndef BOARDSIM_MODEL_I_MACHINE_H
#define BOARDSIM_MODEL_I_MACHINE_H

// The machines of the host tests, each board generated from its netlist and
// joined to the others by their connectors, with the harness on the expansion
// connector as the firmware leaves it after setup():
//
//   ModelIMachine  a main board and its keyboard, ROMs in both sockets, and
//                  an Expansion Interface on its connector if asked for
//                  (RevGMachine, RevGWithEiMachine and RevDMachine are the
//                  three of them the fault dictionaries are computed for;
//                  a Rev E is a Rev D to the model). The Japanese
//                  board has the ALPS keyboard on the Tandy-to-TEC adapter:
//                  the reference has no netlist of its own keyboard.
//   EiMachine      an Expansion Interface with nothing else
//
// The ROMs' contents are not Radio Shack's. Every byte says where it is, so
// that a read from a wrong address shows, and the two chips differ.
//
// Time passes only when run() or idle() is called. run() turns the
// Expansion Interface's 4 MHz oscillator, which is all its timer knows of
// time, and moves the board's clock as far, for the one-shot that times the
// drive motors; idle() moves the clock alone - seconds of it cost nothing,
// and nothing that needs the oscillator is watched meanwhile.

#include <stdint.h>

#include "SimBus.h"
#include "boards/BoardAlps.h"
#include "boards/BoardEi.h"
#include "boards/BoardJap20.h"
#include "boards/BoardKbAdapter.h"
#include "boards/BoardRevA.h"
#include "boards/BoardRevD.h"
#include "boards/BoardRevE.h"
#include "boards/BoardRevG.h"

namespace BoardSim {

// The main boards there is a model of. JAP20 is the Japanese board, TEC 20
// and 50: the reference finds their two netlists electrically identical.
enum class Revision : uint8_t { A, D, E, G, JAP20 };

inline const BoardDef& mainBoardOf(Revision revision) {
  switch (revision) {
    case Revision::A:
      return BoardRevA::DEF;
    case Revision::D:
      return BoardRevD::DEF;
    case Revision::E:
      return BoardRevE::DEF;
    case Revision::JAP20:
      return BoardJap20::DEF;
    default:
      return BoardRevG::DEF;
  }
}

// The two ROM sockets of a main board, and whether each has a select of its
// own: an 8K ROM at 0000 and a 4K ROM at 2000 on a Rev G and on the Japanese
// board; before Rev G two 4K ROMs on one select, the first where A12 is low
// and the second where it is high - so the first answers at 0000 and again
// at 2000.
struct RomSockets {
  const char* first;
  const char* second;
  bool twoSelects;
};

inline RomSockets romSocketsOf(Revision revision) {
  if (revision == Revision::JAP20) {
    return {"Z42", "Z43", true};
  }
  return {"Z33", "Z34", revision == Revision::G};
}

// The keyboard on its main board, before powerUp(): on a US board the ALPS
// keyboard's connector on the board's own (J100), pin for pin; on the
// Japanese board through the keyboard adapter, whose TEC side is on CN1.
inline void joinKeyboard(Board& board, Revision revision, uint8_t main, uint8_t keyboard) {
  if (revision == Revision::JAP20) {
    const uint8_t adapter = board.add(BoardKbAdapter::DEF);
    board.join(main, "CN1", adapter, "J2");
    board.join(adapter, "J1", keyboard, "J1");
  } else {
    board.join(main, "J100", keyboard, "J1");
  }
}

// The Expansion Interface's oscillator turns over eight times in a
// microsecond: 4 MHz, two half periods each.
const uint32_t EI_TICKS_PER_MICROSECOND = 8;

// The loopback plug on the interface's printer port (J4): each of the four
// low data lines to a status line - DATA1 to BUSY, DATA2 to OUT OF PAPER,
// DATA3 to UNIT SELECT, DATA4 to FAULT.
const uint8_t PRINTER_PLUG[4][2] = {{3, 21}, {5, 23}, {7, 25}, {9, 28}};

inline void fitPrinterPlug(Board& board, uint8_t ei) {
  for (uint8_t i = 0; i < 4; i++) {
    board.wire(board.connectorNet(ei, "J4", PRINTER_PLUG[i][0]),
               board.connectorNet(ei, "J4", PRINTER_PLUG[i][1]));
  }
}

// What the machine's ROMs hold at an address, 0000 to 2FFF: bytes without
// any order in them, as a program has. With contents that follow a rule, a
// sum over them can come out the same when an address line is stuck, which
// the sum over a real ROM does not.
inline uint8_t romByteAt(uint16_t address) {
  uint32_t x = (uint32_t)address * 2654435761UL + 0x9E3779B9UL;
  x ^= x >> 15;
  x *= 0x2C1B3C6DUL;
  x ^= x >> 12;
  x *= 0x297A2D39UL;
  x ^= x >> 15;
  return (uint8_t)x;
}

// What the two kinds of machine below share: the boards, and the Expansion
// Interface's oscillator and printer port where there is an interface.
struct MachineBase {
  // Time passes, if there is an Expansion Interface to know of it.
  void run(uint32_t microseconds) {
    if (eiClock >= 0) {
      board.run(eiClock, microseconds * EI_TICKS_PER_MICROSECOND);
      board.elapse((uint64_t)microseconds * 1000);
    }
  }

  // Time passes with the oscillator standing still.
  void idle(uint32_t microseconds) {
    board.elapse((uint64_t)microseconds * 1000);
  }

  Board board;
  int eiClock = -1;  // the interface's oscillator; -1 without an interface
  bool printerPlug = false;

 protected:
  // The loopback plug on the printer port of the interface's board, once.
  void fitPrinterPlugOn(uint8_t ei) {
    if (!printerPlug) {
      BoardSim::fitPrinterPlug(board, ei);
      printerPlug = true;
    }
  }
};

struct ModelIMachine : MachineBase {
  // takeBus: whether the harness holds the bus when the constructor is done,
  // as it does inside every test of the firmware.
  explicit ModelIMachine(Revision boardRevision = Revision::G, bool takeBus = true,
                         bool withExpansionInterface = false)
      : revision(boardRevision),
        main(board.add(mainBoardOf(boardRevision))),
        keyboard(board.add(BoardAlps::DEF)),
        ei(withExpansionInterface ? board.add(BoardEi::DEF) : main),
        bus(board, main, "J4") {
    const RomSockets sockets = romSocketsOf(revision);
    const bool twoSelects = sockets.twoSelects;
    for (uint16_t i = 0; i < sizeof(romA); i++) {
      romA[i] = romByteAt(i);
    }
    for (uint16_t i = 0; i < sizeof(romB); i++) {
      romB[i] = romByteAt((uint16_t)((twoSelects ? 0x2000 : 0x1000) + i));
    }
    joinKeyboard(board, revision, main, keyboard);
    if (withExpansionInterface) {
      board.join(main, "J4", ei, "J2");  // pin for pin, as its cable does
    }
    board.powerUp();
    board.setRom(part(sockets.first), romA, twoSelects ? 0x2000 : 0x1000);
    board.setRom(part(sockets.second), romB, sizeof(romB));
    if (withExpansionInterface) {
      eiClock = board.clockOf(board.part("Z19", ei));
    }
    bus.begin();
    bus.releaseSharedLines();
    // Contentions are counted from here on: the start-up is not the business
    // of a test that uses this machine.
    board.resetContentions();
    if (takeBus) {
      bus.takeBus();
    }
  }

  // The loopback plug on the interface's printer port, once.
  void fitPrinterPlug() {
    if (ei != main) {
      fitPrinterPlugOn(ei);
    }
  }

  // A part of the Expansion Interface by its reference; -1 for a reference
  // it does not have, and for any on a machine without an interface.
  int eiPart(const char* ref) const {
    return ei != main ? board.part(ref, ei) : -1;
  }

  // What a read of ROM returns at an address, 0000 to 2FFF.
  uint8_t romAt(uint16_t address) const {
    if (!romSocketsOf(revision).twoSelects && address >= 0x2000) {
      address = (uint16_t)(address - 0x2000);
    }
    return romByteAt(address);
  }

  // A part of the main board by its reference; -1 for a reference it does
  // not have, which a call of the board that takes a part refuses (a test
  // looks a part up with PartLookup.h's checkedPart(), which names it).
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

  uint8_t drivenBits(uint16_t address) {
    return bus.drivenBits(address);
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
  uint8_t main;
  uint8_t keyboard;
  uint8_t ei;  // the Expansion Interface's board, or `main` when there is none
  SimBus bus;
  uint8_t romA[0x2000];
  uint8_t romB[0x1000];
};

// The board most of the tests are written for.
struct RevGMachine : ModelIMachine {
  explicit RevGMachine(bool takeBus = true) : ModelIMachine(Revision::G, takeBus) {}
};

// The same board with an Expansion Interface on its connector.
struct RevGWithEiMachine : ModelIMachine {
  explicit RevGWithEiMachine(bool takeBus = true) : ModelIMachine(Revision::G, takeBus, true) {}
};

// The Rev D board, which stands for a Rev E as well: the reference's two
// netlists give the same parts, nets and links (BoardRevD.h, BoardRevE.h).
struct RevDMachine : ModelIMachine {
  explicit RevDMachine(bool takeBus = true) : ModelIMachine(Revision::D, takeBus) {}
};

// An Expansion Interface with no Model I on its cable: the harness is the
// only thing on its bus connector.
struct EiMachine : MachineBase {
  explicit EiMachine(bool takeBus = true) : ei(board.add(BoardEi::DEF)), bus(board, ei, "J2") {
    board.powerUp();
    eiClock = board.clockOf(board.part("Z19", ei));
    bus.begin();
    bus.releaseSharedLines();
    board.resetContentions();  // counted from here on, as in ModelIMachine
    // Nothing here pulls INT* up - that resistor is on the main board. The
    // harness reads the line with its own pull-up on.
    bus.writeLine(BusLine::INT, true);
    if (takeBus) {
      bus.takeBus();
    }
  }

  // A part of the interface by its reference, or -1. The interface is all
  // there is, so part() is the interface's here, and eiPart() is the same:
  // the name a ModelIMachine gives the interface's parts.
  int part(const char* ref) const {
    return board.part(ref, ei);
  }
  int eiPart(const char* ref) const {
    return part(ref);
  }

  void fitPrinterPlug() {
    fitPrinterPlugOn(ei);
  }

  // Whether INT* is pulled low right now.
  bool interrupting() const {
    return board.level(bus.netOfLine(BusLine::INT)) == L0;
  }

  uint8_t ei;
  SimBus bus;
};

}  // namespace BoardSim

#endif  // BOARDSIM_MODEL_I_MACHINE_H
