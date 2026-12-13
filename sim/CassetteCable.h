#ifndef SIM_CASSETTE_CABLE_H
#define SIM_CASSETTE_CABLE_H

// The cassette cable: the Model I's own cassette socket (J3) joined to the
// shield, with the parts of the cassette circuit the board models do not
// simulate - the motor relay K1, the output's resistor ladder and the
// input's amplifier Z4 (TRS80_M1_Info, docs/cassette.md, and the netlists).
// What the models do have stays theirs: the latch of port FF (Z59), the
// relay's driver (Z41A) and the input's flip-flop (Z24C and Z24D), so that a
// fault on one of those reaches the cassette tests as it would on a machine.
//
//   relay   while Z41A pulls the coil LOW - port FF bit 2 set - the contacts
//           join CR1 and CR2 (Mega pins 43 and 42), the REM pins of the
//           socket; let go, both float
//   output  Z59's Q0 and /Q1 - port FF bits 0 and 1 - put 0.46 V on the
//           socket for 00, 0.85 V for 01 and 0 V for 10 and 11, read by A15
//   input   a rising edge on A14 pulses the amplifier's output LOW, which
//           sets the flip-flop that port FF returns in bit 7; a write to the
//           port clears it, in the board model
//
// And a fault on each path, "cassette fault relay | ladder | input":
//
//   relay   the contacts never close: its coil or a contact open
//   ladder  bit 0's resistor of the ladder (R54) open: 01 gives the 0.46 V
//           of 00
//   input   the amplifier's output stuck LOW: the flip-flop is always set
//
// Behavioural: the voltages are the reference's, not a claim about the
// analog circuit. Which edge sets the flip-flop, what pulses the amplifier
// answers to, and how long the relay and the capacitor across its contacts
// take, only a machine can say. No simavr here.

#include <stdint.h>

#include "boardsim/BoardSim.h"

namespace SimBench {

class CassetteCable {
 public:
  enum class Fault : uint8_t { RELAY, LADDER, INPUT };

  // The cable on the main board `mainBoard`; fitted once. False where the
  // board has no such circuit.
  bool fit(BoardSim::Board& board, uint8_t mainBoard) {
    if (fitted_) {
      return true;
    }
    coil_ = board.net("Net-(CR3-A)", mainBoard);  // Z41A's output
    q0_ = board.net("Net-(Z59-Q0)", mainBoard);
    notQ1_ = board.net("Net-(Z59-~{Q1})", mainBoard);
    const uint16_t amplifier = board.net("Net-(Z24-Pad9)", mainBoard);  // Z4's pin 10
    if (coil_ == 0 || q0_ == 0 || notQ1_ == 0 || amplifier == 0) {
      return false;
    }
    amplifier_ = board.addDriver(amplifier);
    board.drive(amplifier_, BoardSim::L1);
    fitted_ = true;
    return true;
  }

  bool fitted() const {
    return fitted_;
  }

  void fault(BoardSim::Board& board, Fault path) {
    if (path == Fault::RELAY) {
      relayOpen_ = true;
    } else if (path == Fault::LADDER) {
      ladderOpen_ = true;
    } else {
      inputStuck_ = true;
      board.drive(amplifier_, BoardSim::L0);
    }
  }

  // Whether the relay joins CR1 and CR2.
  bool relayClosed(const BoardSim::Board& board) const {
    return !relayOpen_ && board.level(coil_) == BoardSim::L0;
  }

  // What the socket's output has on it, in millivolts.
  uint32_t outputMv(const BoardSim::Board& board) const {
    if (board.level(notQ1_) == BoardSim::L0) {
      return 0;
    }
    return board.level(q0_) == BoardSim::L1 && !ladderOpen_ ? 850 : 460;
  }

  // The level A14 drives on the socket's input now.
  void input(BoardSim::Board& board, bool high) {
    if (high && !inputHigh_ && !inputStuck_) {
      board.drive(amplifier_, BoardSim::L0);
      board.drive(amplifier_, BoardSim::L1);
    }
    inputHigh_ = high;
  }

  // What CR1 and CR2 read, CR1 first, by whether each pin is an output and
  // what its latch holds - for an input, its pull-up. A pin alone reads its
  // own output, its pull-up, or what an undriven line reads. Joined, both
  // read what drives the pair: an output, LOW if one of two is (a short,
  // docs/constraints.md section 12), or else a pull-up of either.
  static void remoteLevels(bool joined, const bool output[2], const bool latch[2],
                           bool floatingHigh, bool level[2]) {
    for (int i = 0; i < 2; i++) {
      level[i] = output[i] ? latch[i] : latch[i] || floatingHigh;
    }
    if (!joined) {
      return;
    }
    const bool driven = output[0] || output[1];
    const bool high = driven ? (!output[0] || latch[0]) && (!output[1] || latch[1])
                             : latch[0] || latch[1] || floatingHigh;
    level[0] = high;
    level[1] = high;
  }

 private:
  bool fitted_ = false;
  uint16_t coil_ = 0;  // the relay's coil, pulled LOW to close it
  uint16_t q0_ = 0;    // the ladder's two inputs
  uint16_t notQ1_ = 0;
  uint16_t amplifier_ = 0;  // the driver standing in for the amplifier's output
  bool inputHigh_ = false;
  bool relayOpen_ = false;
  bool ladderOpen_ = false;
  bool inputStuck_ = false;
};

}  // namespace SimBench

#endif  // SIM_CASSETTE_CABLE_H
