#ifndef RS232_CHECK_H
#define RS232_CHECK_H

// The RS-232 card in the Expansion Interface, as far as reads can tell:
// whether a card answers at E8-EB, and whether it answers as one should.
// Shown on EI Check, not judged: no fault of the card is in the board
// models, and nothing here goes to the parts ledger.
//
// The card plugs into the interface's J10. The interface decodes E8-EF and
// hands the card one select; the card answers only where A2 is low, at
// E8-EB (TRS80_M1_Info, rs232.md, for the modern rebuild of the 26-1145):
//
//   E8  modem status: D7, D6, D5 and D4 (CTS, DSR, CD, RI) and D0 (RXD)
//       driven; D3-D1 are not
//   E9  nothing on the rebuild; the original card is said to read sense
//       switches here - shown, never asked about
//   EA  the UART's status, driven - and not 00: an idle UART says its
//       transmitter is empty
//   EB  the received byte, all eight lines driven
//   EC-EF  nothing answers
//
// Only IN cycles, through the io's in(): nothing is written to the card,
// and a read of EB takes a received byte, which nobody is waiting for.
// The port read's timing is the library's, not measured against a card
// (docs/constraints.md, section 16).
//
// `io`: in(port), pull(value) - as in Probes.h.
//
// No Arduino dependency: test/test_rs232_check runs it on a fake card.

#include <stdint.h>

namespace Rs232Check {

const uint8_t FIRST_PORT = 0xE8;
const uint8_t PORTS = 8;     // E8-EF: what the interface decodes
const uint8_t MODEM = 0;     // E8, by its place from FIRST_PORT
const uint8_t SWITCHES = 1;  // read by nothing: E9's place, for the reader
const uint8_t STATUS = 2;
const uint8_t DATA = 3;
const uint8_t MODEM_LINES = 0xF1;  // D7-D4 and D0

// EiChecks::Status's layout, for a port: read with in(), not read().
struct Port {
  uint8_t value;   // read with the pull-ups on: an undriven line reads 1
  uint8_t driven;  // the lines something drives
};

struct Result {
  Port ports[PORTS];
};

enum class Verdict : uint8_t {
  NO_CARD,  // nothing drives any line at E8-EF
  ANSWERS,  // as a card should
  ODDLY     // something answers, not as a card should
};

// A port's value and the lines driven on it: read once with the lines
// pulled low and once pulled high.
template <typename Io>
Port readPort(Io& io, uint8_t port) {
  io.pull(0x00);
  const uint8_t low = io.in(port);
  io.pull(0xFF);
  const uint8_t high = io.in(port);
  Port result = {high, (uint8_t)~(low ^ high)};
  return result;
}

template <typename Io>
void read(Io& io, Result& result) {
  for (uint8_t i = 0; i < PORTS; i++) {
    result.ports[i] = readPort(io, (uint8_t)(FIRST_PORT + i));
  }
}

inline Verdict verdictOf(const Result& result) {
  bool any = false;
  for (uint8_t i = 0; i < PORTS; i++) {
    any = any || result.ports[i].driven != 0;
  }
  if (!any) {
    return Verdict::NO_CARD;
  }
  bool right = result.ports[MODEM].driven == MODEM_LINES && result.ports[STATUS].driven != 0 &&
               (result.ports[STATUS].value & result.ports[STATUS].driven) != 0 &&
               result.ports[DATA].driven == 0xFF;
  for (uint8_t i = DATA + 1; i < PORTS; i++) {
    right = right && result.ports[i].driven == 0;
  }
  return right ? Verdict::ANSWERS : Verdict::ODDLY;
}

}  // namespace Rs232Check

#endif  // RS232_CHECK_H
