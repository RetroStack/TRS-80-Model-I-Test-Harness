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
// Where a card answers, what its E8 and EA say, bit by bit (decode()). And
// the port scan (Exp Interface > Port Scan): every port read so, and the
// ones where something drives a line listed (scan()).
//
// `io`: in(port), pull(value) - as in Probes.h.
//
// No Arduino dependency: test/test_rs232_check runs it on a fake card.

#include <stdint.h>
#include <string.h>

#include "./FlashData.h"
#include "./TextBuilder.h"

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

// ---------------------------------------------------------------------------
// What a card's E8 and EA say
// ---------------------------------------------------------------------------

// The bits of E8, from the line receivers, and of EA, the UART's status (the
// emulator's serial.rs; TRS80_M1_Info, rs232.md). EA's are the published
// Model I programming model, which every driver was written against: the
// drawing gives the HD6402's pins - parity error 13, framing error 14,
// overrun 15, data received 19, transmit buffer empty 22 - but not the data
// line each reaches.
const uint8_t CTS = 0x80;
const uint8_t DSR = 0x40;
const uint8_t CD = 0x20;
const uint8_t RI = 0x10;
const uint8_t RXD = 0x01;
const uint8_t DATA_RECEIVED = 0x80;
const uint8_t TX_EMPTY = 0x40;
const uint8_t OVERRUN = 0x20;
const uint8_t FRAMING_ERROR = 0x10;
const uint8_t PARITY_ERROR = 0x08;

// "E8 CTS=1 DSR=0 CD=0 RI=0 RXD=1, EA DR=0 TBE=1 OE=0 FE=0 PE=0": what a
// card's E8 and EA read, a bit by its name, into DECODE_SIZE characters with
// the end - DECODE_TEXT with each "?" the bit of DECODE_BITS in its place.
// Only where a card answers (verdictOf()): elsewhere a line nothing drives
// reads 1, and would name a signal that is not there. Not inlined: EI
// Check's run has a frame of its own.
const char DECODE_TEXT[] PROGMEM = "E8 CTS=? DSR=? CD=? RI=? RXD=?, EA DR=? TBE=? OE=? FE=? PE=?";
const uint8_t DECODE_SIZE = sizeof(DECODE_TEXT);
const uint8_t EA_FIRST = 5;  // the first of EA's bits
const uint8_t DECODE_BITS[] PROGMEM = {
    CTS, DSR, CD, RI, RXD, DATA_RECEIVED, TX_EMPTY, OVERRUN, FRAMING_ERROR, PARITY_ERROR};
__attribute__((noinline)) inline void decode(const Result& result, char* out) {
  strcpy_P(out, DECODE_TEXT);
  uint8_t bit = 0;
  for (; *out != '\0'; out++) {
    if (*out == '?') {
      const uint8_t value = result.ports[bit < EA_FIRST ? MODEM : STATUS].value;
      *out = (value & pgm_read_byte(&DECODE_BITS[bit])) != 0 ? '1' : '0';
      bit++;
    }
  }
}

// ---------------------------------------------------------------------------
// The port scan
// ---------------------------------------------------------------------------

// Every port, 00 to FF, read as readPort() reads one - two IN cycles, the
// lines pulled low and then high - and the ports where something drives a
// line kept, in their order: on a Model I alone FF (the cassette input and
// the display's width, D7 and D6), with an interface and its RS-232 card
// E8, EA and EB too. Read only: of the ports of the Model I, the interface
// and the card only EB changes anything as it is read - the card's received
// byte is taken, which nobody is waiting for (rs232.md; the emulator's
// serial.rs). Shown, not judged: how soon after IN* a board drives a port
// is not measured (docs/constraints.md, section 16).
const uint8_t SCAN_LINE = 7;   // the ports a line of the log names
const uint8_t SCAN_KEPT = 14;  // the first driven ports kept: two lines of them

struct Hit {
  uint8_t port;
  Port read;
};

struct Scan {
  uint16_t driven;  // how many ports drive a line: 0 to 256
  Hit hits[SCAN_KEPT];
};

template <typename Io>
void scan(Io& io, Scan& result) {
  result.driven = 0;
  uint8_t port = 0;
  do {
    const Port read = readPort(io, port);
    if (read.driven != 0) {
      if (result.driven < SCAN_KEPT) {
        result.hits[result.driven].port = port;
        result.hits[result.driven].read = read;
      }
      result.driven++;
    }
  } while (++port != 0);
}

// The kept ports of the `line`th SCAN_LINE - each "E8=AF/F1", the port, its
// value and its driven lines - or "none" where no port drives a line; the
// count of them all goes beside it (Scan::driven). SCAN_TEXT_SIZE characters
// with the end. Not inlined: the log and the screen write it.
const uint8_t SCAN_TEXT_SIZE = SCAN_LINE * 9;
const char NO_PORT[] PROGMEM = "none";
__attribute__((noinline)) inline void formatScan(const Scan& scan, uint8_t line, char* out) {
  strcpy_P(out, NO_PORT);
  const uint8_t kept = scan.driven < SCAN_KEPT ? (uint8_t)scan.driven : SCAN_KEPT;
  const uint8_t first = (uint8_t)(line * SCAN_LINE);
  for (uint8_t i = first; i < kept && i < first + SCAN_LINE; i++) {
    const Hit& hit = scan.hits[i];
    if (i != first) {
      *out++ = ' ';
    }
    out = putHex(out, hit.port, 2);
    *out++ = '=';
    out = putHex(out, hit.read.value, 2);
    *out++ = '/';
    out = putHex(out, hit.read.driven, 2);
    *out = '\0';
  }
}

// How many lines formatScan() fills: two for more than SCAN_LINE driven
// ports, one otherwise.
inline uint8_t scanLines(const Scan& scan) {
  return scan.driven > SCAN_LINE ? 2 : 1;
}

}  // namespace Rs232Check

#endif  // RS232_CHECK_H
