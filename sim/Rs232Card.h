#ifndef SIM_RS232_CARD_H
#define SIM_RS232_CARD_H

// The RS-232 card in the Expansion Interface's internal connector J10, as
// far as IN cycles see it: the board models have no card (TRS80_M1_Info,
// docs/rs232.md; the emulator's serial.rs). The interface decodes E8-EF and
// hands the card its select on J10 pin 3; the card answers where A2 is low
// as well, and IN* is low:
//
//   E8  the modem status on D7-D4 and D0 - CTS, DSR, CD, RI, the received
//       data line - from the line receivers; D3-D1 are not driven
//   E9  nothing (the rebuild has no read strobe there)
//   EA  the UART's status on D7-D3: data received, transmit buffer empty,
//       overrun, framing and parity error (the published programming
//       model); D2-D0 are not driven
//   EB  the received byte, all eight lines
//
// What it says is a card at rest with a cable on it: CTS and CD on, DSR and
// RI off, the line idle at mark (RXD 1), nothing received, the transmitter
// empty, no error, and a received byte of 55 - each bit of the decode told
// apart from its neighbours. Behavioural: an IN cycle's data, no timing, no
// OUT side, and a read of EB takes nothing. No simavr here: the bench calls
// update() after each pin the Mega changes (Bench.h), test/test_sim_rig
// does it itself.

#include <stdint.h>

#include "boardsim/BoardSim.h"

namespace SimBench {

// What each of E8-EB drives, and the value on those lines.
const uint8_t RS232_CARD_DRIVEN[4] = {0xF1, 0x00, 0xF8, 0xFF};
const uint8_t RS232_CARD_VALUE[4] = {0xA1, 0x00, 0x40, 0x55};
// No port answered: the lines let go.
const uint8_t RS232_CARD_SILENT = 0xFF;

class Rs232Card {
 public:
  // The card in the interface `ei`'s J10; fitted once.
  void fit(BoardSim::Board& board, uint8_t ei) {
    if (fitted_) {
      return;
    }
    select_ = board.connectorNet(ei, "J10", 3);  // ~{E8}
    in_ = board.connectorNet(ei, "J10", 16);
    a0_ = board.connectorNet(ei, "J10", 10);
    a1_ = board.connectorNet(ei, "J10", 9);
    a2_ = board.connectorNet(ei, "J10", 17);
    // D0-D7 on J10's pins.
    static const uint8_t DATA_PINS[8] = {11, 14, 13, 12, 7, 8, 4, 5};
    for (uint8_t bit = 0; bit < 8; bit++) {
      data_[bit] = board.addDriver(board.connectorNet(ei, "J10", DATA_PINS[bit]));
    }
    fitted_ = true;
  }

  bool fitted() const {
    return fitted_;
  }

  // Drives what the card answers now, or lets the lines go: after each
  // change of a pin, so only where the answer changes.
  void update(BoardSim::Board& board) {
    if (!fitted_) {
      return;
    }
    const bool asked = low(board, select_) && low(board, in_) && low(board, a2_);
    const uint8_t port = (uint8_t)((low(board, a1_) ? 0 : 2) | (low(board, a0_) ? 0 : 1));
    const uint8_t answer = asked ? port : RS232_CARD_SILENT;
    if (answer == answer_) {
      return;
    }
    answer_ = answer;
    const uint8_t driven = asked ? RS232_CARD_DRIVEN[port] : 0;
    board.hold();
    for (uint8_t bit = 0; bit < 8; bit++) {
      const BoardSim::Level level =
          (RS232_CARD_VALUE[port] >> bit) & 1 ? BoardSim::L1 : BoardSim::L0;
      board.drive(data_[bit], (driven >> bit) & 1 ? level : BoardSim::LZ);
    }
    board.release();
  }

 private:
  static bool low(const BoardSim::Board& board, uint16_t net) {
    return board.level(net) == BoardSim::L0;
  }

  bool fitted_ = false;
  uint8_t answer_ = RS232_CARD_SILENT;  // the port answered now: E8-EB as 0-3
  uint16_t select_ = 0;
  uint16_t in_ = 0;
  uint16_t a0_ = 0;
  uint16_t a1_ = 0;
  uint16_t a2_ = 0;
  uint16_t data_[8] = {};
};

}  // namespace SimBench

#endif  // SIM_RS232_CARD_H
