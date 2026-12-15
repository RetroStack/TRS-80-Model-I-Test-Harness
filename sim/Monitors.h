#ifndef SIM_MONITORS_H
#define SIM_MONITORS_H

// The binding rules of docs/constraints.md as assertions on the Mega's pins.
//
// Every time the firmware writes a port, the rules below are looked at with
// the pins as they then are, and TEST*, WR* and RAS* also as the lines are;
// pin-53-input also when it writes port B's direction or SPCR. A rule that is broken
// is counted and its first occurrence kept: when, at which address, and what the pins were. Nothing
// here stops the firmware - a scenario decides what to make of the counts.
//
// The rules are in Rules.h, as functions of the ports, of time and of Timer
// 2 that a host test breaks and keeps one by one; each names the section of
// docs/constraints.md that states it.
//
// And two measurements, and two records:
//
//   contention       for each line, how long the Mega and the board drove it
//                    against each other, and how often - looked at when the
//                    firmware writes a port, and when the board moves a
//                    line by itself while the Mega's pin is an output
//   refresh          while TEST* is held, the longest time any one of the
//                    128 DRAM rows went without a cycle - any cycle that
//                    puts the row on the address lines with RAS* refreshes it
//                    - judged by time wherever Timer 2's refresh interrupt
//                    was armed
//   trace            the strobes, MUX and TEST* as a logic analyser on the
//                    cable would record them, to a file (Trace.h)
//   line trace       every line of the cable, what the Mega does on it and
//                    its level, to a file (LineTrace.h)

#include <ctype.h>
#include <stdint.h>
#include <sys/stat.h>

#include <string>

#include "Bench.h"
#include "LineTrace.h"
#include "PinMap.h"
#include "RefreshWatch.h"
#include "Rules.h"
#include "Trace.h"

namespace SimBench {

struct RuleRecord {
  uint32_t count;  // how often the rule went from kept to broken
  uint64_t firstCycle;
  uint16_t firstAddress;
  size_t firstLog;  // how long the serial log was then
  bool broken;      // right now
};

struct LineRecord {
  const BusLinePin* pin;  // the line, of PinMap.h
  uint16_t net;           // and where it is on the board (Bench::connectorNet_())
  uint32_t fights;        // how often a fight began
  uint64_t fightCycles;   // and how long they lasted together
  uint64_t since;         // of the one going on; 0 when there is none
  size_t firstLog;        // how long the serial log was when the first began
};

class MonitoredBench : public Bench {
 public:
  MonitoredBench(const char* hexPath, Target target,
                 BoardSim::Revision revision = BoardSim::Revision::G)
      : Bench(hexPath, target, revision), lineCount_(0), outputCount_(0) {
    memset(rules_, 0, sizeof(rules_));
    for (uint8_t i = 0; i < BUS_LINE_COUNT; i++) {
      addLine_(BUS_LINES[i]);
    }
    testNet_ = line("TEST*")->net;
    wrNet_ = line("WR*")->net;
    rasNet_ = line("RAS*")->net;
    if (loaded()) {
      // pin-53-input reads two registers no port of the cable has: port B's
      // direction, told before simavr stores it, and SPCR, told after.
      ssDirection_ =
          avr_io_getirq(avr_, AVR_IOCTL_IOPORT_GETIRQ(SPI_SS_PORT), 0) + IOPORT_IRQ_DIRECTION_ALL;
      avr_irq_register_notify(ssDirection_, onSpiRegister_, this);
      avr_irq_register_notify(avr_iomem_getirq(avr_, SPCR_ADDRESS, nullptr, AVR_IOMEM_IRQ_ALL),
                              onSpiRegister_, this);
    }
  }

  const RuleRecord& rule(Rule which) const {
    return rules_[(uint8_t)which];
  }

  // From here on, the writes of EI Writes at 37E0-37FF keep latch-write:
  // those M1TestHarness/EiWriteList.h lists, the data driven, each over
  // within 20 us, 37E8 only in a run started with the plug said fitted, the
  // registers only with no drive selected - and none at the addresses
  // `takenOut` names, bit n for 37E0 + n (Rules.h, LatchWriteWatch). A
  // scenario step, "allow ei-writes [but <address>...]".
  void allowEiWrites(uint32_t takenOut) {
    latchWrites_.allowEiWrites(takenOut);
  }

  const LineRecord* line(const char* name) const {
    for (uint8_t i = 0; i < lineCount_; i++) {
      if (strcmp(lines_[i].pin->name, name) == 0) {
        return &lines_[i];
      }
    }
    return nullptr;
  }

  // How long the Mega fought the board on a line, in microseconds, the
  // fight going on now included.
  double fightUs(const LineRecord& record) const {
    const uint64_t running = record.since != 0 ? avr_->cycle - record.since : 0;
    return (double)(record.fightCycles + running) / CYCLES_PER_US;
  }

  // The rules judged once more, now: a step that asks about them sees a
  // stretch of a line driven high that is still going on.
  void judgeNow() {
    judgeAll_();
  }

  // The longest a DRAM row went without a cycle while TEST* was held, in
  // microseconds, the hold going on now included. A hold counts where its
  // refresh was armed, however short it was; the screens that take the bus
  // with the raw calls arm none, on purpose (docs/constraints.md, section
  // 5), and count only once they have made a sweep of refresh cycles. See
  // RefreshWatch.h.
  uint32_t longestRefreshGapUs() const {
    return (uint32_t)(refresh_.longestGap(avr_->cycle) / CYCLES_PER_US);
  }
  uint32_t longestHoldMs() const {
    return (uint32_t)(refresh_.longestHold(avr_->cycle) / CYCLES_PER_MS);
  }
  // RAS* alone, judged when it rises.
  uint32_t refreshCycles() const {
    return refresh_.refreshCycles();
  }
  uint32_t memoryCycles() const {
    return refresh_.memoryCycles();
  }
  // Holds with a sweep's worth of memory cycles and no sweep of refresh.
  uint32_t unrefreshedHolds() const {
    return refresh_.unrefreshedHolds();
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

  // Begins the trace of every line in `path` (LineTrace.h), with the lines
  // as they are now. False when the file cannot be written.
  bool startLineTrace(const std::string& path) {
    char states[BUS_LINE_COUNT];
    lineStates_(states);
    if (!lineTrace_.start(path.c_str(), avr_->cycle, states)) {
      return false;
    }
    hearEveryPortWrite_();
    return true;
  }

  void stopLineTrace() {
    lineTrace_.stop(avr_->cycle);
  }

  // A fault, a key or RESET changed the board's lines: the line trace has
  // them now, not at the firmware's next port write.
  void boardChanged() override {
    Bench::boardChanged();
    noteLines_("step", avr_->cycle, false);
  }

  // Each line the Mega fought the board on: its name, how often and for
  // how long in all, in microseconds.
  template <typename Each>
  void eachFight(Each each) const {
    for (uint8_t i = 0; i < lineCount_; i++) {
      if (lines_[i].fights != 0) {
        each(lines_[i].pin->name, (uint32_t)lines_[i].fights, fightUs(lines_[i]));
      }
    }
  }

  // What the monitors saw, as text for a report.
  std::string report() const {
    std::string text;
    char line[160];
    for (uint8_t i = 0; i < (uint8_t)Rule::COUNT; i++) {
      if (rules_[i].count == 0) {
        continue;
      }
      snprintf(line, sizeof(line), "  rule %s (section %s) broken %u time(s), first at %.3f ms",
               ruleName((Rule)i), ruleSection((Rule)i), (unsigned)rules_[i].count,
               (double)rules_[i].firstCycle / CYCLES_PER_MS);
      text += line;
      if (ruleHasAddress((Rule)i)) {
        snprintf(line, sizeof(line), ", address %04X", rules_[i].firstAddress);
        text += line;
      }
      text += "\n";
    }
    for (uint8_t i = 0; i < lineCount_; i++) {
      if (lines_[i].fights == 0) {
        continue;
      }
      snprintf(line, sizeof(line), "  %s: %u fight(s), %.1f us together%s\n", lines_[i].pin->name,
               (unsigned)lines_[i].fights, fightUs(lines_[i]),
               lines_[i].since != 0 ? ", one still going on" : "");
      text += line;
    }
    snprintf(line, sizeof(line),
             "  refresh: %u cycles (and %u memory cycles), longest gap of a row %u us, longest "
             "hold %u ms%s\n",
             (unsigned)refreshCycles(), (unsigned)memoryCycles(), (unsigned)longestRefreshGapUs(),
             (unsigned)longestHoldMs(), unrefreshedHolds() != 0 ? ", holds without refresh" : "");
    text += line;
    const uint32_t most = heapAndStackMost();
    if (most == RAM_NOT_MEASURED) {
      snprintf(line, sizeof(line), "  ram: nothing measured, the firmware has not run\n");
    } else if (most != RAM_UNKNOWN) {
      snprintf(line, sizeof(line),
               "  ram: heap and stack held %u bytes at most, %u bytes apart at the closest, "
               "stack down to %04X\n",
               (unsigned)most, (unsigned)closestHeapAndStack(), (unsigned)lowestStack());
    } else {
      snprintf(line, sizeof(line), "  ram: no ELF beside the image, stack down to %04X\n",
               (unsigned)lowestStack());
    }
    text += line;
    return text;
  }

 protected:
  void portChanged_(char port, bool direction) override {
    const BusView bus = judgeAll_();
    watchFights_();
    refresh_.note(bus, (avr_->data[TIMSK2_ADDRESS] & (1 << OCIE2A_BIT)) != 0, avr_->cycle);
    if (trace_.running()) {
      char levels[TRACE_LINES];
      traceLevels_(levels);
      trace_.note(pinTime_(), levels);
    }
    noteWrite_(port, direction);
  }

  // A write that changed nothing on the pins, heard while the line trace
  // runs: no monitor is asked, as when it is not heard.
  void portRewritten_(char port, bool direction) override {
    noteWrite_(port, direction);
  }

  // The interface's clock, the board's time or a Z80 moved a line: a fight
  // begins or ends then, not at the firmware's next port write.
  void boardChangedBySim_() override {
    watchOutputFights_();
    noteBoardLines_();
  }

  void logLineEnded_(const std::string& line) override {
    lineTrace_.logLine(line);
  }

 private:
  // Timer 2's registers, in the Mega's data space.
  static const uint16_t TCCR2A_ADDRESS = 0xB0;
  static const uint16_t TCCR2B_ADDRESS = 0xB1;
  static const uint16_t OCR2A_ADDRESS = 0xB3;
  // TIMSK2, and its bit that arms the refresh interrupt.
  static const uint16_t TIMSK2_ADDRESS = 0x70;
  static const uint8_t OCIE2A_BIT = 1;
  // The SPI's control register.
  static const uint16_t SPCR_ADDRESS = 0x4C;

  // The firmware wrote port B's direction or SPCR: pin-53-input with the
  // value written, and the other register as it is.
  static void onSpiRegister_(struct avr_irq_t* irq, uint32_t value, void* param) {
    MonitoredBench* bench = static_cast<MonitoredBench*>(param);
    const bool direction = irq == bench->ssDirection_;
    const uint8_t ddrB = direction ? (uint8_t)value : bench->ddr(SPI_SS_PORT);
    const uint8_t spcr = direction ? bench->avr_->data[SPCR_ADDRESS] : (uint8_t)value;
    bench->judge_(Rule::PIN_53_INPUT, slaveSelectInput(ddrB, spcr), 0);
  }

  // Every rule, with the ports as they are now.
  BusView judgeAll_() {
    PortState ports;
    for (uint8_t i = 0; i < MEGA_PORT_COUNT; i++) {
      ports.ddr[MEGA_PORTS[i] - 'A'] = ddr(MEGA_PORTS[i]);
      ports.latch[MEGA_PORTS[i] - 'A'] = latch(MEGA_PORTS[i]);
    }
    // TEST*, WR* and RAS* also as they are on the cable, where a fault can
    // hold each whatever the Mega's pin does: a WR* held low makes every
    // read at 37E0-37FF a write (Rules.h, latch-write).
    const bool testLineLow = lineLow_(testNet_);
    const bool wrLineLow = lineLow_(wrNet_);
    const bool rasLineLow = lineLow_(rasNet_);
    const BusView bus = busViewOf(ports, wrLineLow, rasLineLow);
    bool broken[(uint8_t)Rule::COUNT];
    judgeRules(ports, hasModelI(rig.target), testLineLow, wrLineLow, rasLineLow, broken);
    // latch-write whole, with what the scenario allows and what was written
    // before; the log is read only for a write to the printer latch.
    const bool printer = isLatchWrite(bus) && bus.address == EI_PRINTER;
    broken[(uint8_t)Rule::LATCH_WRITE] =
        latchWrites_.note(bus, avr_->cycle, printer && plugSaid_());
    broken[(uint8_t)Rule::SHARED_LINE_HIGH] = sharedLines_.note(ports, avr_->cycle);
    const TimerState timer = {avr_->data[TCCR2A_ADDRESS], avr_->data[TCCR2B_ADDRESS],
                              avr_->data[OCR2A_ADDRESS]};
    broken[(uint8_t)Rule::REFRESH_TIMER] = refreshTimerChanged(bus.testLow, timer);
    broken[(uint8_t)Rule::PIN_53_INPUT] =
        slaveSelectInput(ddr(SPI_SS_PORT), avr_->data[SPCR_ADDRESS]);
    for (uint8_t i = 0; i < (uint8_t)Rule::COUNT; i++) {
      judge_((Rule)i, broken[i], bus.address);
    }
    return bus;
  }

  // Whether a line of the cable is low, the Mega's own drive included.
  bool lineLow_(uint16_t net) const {
    return rig.board.level(net) == BoardSim::L0;
  }

  // Whether the run of EI Writes going on was started with the loopback
  // plug said fitted: the operator's answer, as the firmware logs it when
  // the run starts and before it takes the bus.
  bool plugSaid_() const {
    static const char START[] = "EI Writes: START plug=";
    const size_t at = log().rfind(START);
    return at != std::string::npos && log().compare(at + sizeof(START) - 1, 1, "1") == 0;
  }

  void addLine_(const BusLinePin& pin) {
    LineRecord& record = lines_[lineCount_++];
    record.pin = &pin;
    record.net = connectorNet_(pin);
    record.fights = 0;
    record.fightCycles = 0;
    record.since = 0;
    record.firstLog = 0;
  }

  // The traced lines as a probe on the cable sees them (Trace.h).
  void traceLevels_(char* levels) const {
    for (uint8_t i = 0; i < TRACE_LINES; i++) {
      const LineRecord* record = line(TRACE_LINE_NAMES[i]);
      const uint8_t mask = (uint8_t)(1 << record->pin->bit);
      const bool high = (latch(record->pin->port) & mask) != 0;
      if ((ddr(record->pin->port) & mask) != 0) {
        levels[i] = high ? '1' : '0';
        continue;
      }
      const BoardSim::Level level = rig.board.level(record->net);
      levels[i] = level == BoardSim::L0 ? '0' : (level == BoardSim::L1 || high) ? '1' : 'z';
    }
  }

  // Every line as the line trace writes it (LineTrace.h): what the Mega
  // does on it, and its level.
  void lineStates_(char* states) {
    for (uint8_t i = 0; i < lineCount_; i++) {
      const LineRecord& record = lines_[i];
      const uint8_t mask = (uint8_t)(1 << record.pin->bit);
      const bool high = (latch(record.pin->port) & mask) != 0;
      const BoardSim::Level level = rig.board.level(record.net);
      lineLevels_[i] = (uint8_t)level;
      if ((ddr(record.pin->port) & mask) != 0) {
        states[i] =
            high ? (level == BoardSim::L0 ? 'h' : 'H') : (level == BoardSim::L1 ? 'l' : 'L');
      } else if (high) {
        states[i] = level == BoardSim::L0 ? 'd' : 'u';
      } else {
        states[i] = level == BoardSim::L0 ? '0' : level == BoardSim::L1 ? '1' : 'z';
      }
    }
  }

  // A write of the firmware or of an interrupt handler to a port's latch or
  // direction, for the line trace. A register the handler wrote is a record
  // at the firmware's next write to it, even one that changes nothing: what
  // the firmware wrote is then known, though the lines do not show it.
  void noteWrite_(char port, bool direction) {
    if (!lineTrace_.running()) {
      return;
    }
    const bool handler = avr_->interrupts.running_ptr != 0;
    uint16_t& wrote = direction ? handlerWroteDdr_ : handlerWroteLatch_;
    const uint16_t bit = (uint16_t)(1u << (port - 'A'));
    const bool always = !handler && (wrote & bit) != 0;
    wrote = handler ? (uint16_t)(wrote | bit) : (uint16_t)(wrote & ~bit);
    // The register, PORTA or DDRA; in lower case for a handler.
    char who[8];
    snprintf(who, sizeof(who), "%s%c", direction ? "DDR" : "PORT", port);
    for (char* c = who; handler && *c != '\0'; c++) {
      *c = (char)tolower(*c);
    }
    noteLines_(who, pinCycle_(), always);
  }

  // The board moved lines by itself - behind an interface, at almost every
  // instruction: only a level can have changed, and the levels are looked
  // at first.
  void noteBoardLines_() {
    if (!lineTrace_.running()) {
      return;
    }
    for (uint8_t i = 0; i < lineCount_; i++) {
      if ((uint8_t)rig.board.level(lines_[i].net) != lineLevels_[i]) {
        noteLines_("board", avr_->cycle, false);
        return;
      }
    }
  }

  void noteLines_(const char* who, uint64_t cycle, bool always) {
    if (lineTrace_.running()) {
      char states[BUS_LINE_COUNT];
      lineStates_(states);
      lineTrace_.note(cycle, who, states, always);
    }
  }

  // When a pin changes: at the end of the instruction that writes its
  // port. simavr tells of the write while the instruction runs and counts
  // the instruction's cycles after it (sim_core.c), so its clock still
  // shows the cycle the instruction began in. An OUT takes one cycle; every
  // other instruction that can write a port - SBI, CBI, STS, ST, STD - two.
  // Without this the lines on the ports OUT cannot reach (H, J, L: MUX,
  // WR*, OUT*, TEST*) would be a cycle early against the others. In cycles,
  // and in the trace's units of 100 ps.
  uint64_t pinCycle_() const {
    const uint16_t opcode = (uint16_t)(avr_->flash[avr_->pc] | (avr_->flash[avr_->pc + 1] << 8));
    return avr_->cycle + ((opcode & 0xF800) == 0xB800 ? 1 : 2);
  }
  uint64_t pinTime_() const {
    return pinCycle_() * TRACE_UNITS_PER_CYCLE;
  }

  void judge_(Rule which, bool broken, uint16_t address) {
    RuleRecord& record = rules_[(uint8_t)which];
    if (broken && !record.broken) {
      if (record.count++ == 0) {
        record.firstCycle = avr_->cycle;
        record.firstAddress = address;
        record.firstLog = log().size();
      }
    }
    record.broken = broken;
  }

  // A fight is the Mega driving a line that the board drives the other way.
  // At a port write every line is looked at, and the lines whose Mega pin is
  // an output are kept: only an output can fight, and a pin is made one or
  // let go only by a port write.
  void watchFights_() {
    outputCount_ = 0;
    for (uint8_t i = 0; i < lineCount_; i++) {
      LineRecord& record = lines_[i];
      const bool output = (ddr(record.pin->port) & (1 << record.pin->bit)) != 0;
      if (output) {
        outputs_[outputCount_++] = i;
      }
      noteFight_(record, output && rig.board.contends(record.net));
    }
  }

  // When the board moved a line by itself - behind an interface, almost
  // every instruction - only those outputs.
  void watchOutputFights_() {
    for (uint8_t i = 0; i < outputCount_; i++) {
      LineRecord& record = lines_[outputs_[i]];
      noteFight_(record, rig.board.contends(record.net));
    }
  }

  void noteFight_(LineRecord& record, bool fighting) {
    if (fighting && record.since == 0) {
      if (record.fights++ == 0) {
        record.firstLog = log().size();
      }
      record.since = avr_->cycle != 0 ? avr_->cycle : 1;
    } else if (!fighting && record.since != 0) {
      record.fightCycles += avr_->cycle - record.since;
      record.since = 0;
    }
  }

  RuleRecord rules_[(uint8_t)Rule::COUNT];
  LineRecord lines_[BUS_LINE_COUNT];
  uint8_t lineCount_;
  uint16_t testNet_;  // the nets of TEST*, WR* and RAS*, whose levels rules judge
  uint16_t wrNet_;
  uint16_t rasNet_;
  uint8_t outputs_[BUS_LINE_COUNT];  // the lines whose Mega pin is an output
  uint8_t outputCount_;
  Trace trace_;
  LineTrace lineTrace_;
  uint8_t lineLevels_[BUS_LINE_COUNT];  // each line's level when lineStates_() last looked
  // The latches and the direction registers of the ports an interrupt
  // handler wrote since the firmware last wrote them, bit 0 port A.
  uint16_t handlerWroteLatch_ = 0;
  uint16_t handlerWroteDdr_ = 0;
  RefreshWatch refresh_;
  SharedLineWatch sharedLines_;
  LatchWriteWatch latchWrites_;       // and what "allow ei-writes" allows
  avr_irq_t* ssDirection_ = nullptr;  // port B's direction, as simavr tells it
};

}  // namespace SimBench

#endif  // SIM_MONITORS_H
