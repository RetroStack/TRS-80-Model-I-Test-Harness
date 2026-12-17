#ifndef BOARDSIM_BOARD_DEF_H
#define BOARDSIM_BOARD_DEF_H

// What a board is to the simulator in BoardSim.h: its nets, its parts, and
// every simulated part broken into elements, with the net each pin is on.
// scripts/boardsim/gen_board.py writes these tables from a KiCad netlist;
// scripts/boardsim/parts.py says which elements a part type consists of.
//
// No Arduino dependency. C++11.

#include <stddef.h>
#include <stdint.h>

namespace BoardSim {

// The level of a net, or what a pin puts on it.
enum Level : uint8_t {
  L0 = 0,  // low
  L1 = 1,  // high
  LZ = 2,  // not driven
};

// A pin's last level as a chip of CounterChips.h or FloppyChips.h keeps it,
// "not seen yet": the first step of the chip finds no edge, whatever the
// level.
const uint8_t LEVEL_UNKNOWN = 2;

// What gen_board.py knows about a net before anything is simulated.
const uint8_t NET_PLAIN = 0;
const uint8_t NET_LOW = 1;        // a ground rail
const uint8_t NET_HIGH = 2;       // a +5 V rail
const uint8_t NET_PULL_UP = 4;    // a resistor to +5 V
const uint8_t NET_PULL_DOWN = 8;  // a resistor to ground

// Element flags (scripts/boardsim/parts.py has the same values).
const uint8_t OPEN_COLLECTOR = 1;  // the output pulls low or lets go
const uint8_t ENABLE1_HIGH = 2;    // DEC4, TRI: the (first) enable is active high

// What an element is. The comment gives the order of its pins; its outputs
// are always last.
enum class Kind : uint8_t {
  AND,  // inputs..., y
  NAND,
  OR,
  NOR,
  INV,
  // a, enable (low, or high with ENABLE1_HIGH), y; or, with four pins, a,
  // enable, enable 2 (low), y: driving only while both enable it
  TRI,
  TRI_INV,  // the same, inverting
  MUX2,     // select, strobe (low), a, b, y: a when select is low
  DEC4,     // select a, select b, enable 1, enable 2 (low), y0..y3 (low when chosen)
  DFF,      // d, clock (rising), preset (low), clear (low), q, qn
  RAM1,     // a0..a9, data in, enable (low), read/write (low writes), data out
  DRAM,     // a0..a6, data in, write (low), ras (low), cas (low), data out
  ROM,      // a0.., selects, d0..d7; param: address pins | selects << 4
  // An oscillator. No input: Board::tick() turns its output over.
  CLOCK,  // y
  // A delay line: each tap follows the input, one after the other, and each
  // only when everything the one before it moved has come to rest.
  DELAY_LINE,   // in, tap 1.. ; param: the number of taps
  DIV_2_5,      // 7490: cp0, cp1, r0a, r0b, r9a, r9b, q0, q1, q2, q3
  BCD_COUNTER,  // half a 4518: clock, enable, reset, q1, q2, q3, q4
  // we, cs, re (all low), a0, a1, master reset (low), ready, d0..d7
  // (inverted, both ways), interrupt request (open drain, high when asking)
  FD1771,
  // Half a 74LS123: a, b, clear (low), q, qn. Its period, from the timing
  // resistor and capacitor, is param * 10^flags nanoseconds.
  MONOSTABLE,
  // A 2114: a0..a9, enable (low), write (low), d0..d3 as they are read,
  // then d0..d3 as they are driven - the same four pins, which go both ways
  RAM4,
};

struct NetDef {
  const char* name;
  uint8_t flags;
};

struct PartDef {
  const char* ref;
  const char* value;
  const char* sheet;
  bool simulated;  // has at least one element, link or pull in the model
};

struct PinDef {
  uint16_t net;    // 0: the element has no such pin
  uint8_t number;  // the package's pin number
};

struct ElementDef {
  Kind kind;
  uint8_t flags;
  uint8_t param;
  uint16_t part;
  uint16_t firstPin;
  uint8_t pinCount;
};

// Two nets that are one while the link is closed: a strap pair, a switch, or
// a series resistor.
struct LinkDef {
  uint16_t a;
  uint16_t b;
  uint16_t part;
  uint8_t pair;  // which pair of a strapping block (its lower pin), else 0
  bool closed;
};

// A resistor from a net to a rail, and which part it is: its pin on the net.
// The net carries NET_PULL_UP or NET_PULL_DOWN as well.
struct PullDef {
  uint16_t net;
  uint16_t part;
  uint8_t pin;
  bool up;  // to +5 V; otherwise to ground
};

struct ConnectorDef {
  const char* ref;
  const uint16_t* nets;  // indexed by pin number; [0] is unused
  uint8_t pinCount;
};

struct BoardDef {
  const NetDef* nets;
  size_t netCount;
  const PartDef* parts;
  size_t partCount;
  const PinDef* pins;  // as many as the parts' pin counts add up to
  const ElementDef* elements;
  size_t elementCount;
  const LinkDef* links;
  size_t linkCount;
  const ConnectorDef* connectors;
  size_t connectorCount;
  const PullDef* pulls;  // none in a board written by hand: its flags pull
  size_t pullCount;
};

// A fault on one pin of a part.
enum class PinFault : uint8_t {
  NONE,
  STUCK_LOW,  // an output that drives low whatever it should; an input that sees low
  STUCK_HIGH,
  OPEN,  // an output that never drives; an input that sees nothing (HIGH)
};

}  // namespace BoardSim

#endif  // BOARDSIM_BOARD_DEF_H
