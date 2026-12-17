#ifndef BOARDSIM_BOARD_SIM_H
#define BOARDSIM_BOARD_SIM_H

// A logic-level model of one or more boards, built from the tables that
// scripts/boardsim/gen_board.py writes from KiCad netlists.
//
// What it is. Every net of the board with whatever drives it, and every
// simulated part broken into elements: one gate, one buffer channel, one
// flip-flop, one memory chip. Setting a level from outside (a connector pin)
// lets the change run through the elements until nothing changes any more.
// There is no time in it: an element answers at once, and what is seen after
// a change is the state the real board would reach. Three things stand in
// for time where a circuit needs it: an oscillator turns over when it is
// told to (tick()), the taps of a delay line follow each other in order, and
// a one-shot's pulse ends when the board's clock, which moves only when it
// is told to (elapse()), passes its end.
//
// What it is for. The firmware's logic is run against it on the PC, with and
// without faults, and the simulated bench connects the firmware image's pins
// to it. A fault is put on a pin, a net or a part - never on "what the test
// would see" - so what a test makes of a fault is found out, not assumed.
//
// What it does not know. Voltages, currents, delays and anything analogue. A
// net that nothing drives is "floating"; an input on it sees HIGH, as a TTL
// input does. Two outputs at opposite levels are counted as a contention and
// the net reads LOW.
//
// No Arduino dependency. C++11.

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vector>

#include "BoardDef.h"
#include "CounterChips.h"
#include "FloppyChips.h"
#include "MemoryChips.h"

namespace BoardSim {

class Board {
 public:
  Board()
      : powered_(false),
        held_(0),
        contendedNet_(0),
        unstable_(false),
        unstableAt_(NO_PART),
        contentions_(0),
        evaluations_(0),
        now_(0) {
    netName_.push_back("");
    netFlags_.push_back(NET_PLAIN);
  }

  // ---------------------------------------------------------------------
  // Putting the model together. All of it before powerUp().
  // ---------------------------------------------------------------------

  // Adds a board and returns its number, for the lookups below.
  uint8_t add(const BoardDef& def) {
    const uint8_t board = (uint8_t)defs_.size();
    defs_.push_back(&def);
    netBase_.push_back((uint16_t)(netName_.size() - 1));
    partBase_.push_back((uint16_t)partDef_.size());
    for (size_t i = 1; i < def.netCount; i++) {
      netName_.push_back(def.nets[i].name);
      netFlags_.push_back(def.nets[i].flags);
    }
    for (size_t i = 0; i < def.partCount; i++) {
      partDef_.push_back(&def.parts[i]);
      partRemoved_.push_back(0);
    }
    for (size_t i = 0; i < def.elementCount; i++) {
      const ElementDef& source = def.elements[i];
      Element element;
      element.kind = source.kind;
      element.flags = source.flags;
      element.param = source.param;
      element.part = (uint16_t)(partBase_[board] + source.part);
      element.firstSlot = (uint32_t)slots_.size();
      element.pinCount = source.pinCount;
      element.state = newState_(source.kind, source.flags, source.param);
      if (source.kind == Kind::CLOCK) {
        clocks_.push_back((uint32_t)elements_.size());
      }
      if (source.kind == Kind::MONOSTABLE) {
        oneShots_.push_back((uint32_t)elements_.size());
      }
      for (uint8_t p = 0; p < source.pinCount; p++) {
        const PinDef& pin = def.pins[source.firstPin + p];
        Slot slot;
        slot.net = globalNet_(board, pin.net);
        slot.group = 0;
        slot.pin = pin.number;
        slot.drive = LZ;
        slot.fault = PinFault::NONE;
        slots_.push_back(slot);
      }
      elements_.push_back(element);
    }
    ownedPull_.resize(netName_.size(), 0);
    for (size_t i = 0; i < def.pullCount; i++) {
      Pull pull;
      pull.net = globalNet_(board, def.pulls[i].net);
      pull.part = (uint16_t)(partBase_[board] + def.pulls[i].part);
      pull.pin = def.pulls[i].pin;
      pull.up = def.pulls[i].up;
      pull.open = false;
      pulls_.push_back(pull);
      ownedPull_[pull.net] = 1;
    }
    for (size_t i = 0; i < def.linkCount; i++) {
      Link link;
      link.a = globalNet_(board, def.links[i].a);
      link.b = globalNet_(board, def.links[i].b);
      link.part = (uint16_t)(partBase_[board] + def.links[i].part);
      link.pair = def.links[i].pair;
      link.closed = def.links[i].closed;
      links_.push_back(link);
    }
    return board;
  }

  // Joins two connectors pin for pin, as a cable does.
  void join(uint8_t boardA, const char* connectorA, uint8_t boardB, const char* connectorB) {
    const ConnectorDef* a = connector_(boardA, connectorA);
    const ConnectorDef* b = connector_(boardB, connectorB);
    if (a == nullptr || b == nullptr) {
      return;
    }
    const uint8_t pins = a->pinCount < b->pinCount ? a->pinCount : b->pinCount;
    for (uint8_t pin = 1; pin <= pins; pin++) {
      Link link;
      link.a = globalNet_(boardA, a->nets[pin]);
      link.b = globalNet_(boardB, b->nets[pin]);
      link.part = NO_PART;
      link.pair = 0;
      link.closed = true;
      if (link.a != 0 && link.b != 0) {
        links_.push_back(link);
      }
    }
  }

  // Everything is in place: work out the nets and let the board settle.
  void powerUp() {
    powered_ = true;
    rebuild_();
  }

  // ---------------------------------------------------------------------
  // Finding things. 0 (a net) or -1 (a part) when there is no such thing.
  // Every call that takes a part stops the program on that -1, or on any
  // other number that is no part of the board (needPart_()).
  // ---------------------------------------------------------------------

  // A net by its name in the netlist, with or without its sheet path.
  uint16_t net(const char* name, uint8_t board = 0) const {
    const uint16_t first = (uint16_t)(netBase_[board] + 1);
    const uint16_t last = (uint16_t)(netBase_[board] + defs_[board]->netCount - 1);
    for (uint16_t n = first; n <= last; n++) {
      const char* full = netName_[n];
      const char* slash = strrchr(full, '/');
      if (strcmp(full, name) == 0 || (slash != nullptr && strcmp(slash + 1, name) == 0)) {
        return n;
      }
    }
    return 0;
  }

  int part(const char* ref, uint8_t board = 0) const {
    for (size_t i = 0; i < defs_[board]->partCount; i++) {
      if (strcmp(defs_[board]->parts[i].ref, ref) == 0) {
        return (int)(partBase_[board] + i);
      }
    }
    return -1;
  }

  // The n-th part with this value in the schematic: a key by what is
  // printed on it.
  int partByValue(const char* value, uint8_t board = 0, uint8_t nth = 0) const {
    for (size_t i = 0; i < defs_[board]->partCount; i++) {
      if (strcmp(defs_[board]->parts[i].value, value) == 0 && nth-- == 0) {
        return (int)(partBase_[board] + i);
      }
    }
    return -1;
  }

  // The net on a connector's pin.
  uint16_t connectorNet(uint8_t board, const char* connector, uint8_t pin) const {
    const ConnectorDef* found = connector_(board, connector);
    return (found != nullptr && pin >= 1 && pin <= found->pinCount)
               ? globalNet_(board, found->nets[pin])
               : (uint16_t)0;
  }

  // What a net is besides a wire: a rail or a pull (BoardDef.h's NET_ flags).
  uint8_t netFlags(uint16_t net) const {
    return netFlags_[net];
  }

  const PartDef& partDef(int part) const {
    needPart_(part, "partDef");
    return *partDef_[(size_t)part];
  }
  size_t partCount() const {
    return partDef_.size();
  }

  // ---------------------------------------------------------------------
  // What a part consists of, for whoever wants to put a fault on each of
  // its pins in turn.
  // ---------------------------------------------------------------------

  struct PartPin {
    uint8_t number;  // the package's pin
    bool output;     // some element drives it
    uint16_t net;    // the net it is on
  };
  struct PartLink {
    uint8_t pair;
    bool closed;  // as the board is built
  };

  // The board a part is on.
  uint8_t boardOf(int part) const {
    needPart_(part, "boardOf");
    uint8_t board = 0;
    while ((size_t)(board + 1) < partBase_.size() && partBase_[board + 1] <= (uint16_t)part) {
      board++;
    }
    return board;
  }

  // The pins of a part that the model knows, each once, lowest first.
  std::vector<PartPin> pinsOf(int part) const {
    needPart_(part, "pinsOf");
    bool seen[256] = {false};
    bool drives[256] = {false};
    uint16_t nets[256] = {0};
    for (size_t e = 0; e < elements_.size(); e++) {
      const Element& element = elements_[e];
      if (element.part != part) {
        continue;
      }
      const uint8_t inputs = (uint8_t)(element.pinCount - outputCount_(element));
      for (uint8_t p = 0; p < element.pinCount; p++) {
        const Slot& slot = slots_[element.firstSlot + p];
        if (slot.pin == 0 || slot.net == 0) {
          continue;
        }
        seen[slot.pin] = true;
        drives[slot.pin] = drives[slot.pin] || p >= inputs;
        nets[slot.pin] = slot.net;
      }
    }
    std::vector<PartPin> pins;
    for (uint16_t number = 1; number < 256; number++) {
      if (seen[number]) {
        const PartPin pin = {(uint8_t)number, drives[number], nets[number]};
        pins.push_back(pin);
      }
    }
    return pins;
  }

  // The resistors of a part that pull a net up or down: their pins on it.
  struct PartPull {
    uint8_t pin;
    bool up;
    uint16_t net;
  };
  std::vector<PartPull> pullsOf(int part) const {
    needPart_(part, "pullsOf");
    std::vector<PartPull> pulls;
    for (size_t i = 0; i < pulls_.size(); i++) {
      if (pulls_[i].part == part) {
        const PartPull pull = {pulls_[i].pin, pulls_[i].up, pulls_[i].net};
        pulls.push_back(pull);
      }
    }
    return pulls;
  }

  // The links of a part: the pairs of a strapping block, or a switch.
  std::vector<PartLink> linksOf(int part) const {
    needPart_(part, "linksOf");
    std::vector<PartLink> links;
    for (size_t i = 0; i < links_.size(); i++) {
      if (links_[i].part == part && links_[i].a != 0 && links_[i].b != 0) {
        const PartLink link = {links_[i].pair, links_[i].closed};
        links.push_back(link);
      }
    }
    return links;
  }

  // ---------------------------------------------------------------------
  // Driving and reading from outside: a connector pin's other end.
  // ---------------------------------------------------------------------

  // Something outside the board that can drive a net. Returns its handle.
  uint16_t addDriver(uint16_t net) {
    Driver driver;
    driver.net = net;
    driver.strong = LZ;
    driver.pullUp = false;
    drivers_.push_back(driver);
    return (uint16_t)(drivers_.size() - 1);
  }

  // L0 or L1 drives the net; LZ lets go, with a weak pull-up or without.
  // The board settles before this returns.
  void drive(uint16_t handle, Level strong, bool pullUp = false) {
    Driver& driver = drivers_[handle];
    if (driver.strong == strong && driver.pullUp == pullUp) {
      return;
    }
    if (!powered_) {
      driver.strong = strong;
      driver.pullUp = pullUp;
      return;
    }
    const uint16_t group = group_[driver.net];
    count_(group, driver.strong, -1);
    weakUp_[group] = (uint16_t)(weakUp_[group] - (driver.pullUp ? 1 : 0));
    driver.strong = strong;
    driver.pullUp = pullUp;
    count_(group, driver.strong, +1);
    weakUp_[group] = (uint16_t)(weakUp_[group] + (driver.pullUp ? 1 : 0));
    refresh_(group);
    if (held_ == 0) {
      settle_();
    }
  }

  // ---------------------------------------------------------------------
  // Oscillators: the only time there is.
  // ---------------------------------------------------------------------

  // The oscillator of a part (a crystal's inverter), or -1.
  int clockOf(int part) const {
    needPart_(part, "clockOf");
    for (size_t i = 0; i < clocks_.size(); i++) {
      if (elements_[clocks_[i]].part == part) {
        return (int)i;
      }
    }
    return -1;
  }

  // Half a period: the oscillator's output turns over and the board settles.
  // A number that is no oscillator - clockOf()'s -1 - stops the program.
  void tick(int clock) {
    if (clock < 0 || (size_t)clock >= clocks_.size()) {
      fprintf(stderr, "BoardSim: tick(%d): no such oscillator\n", clock);
      abort();
    }
    const Element& element = elements_[clocks_[(size_t)clock]];
    const Slot& slot = slots_[element.firstSlot];
    out_(element, 0, slot.drive == L1 ? L0 : L1);
    settle_();
  }

  // So many half periods.
  void run(int clock, uint32_t ticks) {
    for (uint32_t i = 0; i < ticks; i++) {
      tick(clock);
    }
  }

  // The board's clock, in nanoseconds since it was built. It moves only
  // here: an oscillator's ticks do not move it, whoever turns one says how
  // long that took. A one-shot whose pulse ends on the way ends then.
  void elapse(uint64_t nanoseconds) {
    now_ += nanoseconds;
    bool due = false;
    for (size_t i = 0; i < oneShots_.size(); i++) {
      const Monostable123& chip = oneShotOf_(oneShots_[i]);
      if (chip.until != 0 && chip.until <= now_) {
        enqueue_(oneShots_[i]);
        due = true;
      }
    }
    if (due && powered_) {
      settle_();
    }
  }

  // The interrupt request of a floppy controller, as it stands: a test's way
  // to start from a known state.
  void setInterruptRequest(int part, bool asking) {
    needPart_(part, "setInterruptRequest");
    for (size_t e = 0; e < elements_.size(); e++) {
      if (elements_[e].kind == Kind::FD1771 && elements_[e].part == part) {
        fdcs_[elements_[e].state].interruptRequest = asking;
        enqueue_((uint32_t)e);
      }
    }
    if (powered_) {
      settle_();
    }
  }

  // Several drivers that change at the same moment - the pins of one port of
  // a microcontroller, written with one instruction: between hold() and
  // release() nothing settles, and the board sees the changes as one.
  void hold() {
    held_++;
  }
  void release() {
    if (--held_ == 0 && powered_) {
      settle_();
    }
  }

  // The level of a net: L0, L1, or LZ when nothing drives or pulls it.
  Level level(uint16_t net) const {
    return (Level)level_[group_[net]];
  }

  // Whether two outputs drive the net against each other right now.
  bool contends(uint16_t net) const {
    const uint16_t group = group_[net];
    return strong0_[group] > 0 && strong1_[group] > 0;
  }

  // ---------------------------------------------------------------------
  // What is in the parts, and how the board is set up.
  // ---------------------------------------------------------------------

  // The contents of a ROM. Without contents the socket is empty.
  void setRom(int part, const uint8_t* data, uint32_t size) {
    needPart_(part, "setRom");
    for (size_t e = 0; e < elements_.size(); e++) {
      if (elements_[e].kind == Kind::ROM && elements_[e].part == part) {
        roms_[elements_[e].state].data = data;
        roms_[elements_[e].state].size = size;
        enqueue_((uint32_t)e);
      }
    }
    if (powered_) {
      settle_();
    }
  }

  // Opens or closes a link of a part: a strap pair by its lower pin number,
  // or a switch (pair 0).
  void setLink(int part, uint8_t pair, bool closed) {
    needPart_(part, "setLink");
    for (size_t i = 0; i < links_.size(); i++) {
      if (links_[i].part == part && links_[i].pair == pair) {
        links_[i].closed = closed;
      }
    }
    if (powered_) {
      rebuild_();
    }
  }

  // Whether that link is closed now - a fault may have changed it.
  bool linkClosed(int part, uint8_t pair) const {
    needPart_(part, "linkClosed");
    for (size_t i = 0; i < links_.size(); i++) {
      if (links_[i].part == part && links_[i].pair == pair) {
        return links_[i].closed;
      }
    }
    return false;
  }

  // ---------------------------------------------------------------------
  // Faults.
  // ---------------------------------------------------------------------

  // A fault on every element pin that is this pin of this part.
  void faultPin(int part, uint8_t pin, PinFault fault) {
    needPart_(part, "faultPin");
    for (size_t e = 0; e < elements_.size(); e++) {
      if (elements_[e].part != part) {
        continue;
      }
      for (uint8_t p = 0; p < elements_[e].pinCount; p++) {
        Slot& slot = slots_[elements_[e].firstSlot + p];
        if (slot.pin == pin) {
          slot.fault = fault;
        }
      }
    }
    rebuildIfPowered_();
  }

  // The net a pin of a part is on; 0 for a pin the model does not have.
  uint16_t pinNet(int part, uint8_t pin) const {
    needPart_(part, "pinNet");
    for (size_t e = 0; e < elements_.size(); e++) {
      if (elements_[e].part != part) {
        continue;
      }
      for (uint8_t p = 0; p < elements_[e].pinCount; p++) {
        const Slot& slot = slots_[elements_[e].firstSlot + p];
        if (slot.pin == pin && slot.net != 0) {
          return slot.net;
        }
      }
    }
    return 0;
  }

  // A net shorted to ground (L0) or to +5 V (L1); LZ takes the short away.
  void stickNet(uint16_t net, Level level) {
    if (netStuck_.size() < netName_.size()) {
      netStuck_.resize(netName_.size(), (uint8_t)LZ);
    }
    netStuck_[net] = level;
    rebuildIfPowered_();
  }

  // A wire from outside between two nets - a plug's, from one pin of a
  // connector to another. It is part of how the board is set up, not a
  // fault: clearFaults() leaves it.
  void wire(uint16_t netA, uint16_t netB) {
    Link link;
    link.a = netA;
    link.b = netB;
    link.part = NO_PART;
    link.pair = 0;
    link.closed = true;
    links_.push_back(link);
    rebuildIfPowered_();
  }

  // Two nets shorted to each other.
  void bridge(uint16_t netA, uint16_t netB) {
    Link link;
    link.a = netA;
    link.b = netB;
    link.part = NO_PART;
    link.pair = BRIDGE;
    link.closed = true;
    links_.push_back(link);
    rebuildIfPowered_();
  }

  // A pull resistor of a part open, by its pin on the net: it pulls no more.
  void openPull(int part, uint8_t pin) {
    needPart_(part, "openPull");
    for (size_t i = 0; i < pulls_.size(); i++) {
      if (pulls_[i].part == part && pulls_[i].pin == pin) {
        pulls_[i].open = true;
      }
    }
    rebuildIfPowered_();
  }

  // A part that is not there, or dead: none of its outputs drives.
  void removePart(int part) {
    needPart_(part, "removePart");
    partRemoved_[(size_t)part] = 1;
    rebuildIfPowered_();
  }

  // The board as it was built: no pin, net or part fault, no bridge.
  void clearFaults() {
    for (size_t i = 0; i < slots_.size(); i++) {
      slots_[i].fault = PinFault::NONE;
    }
    netStuck_.assign(netName_.size(), (uint8_t)LZ);
    partRemoved_.assign(partRemoved_.size(), 0);
    for (size_t i = 0; i < pulls_.size(); i++) {
      pulls_[i].open = false;
    }
    for (size_t i = links_.size(); i > 0; i--) {
      if (links_[i - 1].pair == BRIDGE && links_[i - 1].part == NO_PART) {
        links_.erase(links_.begin() + (long)(i - 1));
      }
    }
    rebuildIfPowered_();
  }

  // ---------------------------------------------------------------------
  // What the model noticed.
  // ---------------------------------------------------------------------

  // How often a net was found driven both ways since the last reset.
  uint32_t contentions() const {
    return contentions_;
  }
  // The net of the latest one, by its name; "" when there was none.
  const char* contentionAt() const {
    return netName_[contendedNet_];
  }
  void resetContentions() {
    contendedNet_ = 0;
    contentions_ = 0;
  }
  // The elements never came to rest (a loop that oscillates), and the part
  // that was being worked out when the model gave up.
  bool unstable() const {
    return unstable_;
  }
  const char* unstableAt() const {
    return unstableAt_ == NO_PART ? "" : partDef_[unstableAt_]->ref;
  }

 private:
  static const uint16_t NO_PART = 0xFFFF;
  static const uint8_t BRIDGE = 0xFF;
  static const uint32_t MAX_EVALUATIONS = 200000;

  struct Slot {
    uint16_t net;
    uint16_t group;  // of its net, as the links stand; set by rebuild_()
    uint8_t pin;
    uint8_t drive;  // what the element puts out here; LZ on inputs
    PinFault fault;
  };
  struct Element {
    Kind kind;
    uint8_t flags;
    uint8_t param;
    uint16_t part;
    uint32_t firstSlot;
    uint8_t pinCount;
    uint32_t state;  // index into the state list of its kind
  };
  struct Link {
    uint16_t a;
    uint16_t b;
    uint16_t part;
    uint8_t pair;
    bool closed;
  };
  struct Driver {
    uint16_t net;
    uint8_t strong;
    bool pullUp;
  };
  struct DffState {
    uint8_t q;
    uint8_t lastClock;
  };
  struct RomState {
    const uint8_t* data;
    uint32_t size;
  };

  // -- construction helpers ---------------------------------------------

  // The part a call above was given, `call` naming the call: a number that
  // is no part of the board - part()'s -1 for a reference it does not know -
  // stops the program with what was asked. A fault put on it would go
  // nowhere, or out of its socket one byte before the list of parts, and a
  // test of what the fault changes would pass without one.
  void needPart_(int part, const char* call) const {
    if (part < 0 || (size_t)part >= partDef_.size()) {
      fprintf(stderr, "BoardSim: %s(%d): no such part\n", call, part);
      abort();
    }
  }

  uint16_t globalNet_(uint8_t board, uint16_t local) const {
    return local == 0 ? (uint16_t)0 : (uint16_t)(netBase_[board] + local);
  }

  const ConnectorDef* connector_(uint8_t board, const char* ref) const {
    for (size_t i = 0; i < defs_[board]->connectorCount; i++) {
      if (strcmp(defs_[board]->connectors[i].ref, ref) == 0) {
        return &defs_[board]->connectors[i];
      }
    }
    return nullptr;
  }

  uint32_t newState_(Kind kind, uint8_t flags, uint8_t param) {
    switch (kind) {
      case Kind::DFF: {
        DffState state = {0, 1};
        dffs_.push_back(state);
        return (uint32_t)(dffs_.size() - 1);
      }
      case Kind::RAM1: {
        ram1s_.push_back(StaticRam2102());
        ram1s_.back().powerUp((uint32_t)ram1s_.size());
        return (uint32_t)(ram1s_.size() - 1);
      }
      case Kind::RAM4: {
        ram4s_.push_back(StaticRam2114());
        ram4s_.back().powerUp((uint32_t)(ram4s_.size() + 200));
        return (uint32_t)(ram4s_.size() - 1);
      }
      case Kind::DRAM: {
        drams_.push_back(DynamicRam4116());
        drams_.back().powerUp((uint32_t)(drams_.size() + 100));
        return (uint32_t)(drams_.size() - 1);
      }
      case Kind::ROM: {
        RomState state = {nullptr, 0};
        roms_.push_back(state);
        return (uint32_t)(roms_.size() - 1);
      }
      case Kind::DIV_2_5: {
        dividers_.push_back(Divider7490());
        dividers_.back().powerUp((uint32_t)(dividers_.size() * 7));
        return (uint32_t)(dividers_.size() - 1);
      }
      case Kind::BCD_COUNTER: {
        counters_.push_back(Counter4518());
        counters_.back().powerUp((uint32_t)(counters_.size() * 3));
        return (uint32_t)(counters_.size() - 1);
      }
      case Kind::FD1771: {
        fdcs_.push_back(FloppyController());
        fdcs_.back().powerUp();
        return (uint32_t)(fdcs_.size() - 1);
      }
      case Kind::MONOSTABLE: {
        uint64_t period = param;
        for (uint8_t i = 0; i < flags; i++) {
          period *= 10;
        }
        monostables_.push_back(Monostable123());
        monostables_.back().powerUp(period);
        return (uint32_t)(monostables_.size() - 1);
      }
      default:
        return 0;
    }
  }

  static uint8_t outputCount_(const Element& element) {
    switch (element.kind) {
      case Kind::DEC4:
      case Kind::DIV_2_5:
      case Kind::BCD_COUNTER:
      case Kind::RAM4:
        return 4;
      case Kind::DFF:
      case Kind::MONOSTABLE:
        return 2;
      case Kind::ROM:
        return 8;
      case Kind::FD1771:
        return 9;
      case Kind::DELAY_LINE:
        return element.param;
      default:
        return 1;
    }
  }

  // Elements with a memory are looked at only once the gates have settled,
  // so that a glitch on the way there is not taken for a clock edge.
  static bool isSequential_(Kind kind) {
    return kind == Kind::DFF || kind == Kind::RAM1 || kind == Kind::DRAM || kind == Kind::DIV_2_5 ||
           kind == Kind::BCD_COUNTER || kind == Kind::FD1771 || kind == Kind::MONOSTABLE ||
           kind == Kind::RAM4;
  }

  // -- nets ---------------------------------------------------------------

  uint16_t find_(uint16_t net) {
    while (group_[net] != net) {
      group_[net] = group_[group_[net]];
      net = group_[net];
    }
    return net;
  }

  void rebuildIfPowered_() {
    if (powered_) {
      rebuild_();
    }
  }

  void count_(uint16_t group, uint8_t level, int delta) {
    if (level == L0) {
      strong0_[group] = (uint16_t)(strong0_[group] + delta);
    } else if (level == L1) {
      strong1_[group] = (uint16_t)(strong1_[group] + delta);
    }
  }

  Level effective_(const Slot& slot, uint16_t part) const {
    if (partRemoved_[part]) {
      return LZ;
    }
    switch (slot.fault) {
      case PinFault::STUCK_LOW:
        return L0;
      case PinFault::STUCK_HIGH:
        return L1;
      case PinFault::OPEN:
        return LZ;
      default:
        return (Level)slot.drive;
    }
  }

  // Works out which nets are one, who drives each, and who listens to each;
  // then lets everything settle from scratch.
  void rebuild_() {
    const size_t nets = netName_.size();
    netStuck_.resize(nets, (uint8_t)LZ);
    group_.resize(nets);
    for (size_t n = 0; n < nets; n++) {
      group_[n] = (uint16_t)n;
    }
    for (size_t i = 0; i < links_.size(); i++) {
      if (links_[i].closed && links_[i].a != 0 && links_[i].b != 0) {
        const uint16_t a = find_(links_[i].a);
        const uint16_t b = find_(links_[i].b);
        if (a != b) {
          group_[b] = a;
        }
      }
    }
    for (size_t n = 0; n < nets; n++) {
      group_[n] = find_((uint16_t)n);
    }

    strong0_.assign(nets, 0);
    strong1_.assign(nets, 0);
    railHigh_.assign(nets, 0);
    weakUp_.assign(nets, 0);
    weakDown_.assign(nets, 0);
    level_.assign(nets, (uint8_t)LZ);
    fanout_.assign(nets, std::vector<uint32_t>());

    for (size_t n = 1; n < nets; n++) {
      const uint16_t group = group_[n];
      const uint8_t flags = netFlags_[n];
      if (flags & NET_LOW) {
        strong0_[group]++;
      }
      if (flags & NET_HIGH) {
        strong1_[group]++;
      }
      // A pull a resistor of the model makes is counted with that resistor.
      if ((flags & NET_PULL_UP) && !ownedPull_[n]) {
        weakUp_[group]++;
      }
      if ((flags & NET_PULL_DOWN) && !ownedPull_[n]) {
        weakDown_[group]++;
      }
      count_(group, netStuck_[n], +1);
      if (netStuck_[n] == L1) {
        railHigh_[group]++;
      }
    }
    for (size_t p = 0; p < pulls_.size(); p++) {
      if (!pulls_[p].open) {
        uint16_t& weak =
            pulls_[p].up ? weakUp_[group_[pulls_[p].net]] : weakDown_[group_[pulls_[p].net]];
        weak++;
      }
    }
    for (size_t d = 0; d < drivers_.size(); d++) {
      const uint16_t group = group_[drivers_[d].net];
      count_(group, drivers_[d].strong, +1);
      if (drivers_[d].pullUp) {
        weakUp_[group]++;
      }
    }
    for (size_t e = 0; e < elements_.size(); e++) {
      const Element& element = elements_[e];
      const uint8_t inputs = (uint8_t)(element.pinCount - outputCount_(element));
      for (uint8_t p = 0; p < element.pinCount; p++) {
        Slot& slot = slots_[element.firstSlot + p];
        slot.group = group_[slot.net];
        if (slot.net == 0) {
          continue;
        }
        const uint16_t group = slot.group;
        if (p < inputs) {
          std::vector<uint32_t>& listeners = fanout_[group];
          if (listeners.empty() || listeners.back() != e) {
            listeners.push_back((uint32_t)e);
          }
        } else {
          count_(group, effective_(slot, element.part), +1);
        }
      }
    }
    for (size_t n = 1; n < nets; n++) {
      if (group_[n] == n) {
        level_[n] = resolve_((uint16_t)n);
      }
    }
    queued_.assign(elements_.size(), 0);
    combQueue_.clear();
    seqQueue_.clear();
    delayQueue_.clear();
    for (size_t e = 0; e < elements_.size(); e++) {
      enqueue_((uint32_t)e);
    }
    settle_();
  }

  // Two outputs against each other: the one that pulls low wins. A line
  // shorted to +5 V is not an output: the rail wins.
  uint8_t resolve_(uint16_t group) {
    if (strong0_[group] > 0) {
      if (strong1_[group] > 0) {
        contentions_++;
        contendedNet_ = group;
      }
      return railHigh_[group] > 0 ? L1 : L0;
    }
    if (strong1_[group] > 0) {
      return L1;
    }
    if (weakUp_[group] > 0) {
      return L1;
    }
    if (weakDown_[group] > 0) {
      return L0;
    }
    return LZ;
  }

  // The group's level may have changed: if it has, whoever listens is due.
  void refresh_(uint16_t group) {
    const uint8_t now = resolve_(group);
    if (now == level_[group]) {
      return;
    }
    level_[group] = now;
    const std::vector<uint32_t>& listeners = fanout_[group];
    for (size_t i = 0; i < listeners.size(); i++) {
      enqueue_(listeners[i]);
    }
  }

  void enqueue_(uint32_t element) {
    if (queued_.size() != elements_.size()) {
      queued_.assign(elements_.size(), 0);
    }
    if (queued_[element]) {
      return;
    }
    queued_[element] = 1;
    if (elements_[element].kind == Kind::DELAY_LINE) {
      delayQueue_.push_back(element);
    } else if (isSequential_(elements_[element].kind)) {
      seqQueue_.push_back(element);
    } else {
      combQueue_.push_back(element);
    }
  }

  // -- elements -------------------------------------------------------------

  // What an element sees on one of its inputs: 0 or 1. A floating input, a
  // pin that is not there and an open pin all read 1.
  uint8_t in_(const Element& element, uint8_t index) const {
    const Slot& slot = slots_[element.firstSlot + index];
    if (slot.fault != PinFault::NONE) {
      return slot.fault == PinFault::STUCK_LOW ? 0 : 1;
    }
    return level_[slot.group] == L0 ? 0 : 1;  // "no net" is group 0, which floats
  }

  void out_(const Element& element, uint8_t index, Level level) {
    Slot& slot = slots_[element.firstSlot + index];
    if (slot.drive == level) {
      return;
    }
    const Level before = effective_(slot, element.part);
    slot.drive = level;
    const Level after = effective_(slot, element.part);
    if (slot.net == 0 || before == after) {
      return;
    }
    count_(slot.group, before, -1);
    count_(slot.group, after, +1);
    refresh_(slot.group);
  }

  uint16_t address_(const Element& element, uint8_t first, uint8_t count) const {
    uint16_t address = 0;
    for (uint8_t i = 0; i < count; i++) {
      address = (uint16_t)(address | (in_(element, (uint8_t)(first + i)) << i));
    }
    return address;
  }

  void evaluateGate_(const Element& element) {
    const uint8_t inputs = (uint8_t)(element.pinCount - 1);
    uint8_t all = 1;
    uint8_t any = 0;
    for (uint8_t i = 0; i < inputs; i++) {
      const uint8_t value = in_(element, i);
      all = (uint8_t)(all & value);
      any = (uint8_t)(any | value);
    }
    uint8_t y = 0;
    switch (element.kind) {
      case Kind::AND:
        y = all;
        break;
      case Kind::NAND:
      case Kind::INV:
        y = (uint8_t)!all;
        break;
      case Kind::OR:
        y = any;
        break;
      default:  // NOR
        y = (uint8_t)!any;
        break;
    }
    const bool openCollector = (element.flags & OPEN_COLLECTOR) != 0;
    out_(element, inputs, y ? (openCollector ? LZ : L1) : L0);
  }

  void evaluateDecoder_(const Element& element) {
    const bool first = (element.flags & ENABLE1_HIGH) ? in_(element, 2) == 1 : in_(element, 2) == 0;
    const bool enabled = first && in_(element, 3) == 0;
    const uint8_t chosen = (uint8_t)(in_(element, 0) | (in_(element, 1) << 1));
    const Level idle = (element.flags & OPEN_COLLECTOR) ? LZ : L1;
    for (uint8_t i = 0; i < 4; i++) {
      out_(element, (uint8_t)(4 + i), (enabled && i == chosen) ? L0 : idle);
    }
  }

  void evaluateRom_(const Element& element) {
    const RomState& rom = roms_[element.state];
    const uint8_t addressPins = (uint8_t)(element.param & 0x0F);
    const uint8_t selects = (uint8_t)(element.param >> 4);
    bool selected = rom.data != nullptr && rom.size > 0;
    for (uint8_t i = 0; i < selects; i++) {
      const uint8_t activeLevel = (uint8_t)((element.flags >> i) & 1);
      selected = selected && in_(element, (uint8_t)(addressPins + i)) == activeLevel;
    }
    const uint8_t firstData = (uint8_t)(addressPins + selects);
    uint8_t value = 0;
    if (selected) {
      value = rom.data[address_(element, 0, addressPins) % rom.size];
    }
    for (uint8_t i = 0; i < 8; i++) {
      out_(element, (uint8_t)(firstData + i), selected ? (Level)((value >> i) & 1) : LZ);
    }
  }

  void evaluateFlipFlop_(const Element& element) {
    DffState& state = dffs_[element.state];
    const uint8_t clock = in_(element, 1);
    if (in_(element, 3) == 0) {
      state.q = 0;
    } else if (in_(element, 2) == 0) {
      state.q = 1;
    } else if (clock == 1 && state.lastClock == 0) {
      state.q = in_(element, 0);
    }
    state.lastClock = clock;
    out_(element, 4, (Level)state.q);
    out_(element, 5, (Level)!state.q);
  }

  // The memory chips: what they do is in MemoryChips.h; here their pins are
  // read and their output is put on its net.
  // The address pins are read only when the chip looks at them: most of
  // what happens on an address line happens to a chip that is not selected.
  void evaluateStaticRam_(const Element& element) {
    const bool enabled = in_(element, 11) == 0;
    const uint16_t address = enabled ? address_(element, 0, 10) : (uint16_t)0;
    const Level out =
        ram1s_[element.state].step(address, enabled, in_(element, 12) == 0, in_(element, 10));
    out_(element, 13, out);
  }

  // A 2114 lets go of its data pins before it reads them: while it writes,
  // what is on them is what the board puts there.
  void evaluateStaticRam4_(const Element& element) {
    const bool enabled = in_(element, 10) == 0;
    const bool writing = in_(element, 11) == 0;
    if (!enabled || writing) {
      for (uint8_t i = 0; i < 4; i++) {
        out_(element, (uint8_t)(16 + i), LZ);
      }
    }
    const uint16_t address = enabled ? address_(element, 0, 10) : (uint16_t)0;
    uint8_t dataIn = 0;
    for (uint8_t i = 0; i < 4; i++) {
      dataIn = (uint8_t)(dataIn | (in_(element, (uint8_t)(12 + i)) << i));
    }
    const int cell = ram4s_[element.state].step(address, enabled, writing, dataIn);
    if (cell >= 0) {
      for (uint8_t i = 0; i < 4; i++) {
        out_(element, (uint8_t)(16 + i), (Level)((cell >> i) & 1));
      }
    }
  }

  void evaluateDynamicRam_(const Element& element) {
    DynamicRam4116& chip = drams_[element.state];
    const uint8_t ras = in_(element, 9);
    const uint8_t cas = in_(element, 10);
    const uint8_t address =
        chip.takesAddress(ras, cas) ? (uint8_t)address_(element, 0, 7) : (uint8_t)0;
    const Level out = chip.step(address, in_(element, 8), ras, cas, in_(element, 7));
    out_(element, 11, out);
  }

  // The first tap that is not yet where the input is goes there. The taps
  // after it are for later, when what this one moved has come to rest.
  void evaluateDelayLine_(uint32_t index) {
    const Element& element = elements_[index];
    const Level in = (Level)in_(element, 0);
    for (uint8_t tap = 1; tap <= element.param; tap++) {
      if (slots_[element.firstSlot + tap].drive != in) {
        out_(element, tap, in);
        if (tap < element.param) {
          enqueue_(index);
        }
        return;
      }
    }
  }

  void evaluateDivider_(const Element& element) {
    const uint8_t q = dividers_[element.state].step(in_(element, 0), in_(element, 1),
                                                    in_(element, 2) == 1 && in_(element, 3) == 1,
                                                    in_(element, 4) == 1 && in_(element, 5) == 1);
    for (uint8_t i = 0; i < 4; i++) {
      out_(element, (uint8_t)(6 + i), (Level)((q >> i) & 1));
    }
  }

  void evaluateCounter_(const Element& element) {
    const uint8_t q =
        counters_[element.state].step(in_(element, 0), in_(element, 1), in_(element, 2) == 1);
    for (uint8_t i = 0; i < 4; i++) {
      out_(element, (uint8_t)(3 + i), (Level)((q >> i) & 1));
    }
  }

  // The controller's data pins are inverted and go both ways: they are read
  // here although they are its outputs, which is right while it does not
  // drive them.
  void evaluateFloppyController_(const Element& element) {
    FloppyController& chip = fdcs_[element.state];
    uint8_t dataIn = 0;
    for (uint8_t i = 0; i < 8; i++) {
      dataIn = (uint8_t)(dataIn | ((in_(element, (uint8_t)(7 + i)) ^ 1) << i));
    }
    bool driving = false;
    const uint8_t value = chip.step(in_(element, 1) == 0, in_(element, 2), in_(element, 0),
                                    (uint8_t)(in_(element, 3) | (in_(element, 4) << 1)), dataIn,
                                    in_(element, 5) == 0, in_(element, 6) == 1, driving);
    for (uint8_t i = 0; i < 8; i++) {
      out_(element, (uint8_t)(7 + i), driving ? (Level)(((value >> i) & 1) ^ 1) : LZ);
    }
    out_(element, 15, chip.interruptRequest ? LZ : L0);
  }

  const Monostable123& oneShotOf_(uint32_t element) const {
    return monostables_[elements_[element].state];
  }

  void evaluateMonostable_(const Element& element) {
    const bool q =
        monostables_[element.state].step(in_(element, 0), in_(element, 1), in_(element, 2), now_);
    out_(element, 3, q ? L1 : L0);
    out_(element, 4, q ? L0 : L1);
  }

  void evaluate_(uint32_t index) {
    const Element& element = elements_[index];
    evaluations_++;
    switch (element.kind) {
      case Kind::TRI:
      case Kind::TRI_INV: {
        const uint8_t value = (uint8_t)(in_(element, 0) ^ (element.kind == Kind::TRI_INV ? 1 : 0));
        const uint8_t enabledAt = (element.flags & ENABLE1_HIGH) ? 1 : 0;
        const bool enabled =
            in_(element, 1) == enabledAt && (element.pinCount < 4 || in_(element, 2) == 0);
        out_(element, (uint8_t)(element.pinCount - 1), enabled ? (Level)value : LZ);
        break;
      }
      case Kind::CLOCK:
        if (slots_[element.firstSlot].drive == LZ) {
          out_(element, 0, L0);  // it starts somewhere; tick() does the rest
        }
        break;
      case Kind::DELAY_LINE:
        evaluateDelayLine_(index);
        break;
      case Kind::DIV_2_5:
        evaluateDivider_(element);
        break;
      case Kind::BCD_COUNTER:
        evaluateCounter_(element);
        break;
      case Kind::FD1771:
        evaluateFloppyController_(element);
        break;
      case Kind::MONOSTABLE:
        evaluateMonostable_(element);
        break;
      case Kind::MUX2: {
        const uint8_t value = in_(element, 0) ? in_(element, 3) : in_(element, 2);
        out_(element, 4, in_(element, 1) == 0 ? (Level)value : L0);
        break;
      }
      case Kind::DEC4:
        evaluateDecoder_(element);
        break;
      case Kind::ROM:
        evaluateRom_(element);
        break;
      case Kind::DFF:
        evaluateFlipFlop_(element);
        break;
      case Kind::RAM1:
        evaluateStaticRam_(element);
        break;
      case Kind::RAM4:
        evaluateStaticRam4_(element);
        break;
      case Kind::DRAM:
        evaluateDynamicRam_(element);
        break;
      default:
        evaluateGate_(element);
        break;
    }
  }

  // Gates first, until they are at rest; then the elements with a memory
  // look at what they see; and again, until nothing is due. Only then does a
  // delay line move one tap, and everything starts over.
  void settle_() {
    evaluations_ = 0;
    while (settleLogic_() && !delayQueue_.empty()) {
      const uint32_t element = delayQueue_.front();
      delayQueue_.erase(delayQueue_.begin());
      queued_[element] = 0;
      evaluate_(element);
    }
  }

  // False when the logic never came to rest.
  bool settleLogic_() {
    while (!combQueue_.empty() || !seqQueue_.empty()) {
      while (!combQueue_.empty()) {
        const uint32_t element = combQueue_.back();
        combQueue_.pop_back();
        queued_[element] = 0;
        evaluate_(element);
        if (evaluations_ > MAX_EVALUATIONS) {
          return givenUp_(element);
        }
      }
      // What is due now is looked at with the levels as they are; what that
      // makes due is for the next round. A loop with no gate in it - a
      // flip-flop's output on its own preset or clear - goes round here.
      seqDue_.swap(seqQueue_);
      for (size_t i = 0; i < seqDue_.size(); i++) {
        queued_[seqDue_[i]] = 0;
      }
      for (size_t i = 0; i < seqDue_.size(); i++) {
        evaluate_(seqDue_[i]);
        if (evaluations_ > MAX_EVALUATIONS) {
          return givenUp_(seqDue_[i]);
        }
      }
      seqDue_.clear();
    }
    return true;
  }

  // The logic did not come to rest: the part of the element worked out last
  // is noted, and nothing is due any more. False, settleLogic_()'s answer.
  bool givenUp_(uint32_t element) {
    unstable_ = true;
    unstableAt_ = elements_[element].part;
    combQueue_.clear();
    seqQueue_.clear();
    seqDue_.clear();
    delayQueue_.clear();
    queued_.assign(elements_.size(), 0);
    return false;
  }

  bool powered_;
  uint16_t held_;  // hold() calls not yet released
  uint16_t contendedNet_;
  bool unstable_;
  uint16_t unstableAt_;
  uint32_t contentions_;
  uint32_t evaluations_;

  std::vector<const BoardDef*> defs_;
  std::vector<uint16_t> netBase_;
  std::vector<uint16_t> partBase_;
  std::vector<const char*> netName_;
  struct Pull {
    uint16_t net;
    uint16_t part;
    uint8_t pin;
    bool up;
    bool open;  // a fault: it pulls no more
  };
  std::vector<Pull> pulls_;
  std::vector<uint8_t> ownedPull_;  // by net: 1 where pulls_ has its pulls
  std::vector<uint8_t> netFlags_;
  std::vector<const PartDef*> partDef_;
  std::vector<uint8_t> partRemoved_;

  std::vector<Element> elements_;
  std::vector<Slot> slots_;
  std::vector<Link> links_;
  std::vector<Driver> drivers_;
  std::vector<uint8_t> netStuck_;

  std::vector<DffState> dffs_;
  std::vector<StaticRam2102> ram1s_;
  std::vector<StaticRam2114> ram4s_;
  std::vector<DynamicRam4116> drams_;
  std::vector<RomState> roms_;
  std::vector<Divider7490> dividers_;
  std::vector<Counter4518> counters_;
  std::vector<FloppyController> fdcs_;
  std::vector<Monostable123> monostables_;
  std::vector<uint32_t> clocks_;    // the elements that are oscillators
  std::vector<uint32_t> oneShots_;  // and the ones that are one-shots
  uint64_t now_;                    // nanoseconds, as elapse() has moved it

  // Per net; only a group's own entry is used.
  std::vector<uint16_t> group_;
  std::vector<uint16_t> strong0_;
  std::vector<uint16_t> strong1_;
  std::vector<uint16_t> railHigh_;  // nets of the group that are shorted to +5 V
  std::vector<uint16_t> weakUp_;
  std::vector<uint16_t> weakDown_;
  std::vector<uint8_t> level_;
  std::vector<std::vector<uint32_t> > fanout_;

  std::vector<uint32_t> combQueue_;
  std::vector<uint32_t> seqQueue_;
  std::vector<uint32_t> seqDue_;
  std::vector<uint32_t> delayQueue_;  // delay lines, first in first out
  std::vector<uint8_t> queued_;
};

}  // namespace BoardSim

#endif  // BOARDSIM_BOARD_SIM_H
