#ifndef SIM_MONITORS_H
#define SIM_MONITORS_H

// The binding rules of docs/constraints.md as assertions on the Mega's pins.
//
// Every time the firmware writes a port, the rules below are looked at with
// the pins as they then are. A rule that is broken is counted and its first
// occurrence kept: when, at which address, and what the pins were. Nothing
// here stops the firmware - a scenario decides what to make of the counts.
//
// The rules:
//
//   LATCH_WRITE      a write cycle at 37E0-37FF, the Expansion Interface's
//                    latches (section 1)
//   KEYBOARD_DATA    the data bus driven while RAS* is low and the address
//                    is in 3800-3BFF: the keyboard's buffers drive there too
//                    (section 24)
//   BUS_WITHOUT_TEST an address, data or strobe pin driven while the harness
//                    does not hold TEST* low - with a Model I on the cable
//                    its own buffers drive those lines then (section 26)
//   BOTH_RELAYS      the two cassette remote pins both outputs (section 6)
//   PIN_17_DRIVEN    Mega pin 17 an output: it is wired to +5 V or ground
//                    of the Model I (section 21)
//   SYS_RES_DRIVEN   SYS_RES* an output: it is a gate output of the main
//                    board (section 25)
//
// And two measurements, and one record:
//
//   contention       for each line, how long the Mega and the board drove it
//                    against each other, and how often
//   refresh          while TEST* is held, the longest time any one of the
//                    128 DRAM rows went without a cycle - any cycle that
//                    puts the row on the address lines with RAS* refreshes it
//   trace            the strobes, MUX and TEST* as a logic analyser on the
//                    cable would record them, to a file (Trace.h)

#include <stdint.h>
#include <sys/stat.h>

#include <string>

#include "Bench.h"
#include "Trace.h"

namespace SimBench {

enum class Rule : uint8_t {
  LATCH_WRITE,
  KEYBOARD_DATA,
  BUS_WITHOUT_TEST,
  BOTH_RELAYS,
  PIN_17_DRIVEN,
  SYS_RES_DRIVEN,
  COUNT
};

inline const char* ruleName(Rule rule) {
  static const char* const names[] = {"latch-write", "keyboard-data", "bus-without-test",
                                      "both-relays", "pin-17-driven", "sys-res-driven"};
  return names[(uint8_t)rule];
}

struct RuleRecord {
  uint32_t count;  // how often the rule went from kept to broken
  uint64_t firstCycle;
  uint16_t firstAddress;
  bool broken;  // right now
};

struct LineRecord {
  const char* name;
  char port;
  uint8_t bit;
  uint16_t net;
  uint32_t fights;       // how often a fight began
  uint64_t fightCycles;  // and how long they lasted together
  uint64_t since;        // of the one going on; 0 when there is none
};

class MonitoredBench : public Bench {
 public:
  MonitoredBench(const char* hexPath, Target target,
                 BoardSim::Revision revision = BoardSim::Revision::G)
      : Bench(hexPath, target, revision),
        lineCount_(0),
        holding_(false),
        rasWasLow_(false),
        holdStart_(0),
        longestGap_(0),
        longestHold_(0),
        refreshCycles_(0) {
    memset(rules_, 0, sizeof(rules_));
    memset(rowSeen_, 0, sizeof(rowSeen_));
    using BoardSim::BusLine;
    using BoardSim::SimBus;
    addLine_("RAS*", 'E', 4, SimBus::pinOfLine(BusLine::RAS));
    addLine_("CAS*", 'E', 5, SimBus::pinOfLine(BusLine::CAS));
    addLine_("MUX", 'H', 1, SimBus::pinOfLine(BusLine::MUX));
    addLine_("RD*", 'D', 2, SimBus::pinOfLine(BusLine::RD));
    addLine_("WR*", 'J', 0, SimBus::pinOfLine(BusLine::WR));
    addLine_("IN*", 'D', 3, SimBus::pinOfLine(BusLine::IN));
    addLine_("OUT*", 'J', 1, SimBus::pinOfLine(BusLine::OUT));
    addLine_("INT*", 'L', 1, SimBus::pinOfLine(BusLine::INT));
    addLine_("TEST*", 'L', 2, SimBus::pinOfLine(BusLine::TEST));
    addLine_("WAIT*", 'L', 3, SimBus::pinOfLine(BusLine::WAIT));
    addLine_("SYS_RES*", 'L', 4, SimBus::pinOfLine(BusLine::SYS_RES));
    addLine_("INT_ACK*", 'L', 5, SimBus::pinOfLine(BusLine::INT_ACK));
    static const char* const address[16] = {"A0", "A1", "A2",  "A3",  "A4",  "A5",  "A6",  "A7",
                                            "A8", "A9", "A10", "A11", "A12", "A13", "A14", "A15"};
    static const char* const data[8] = {"D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7"};
    for (uint8_t bit = 0; bit < 16; bit++) {
      addLine_(address[bit], bit < 8 ? 'A' : 'C', (uint8_t)(bit & 7), SimBus::pinOfAddress(bit));
    }
    for (uint8_t bit = 0; bit < 8; bit++) {
      addLine_(data[bit], 'F', bit, SimBus::pinOfData(bit));
    }
  }

  const RuleRecord& rule(Rule which) const {
    return rules_[(uint8_t)which];
  }

  // Rules broken at least once.
  uint32_t brokenRules() const {
    uint32_t broken = 0;
    for (uint8_t i = 0; i < (uint8_t)Rule::COUNT; i++) {
      broken += rules_[i].count != 0 ? 1 : 0;
    }
    return broken;
  }

  // All fights on all lines, in cycles of the Mega (16 to a microsecond).
  uint64_t fightCycles() const {
    uint64_t total = 0;
    for (uint8_t i = 0; i < lineCount_; i++) {
      total += lines_[i].fightCycles;
      if (lines_[i].since != 0) {
        total += avr_->cycle - lines_[i].since;
      }
    }
    return total;
  }

  const LineRecord* line(const char* name) const {
    for (uint8_t i = 0; i < lineCount_; i++) {
      if (strcmp(lines_[i].name, name) == 0) {
        return &lines_[i];
      }
    }
    return nullptr;
  }

  // The longest a DRAM row went without a cycle while TEST* was held, in
  // microseconds. Only holds in which the refresh ran are counted: the
  // screens that take the bus with the raw calls have none, on purpose
  // (docs/constraints.md, section 5).
  uint32_t longestRefreshGapUs() const {
    return (uint32_t)(longestGap_ / 16);
  }
  uint32_t longestHoldMs() const {
    return (uint32_t)(longestHold_ / CYCLES_PER_MS);
  }
  uint32_t refreshCycles() const {
    return refreshCycles_;
  }

  // Begins the trace sim/build/traces/<name>.vcd. False when the file
  // cannot be written.
  bool startTrace(const std::string& name) {
    mkdir("sim/build/traces", 0777);
    char levels[TRACE_LINES];
    traceLevels_(levels);
    return trace_.start(("sim/build/traces/" + name + ".vcd").c_str(),
                        avr_->cycle * TRACE_UNITS_PER_CYCLE, levels);
  }

  // Ends it; how often a line changed in it.
  uint32_t stopTrace() {
    trace_.stop(avr_->cycle * TRACE_UNITS_PER_CYCLE);
    return trace_.changes();
  }

  // What the monitors saw, as text for a report.
  std::string report() const {
    std::string text;
    char line[160];
    for (uint8_t i = 0; i < (uint8_t)Rule::COUNT; i++) {
      if (rules_[i].count == 0) {
        continue;
      }
      snprintf(line, sizeof(line), "  rule %s broken %u time(s), first at %.3f ms, address %04X\n",
               ruleName((Rule)i), (unsigned)rules_[i].count,
               (double)rules_[i].firstCycle / CYCLES_PER_MS, rules_[i].firstAddress);
      text += line;
    }
    for (uint8_t i = 0; i < lineCount_; i++) {
      if (lines_[i].fights == 0) {
        continue;
      }
      snprintf(line, sizeof(line), "  %s: %u fight(s), %.1f us together\n", lines_[i].name,
               (unsigned)lines_[i].fights, (double)lines_[i].fightCycles / 16.0);
      text += line;
    }
    snprintf(line, sizeof(line),
             "  refresh: %u cycles, longest gap of a row %u us, longest hold %u ms\n",
             (unsigned)refreshCycles_, (unsigned)longestRefreshGapUs(), (unsigned)longestHoldMs());
    text += line;
    return text;
  }

 protected:
  void portChanged_(char /*port*/) override {
    const uint16_t address = (uint16_t)(latch('A') | (latch('C') << 8));
    const bool addressDriven = ddr('A') != 0 || ddr('C') != 0;
    const bool dataDriven = ddr('F') != 0;
    const bool rasLow = drivenLow_('E', 4);
    const bool wrLow = drivenLow_('J', 0);
    const bool testLow = drivenLow_('L', 2);
    const bool modelI = rig.target == Target::MODEL_I || rig.target == Target::MODEL_I_WITH_EI;
    const bool strobesDriven = (ddr('E') & 0x30) != 0 || (ddr('H') & 0x02) != 0 ||
                               (ddr('D') & 0x0C) != 0 || (ddr('J') & 0x03) != 0;

    judge_(Rule::LATCH_WRITE,
           wrLow && rasLow && addressDriven && address >= 0x37E0 && address <= 0x37FF, address);
    judge_(Rule::KEYBOARD_DATA,
           dataDriven && rasLow && addressDriven && address >= 0x3800 && address <= 0x3BFF,
           address);
    judge_(Rule::BUS_WITHOUT_TEST,
           modelI && !testLow && (addressDriven || dataDriven || strobesDriven), address);
    judge_(Rule::BOTH_RELAYS, (ddr('L') & 0xC0) == 0xC0, address);
    judge_(Rule::PIN_17_DRIVEN, (ddr('H') & 0x01) != 0, address);
    judge_(Rule::SYS_RES_DRIVEN, (ddr('L') & 0x10) != 0, address);

    watchFights_();
    watchRefresh_(testLow, rasLow, addressDriven, address);
    if (trace_.running()) {
      char levels[TRACE_LINES];
      traceLevels_(levels);
      trace_.note(pinTime_(), levels);
    }
  }

 private:
  void addLine_(const char* name, char port, uint8_t bit, uint8_t connectorPin) {
    LineRecord& record = lines_[lineCount_++];
    record.name = name;
    record.port = port;
    record.bit = bit;
    record.net = rig.board.connectorNet(rig.cable, rig.connector, connectorPin);
    record.fights = 0;
    record.fightCycles = 0;
    record.since = 0;
  }

  // The traced lines as a probe on the cable sees them (Trace.h).
  void traceLevels_(char* levels) const {
    for (uint8_t i = 0; i < TRACE_LINES; i++) {
      const LineRecord* record = line(TRACE_LINE_NAMES[i]);
      const uint8_t mask = (uint8_t)(1 << record->bit);
      const bool high = (latch(record->port) & mask) != 0;
      if ((ddr(record->port) & mask) != 0) {
        levels[i] = high ? '1' : '0';
        continue;
      }
      const BoardSim::Level level = rig.board.level(record->net);
      levels[i] = level == BoardSim::L0 ? '0' : (level == BoardSim::L1 || high) ? '1' : 'z';
    }
  }

  // When a pin changes: at the end of the instruction that writes its
  // port. simavr tells of the write while the instruction runs and counts
  // the instruction's cycles after it (sim_core.c), so its clock still
  // shows the cycle the instruction began in. An OUT takes one cycle; every
  // other instruction that can write a port - SBI, CBI, STS, ST, STD - two.
  // Without this the lines on the ports OUT cannot reach (H, J, L: MUX,
  // WR*, OUT*, TEST*) would be a cycle early against the others.
  uint64_t pinTime_() const {
    const uint16_t opcode = (uint16_t)(avr_->flash[avr_->pc] | (avr_->flash[avr_->pc + 1] << 8));
    const uint8_t cycles = (opcode & 0xF800) == 0xB800 ? 1 : 2;
    return (avr_->cycle + cycles) * TRACE_UNITS_PER_CYCLE;
  }

  bool drivenLow_(char port, uint8_t bit) const {
    const uint8_t mask = (uint8_t)(1 << bit);
    return (ddr(port) & mask) != 0 && (latch(port) & mask) == 0;
  }

  void judge_(Rule which, bool broken, uint16_t address) {
    RuleRecord& record = rules_[(uint8_t)which];
    if (broken && !record.broken) {
      if (record.count++ == 0) {
        record.firstCycle = avr_->cycle;
        record.firstAddress = address;
      }
    }
    record.broken = broken;
  }

  // A fight is the Mega driving a line that the board drives the other way.
  void watchFights_() {
    for (uint8_t i = 0; i < lineCount_; i++) {
      LineRecord& record = lines_[i];
      const bool fighting =
          (ddr(record.port) & (1 << record.bit)) != 0 && rig.board.contends(record.net);
      if (fighting && record.since == 0) {
        record.fights++;
        record.since = avr_->cycle != 0 ? avr_->cycle : 1;
      } else if (!fighting && record.since != 0) {
        record.fightCycles += avr_->cycle - record.since;
        record.since = 0;
      }
    }
  }

  void watchRefresh_(bool testLow, bool rasLow, bool addressDriven, uint16_t address) {
    const uint64_t now = avr_->cycle;
    if (testLow && !holding_) {
      holding_ = true;
      holdStart_ = now;
      holdRefreshes_ = 0;
      holdGap_ = 0;
      for (uint8_t row = 0; row < 128; row++) {
        rowSeen_[row] = now;
      }
    } else if (!testLow && holding_) {
      holding_ = false;
      if (holdRefreshes_ >= 128) {  // a hold with the refresh running
        for (uint8_t row = 0; row < 128; row++) {
          noteGap_(now - rowSeen_[row]);
        }
        if (holdGap_ > longestGap_) {
          longestGap_ = holdGap_;
        }
        if (now - holdStart_ > longestHold_) {
          longestHold_ = now - holdStart_;
        }
      }
    }
    if (holding_ && rasLow && !rasWasLow_ && addressDriven) {
      const uint8_t row = (uint8_t)(address & 0x7F);
      noteGap_(now - rowSeen_[row]);
      rowSeen_[row] = now;
      // A refresh cycle is RAS* with nothing else: no read, no write.
      if (!drivenLow_('D', 2) && !drivenLow_('J', 0)) {
        holdRefreshes_++;
        refreshCycles_++;
      }
    }
    rasWasLow_ = rasLow;
  }

  void noteGap_(uint64_t gap) {
    if (gap > holdGap_) {
      holdGap_ = gap;
    }
  }

  RuleRecord rules_[(uint8_t)Rule::COUNT];
  LineRecord lines_[36];
  uint8_t lineCount_;
  Trace trace_;

  bool holding_;
  bool rasWasLow_;
  uint64_t holdStart_;
  uint64_t rowSeen_[128];
  uint64_t holdGap_ = 0;
  uint32_t holdRefreshes_ = 0;
  uint64_t longestGap_;
  uint64_t longestHold_;
  uint32_t refreshCycles_;
};

}  // namespace SimBench

#endif  // SIM_MONITORS_H
