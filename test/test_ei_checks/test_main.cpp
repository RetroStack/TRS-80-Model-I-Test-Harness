// EiChecks.h on the model of the Expansion Interface that is generated from
// its netlist: what a healthy one shows, and what each of the faults the
// checks are there for does to them.
#include <stdint.h>
#include <unity.h>

#include "EiChecks.h"
#include "IntRise.h"
#include "PartLookup.h"
#include "boardsim/ProbeRun.h"

using BoardSim::EiIo;
using BoardSim::EiMachine;
using EiChecks::Clock;
using PartLookup::checkedPart;

void setUp() {}
void tearDown() {}

namespace {

Clock clockOf(EiMachine& machine) {
  EiIo<EiMachine> io(machine);
  Clock clock;
  EiChecks::checkClock(io, clock);
  return clock;
}

uint8_t ei(Probes::EiProbe probe) {
  return Probes::id(Probes::EI_CHECK, probe);
}

// A bus with nothing on it: a read returns what the harness's pull-ups make
// of the lines, INT* is never pulled low, and time passes.
struct NothingIo {
  NothingIo() : pulled(0xFF), now(0), writes(0) {}
  uint8_t read(uint16_t) {
    return pulled;
  }
  void write(uint16_t, uint8_t value) {
    pulled = value;  // the echo of the last byte written
    writes++;
  }
  void pull(uint8_t value) {
    pulled = value;
  }
  void pause(uint32_t ms) {
    now += ms;
  }
  uint32_t millis() const {
    return now;
  }
  bool intLow() {
    return false;
  }
  uint8_t pulled;
  uint32_t now;
  uint16_t writes;
};

// An io that only counts what is done at which address, in front of a
// healthy interface.
struct WatchedIo {
  explicit WatchedIo(EiMachine& machine) : io(machine), writesBelowRam(0), lowestWrite(0xFFFF) {}
  uint8_t read(uint16_t address) {
    return io.read(address);
  }
  void write(uint16_t address, uint8_t value) {
    if (address < 0x8000) {
      writesBelowRam++;
    }
    if (address < lowestWrite) {
      lowestWrite = address;
    }
    io.write(address, value);
  }
  void pull(uint8_t value) {
    io.pull(value);
  }
  void pause(uint32_t ms) {
    io.pause(ms);
  }
  uint32_t millis() const {
    return io.millis();
  }
  bool intLow() {
    return io.intLow();
  }
  EiIo<EiMachine> io;
  uint16_t writesBelowRam;
  uint16_t lowestWrite;
};

// A healthy interface alone on the cable, where only the Mega's pull-up
// raises INT*: after the read of 37E0 that lets it go, the line reads LOW
// for some microseconds yet.
struct SlowRiseIo {
  explicit SlowRiseIo(EiMachine& machine) : io(machine), sinceLetGo(1000000) {}
  uint8_t read(uint16_t address) {
    if (address == EiChecks::STATUS) {
      sinceLetGo = 0;
    }
    return io.read(address);
  }
  void write(uint16_t address, uint8_t value) {
    io.write(address, value);
  }
  void pull(uint8_t value) {
    io.pull(value);
  }
  void pause(uint32_t ms) {
    sinceLetGo += ms * 1000;
    io.pause(ms);
  }
  void pauseMicros(uint16_t us) {
    sinceLetGo += us;
  }
  uint32_t millis() const {
    return io.millis();
  }
  bool intLow() {
    return io.intLow() || sinceLetGo < 20;
  }
  EiIo<EiMachine> io;
  uint32_t sinceLetGo;
};

}  // namespace

// INT* read at once after the read that lets it go has not risen yet, and
// the check would say the interface never lets go. Read once it has had
// time to rise, it has; the count of a second is the same.
// The interface's clock latch as its netlist has it (docs/reference/
// expansion-interface.md, "Latch semantics"): the strobe of a read of 37E0
// holds the first flip-flop set, so a 40 Hz edge that falls during a read is
// lost, and the end of the read clears what was pending. Time in
// microseconds; a read takes two.
struct LatchIo {
  static const uint32_t READ_US = 2;
  static const uint32_t PERIOD_US = 25000;
  uint32_t now;
  uint32_t nextEdge;
  bool pending;

  void advance(uint32_t until) {
    while (nextEdge <= until) {
      pending = true;
      nextEdge += PERIOD_US;
    }
    now = until;
  }
  uint8_t read(uint16_t) {
    advance(now);
    const uint8_t value = pending ? EiChecks::CLOCK_BIT : 0;
    while (nextEdge < now + READ_US) {
      nextEdge += PERIOD_US;  // fell during the strobe: lost
    }
    now += READ_US;
    pending = false;
    return value;
  }
  void pull(uint8_t) {}
  void pause(uint32_t ms) {
    advance(now + ms * 1000);
  }
};

// A clock that runs is seen to set its bit, wherever its edges fall. Asked by
// reading 37E0 once a millisecond, an edge ten milliseconds in fell during
// the tenth read and was lost, and the next came after the 30 ms: a healthy
// clock failed, as the bench saw it fail once the firmware's timing moved.
void test_a_clock_edge_during_a_read_does_not_fail_a_running_clock() {
  for (uint32_t edge = 1; edge < LatchIo::PERIOD_US; edge += 7) {
    LatchIo io = {0, edge, false};
    TEST_ASSERT_TRUE_MESSAGE(EiChecks::setsAt(io, EiChecks::STATUS),
                             "a running clock must be seen to set its bit");
  }
  // The edge that the polling read lost: during the tenth read.
  LatchIo io = {0, 10 * 1000 + 9 * LatchIo::READ_US + 1, false};
  TEST_ASSERT_TRUE(EiChecks::setsAt(io, EiChecks::STATUS));
}

// A clock that has stopped is not seen to set it.
void test_a_stopped_clock_does_not_set_its_bit() {
  LatchIo io = {0, 0xFFFFFFF0u, false};
  TEST_ASSERT_FALSE(EiChecks::setsAt(io, EiChecks::STATUS));
}

void test_int_is_read_once_it_has_had_time_to_rise() {
  EiMachine soon;
  SlowRiseIo raw(soon);
  Clock tooSoon;
  EiChecks::checkClock(raw, tooSoon);
  TEST_ASSERT_FALSE(tooSoon.intReleased);

  EiMachine later;
  SlowRiseIo slow(later);
  IntRise::Settled<SlowRiseIo> settled = {slow};
  Clock clock;
  EiChecks::checkClock(settled, clock);
  TEST_ASSERT_TRUE(clock.intReleased);
  TEST_ASSERT_TRUE(clock.intFollows);
  TEST_ASSERT_UINT16_WITHIN(1, 40, clock.ticks);
}

// ---------------------------------------------------------------------------
// The healthy interface
// ---------------------------------------------------------------------------

void test_a_healthy_interface_passes_every_check_of_the_clock() {
  EiMachine machine;
  const Clock clock = clockOf(machine);
  TEST_ASSERT_TRUE(clock.clears);
  TEST_ASSERT_TRUE(clock.sets);
  TEST_ASSERT_TRUE(clock.mirror);
  TEST_ASSERT_TRUE(clock.keptAsked);
  TEST_ASSERT_TRUE(clock.kept);
  TEST_ASSERT_TRUE(clock.decoded);
  TEST_ASSERT_TRUE(clock.intFollows);
  TEST_ASSERT_TRUE(clock.intReleased);
  // 4 MHz through /2, /5, /100, /100: 40 Hz, from the netlist's own chips.
  TEST_ASSERT_UINT16_WITHIN(1, 40, clock.ticks);
  TEST_ASSERT_EQUAL(EiChecks::Rate::RIGHT, EiChecks::rateOf(clock.ticks));
  TEST_ASSERT_TRUE(EiChecks::passed(clock));
}

void test_the_checks_write_nothing_below_the_ram_and_fight_nobody() {
  EiMachine machine;
  machine.board.resetContentions();
  WatchedIo io(machine);
  Clock clock;
  EiChecks::checkClock(io, clock);
  Probes::Findings findings;
  findings.clear();
  for (uint8_t bank = 0; bank < EiChecks::BANKS; bank++) {
    EiChecks::Bank result;
    EiChecks::checkBank(io, bank, result, findings);
    TEST_ASSERT_TRUE(result.answers);
    TEST_ASSERT_EQUAL_HEX8(0x00, result.wrong);
  }
  EiChecks::statusAt(io, EiChecks::PRINTER);
  EiChecks::statusAt(io, EiChecks::FLOPPY);
  // Not one write cycle outside 8000-FFFF: 37E0-37FF is read only.
  TEST_ASSERT_EQUAL_UINT16(0, io.writesBelowRam);
  TEST_ASSERT_EQUAL_HEX16(0x8000, io.lowestWrite);
  // And the value put on the data lines between cycles meets no driver.
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

void test_a_healthy_interface_alone_fails_no_probe() {
  EiMachine machine(false);
  const Probes::Findings findings = BoardSim::runEiProbes(machine);
  TEST_ASSERT_TRUE(findings.failed.empty());
  // The bus check without what only a main board has, the clock, two banks.
  for (uint8_t probe = 0; probe < Probes::EI_CHECK_COUNT; probe++) {
    TEST_ASSERT_TRUE(findings.ran.has(Probes::id(Probes::EI_CHECK, probe)));
  }
  for (uint8_t bit = 8; bit < 24; bit++) {
    TEST_ASSERT_TRUE(findings.ran.has(Probes::id(Probes::DRAM_BIT, bit)));
  }
  TEST_ASSERT_TRUE(findings.ran.has(Probes::id(Probes::DATA_NOT_LOW, 7)));
  TEST_ASSERT_TRUE(findings.ran.has(Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_LOW)));
  TEST_ASSERT_FALSE(findings.ran.has(Probes::id(Probes::OTHER_LINE, Probes::SYS_RES_NOT_LOW)));
  TEST_ASSERT_FALSE(findings.ran.has(Probes::id(Probes::OTHER_LINE, Probes::INT_ACK_NOT_LOW)));
  TEST_ASSERT_FALSE(findings.ran.has(Probes::id(Probes::ROM_DRIVEN)));
  TEST_ASSERT_FALSE(findings.ran.has(Probes::id(Probes::DRAM_BIT, 0)));
}

void test_the_printer_status_is_four_driven_bits_and_no_printer_reads_the_four_high() {
  EiMachine machine;
  EiIo<EiMachine> io(machine);
  const EiChecks::Status printer = EiChecks::statusAt(io, EiChecks::PRINTER);
  TEST_ASSERT_EQUAL_HEX8(0xF0, printer.driven);
  TEST_ASSERT_EQUAL_HEX8(0xF0, printer.value & 0xF0);
}

// ---------------------------------------------------------------------------
// What cannot pass
// ---------------------------------------------------------------------------

void test_a_bus_with_nothing_on_it_passes_nothing() {
  NothingIo io;
  Clock clock;
  EiChecks::checkClock(io, clock);
  TEST_ASSERT_FALSE(clock.clears);  // the pull-ups read 1
  TEST_ASSERT_FALSE(clock.sets);    // the discharged line reads 0
  TEST_ASSERT_FALSE(clock.mirror);
  TEST_ASSERT_FALSE(clock.keptAsked);
  TEST_ASSERT_FALSE(clock.intFollows);
  TEST_ASSERT_EQUAL_UINT16(0, clock.ticks);
  TEST_ASSERT_EQUAL(EiChecks::Rate::NONE, EiChecks::rateOf(clock.ticks));
  TEST_ASSERT_FALSE(EiChecks::passed(clock));
  // INT* let go is what an empty cable shows too: it is not what passes.
  TEST_ASSERT_TRUE(clock.intReleased);
  TEST_ASSERT_EQUAL_UINT16(0, io.writes);

  // Nor does memory answer where a read is the echo of the last write.
  Probes::Findings findings;
  findings.clear();
  EiChecks::Bank bank;
  EiChecks::checkBank(io, 0, bank, findings);
  TEST_ASSERT_FALSE(bank.answers);
  TEST_ASSERT_TRUE(findings.ran.empty());
}

void test_what_the_count_says() {
  TEST_ASSERT_EQUAL(EiChecks::Rate::RIGHT, EiChecks::rateOf(38));
  TEST_ASSERT_EQUAL(EiChecks::Rate::RIGHT, EiChecks::rateOf(42));
  TEST_ASSERT_EQUAL(EiChecks::Rate::WRONG, EiChecks::rateOf(37));
  TEST_ASSERT_EQUAL(EiChecks::Rate::WRONG, EiChecks::rateOf(43));
  TEST_ASSERT_EQUAL(EiChecks::Rate::WRONG, EiChecks::rateOf(4));    // a decade too slow
  TEST_ASSERT_EQUAL(EiChecks::Rate::WRONG, EiChecks::rateOf(400));  // a decade too fast
  TEST_ASSERT_EQUAL(EiChecks::Rate::NONE, EiChecks::rateOf(0));
  TEST_ASSERT_EQUAL(EiChecks::Rate::ALWAYS, EiChecks::rateOf(1000));
}

// ---------------------------------------------------------------------------
// Faults
// ---------------------------------------------------------------------------

void test_a_dead_oscillator_stops_the_bit_and_the_interrupt() {
  EiMachine machine;
  machine.board.removePart(checkedPart(machine, "Z19"));
  const Clock clock = clockOf(machine);
  TEST_ASSERT_TRUE(clock.clears);  // the buffer still drives a 0
  TEST_ASSERT_FALSE(clock.sets);
  TEST_ASSERT_FALSE(clock.keptAsked);
  TEST_ASSERT_FALSE(clock.intFollows);
  TEST_ASSERT_TRUE(clock.intReleased);
  TEST_ASSERT_EQUAL(EiChecks::Rate::NONE, EiChecks::rateOf(clock.ticks));
}

void test_the_status_buffer_taken_out_shows_in_the_clocks_bit_and_not_on_int() {
  // Z49 puts the latch on D7. Without it the clock still asks on INT*, 40
  // times a second: that is what tells the buffer from the clock.
  EiMachine machine;
  machine.board.removePart(checkedPart(machine, "Z49"));
  const Clock clock = clockOf(machine);
  TEST_ASSERT_FALSE(clock.clears);
  TEST_ASSERT_FALSE(clock.sets);
  TEST_ASSERT_TRUE(clock.intFollows);
  TEST_ASSERT_TRUE(clock.intReleased);
  TEST_ASSERT_EQUAL(EiChecks::Rate::RIGHT, EiChecks::rateOf(clock.ticks));
}

void test_a_dead_interrupt_driver_shows_on_int_and_not_in_the_bit() {
  // Z34, open collector, pulls INT* low. Without it the bit comes and goes
  // as it should and the line never moves.
  EiMachine machine;
  machine.board.removePart(checkedPart(machine, "Z34"));
  const Clock clock = clockOf(machine);
  TEST_ASSERT_TRUE(clock.clears);
  TEST_ASSERT_TRUE(clock.sets);
  TEST_ASSERT_TRUE(clock.mirror);
  TEST_ASSERT_TRUE(clock.kept);
  TEST_ASSERT_FALSE(clock.intFollows);
  TEST_ASSERT_EQUAL(EiChecks::Rate::NONE, EiChecks::rateOf(clock.ticks));
}

void test_int_held_low_is_a_fault_of_the_line_and_not_of_the_bit() {
  // INT* shorted to ground on the connector. The bit comes, goes and is
  // kept as it should: what is wrong is that the line is never let go.
  EiMachine machine;
  machine.board.stickNet(machine.bus.netOfLine(BoardSim::BusLine::INT), BoardSim::L0);
  const Clock clock = clockOf(machine);
  TEST_ASSERT_TRUE(clock.clears);
  TEST_ASSERT_TRUE(clock.sets);
  TEST_ASSERT_TRUE(clock.mirror);
  TEST_ASSERT_TRUE(clock.keptAsked);
  TEST_ASSERT_TRUE(clock.kept);
  TEST_ASSERT_FALSE(clock.intReleased);
  TEST_ASSERT_EQUAL(EiChecks::Rate::ALWAYS, EiChecks::rateOf(clock.ticks));
}

void test_a_register_next_door_that_answers_the_clock_is_found() {
  // Z39 splits the block on A3 and A2. With its A2 input held low, a read
  // of 37E4 is a read of 37E0, and answers the clock.
  EiMachine machine;
  machine.board.faultPin(checkedPart(machine, "Z39"), 3, BoardSim::PinFault::STUCK_LOW);
  const Clock clock = clockOf(machine);
  TEST_ASSERT_TRUE(clock.clears);
  TEST_ASSERT_TRUE(clock.sets);
  TEST_ASSERT_TRUE(clock.keptAsked);
  TEST_ASSERT_FALSE(clock.kept);
}

// Z43, a 74LS30, is the NAND of A5-A10, A12 and A13 that selects 37E0-37FF.
// With one of its inputs held high, that line is not decoded: the read that
// has it low is a read of 37E0, and answers the clock. The reads next door
// differ in A2 and A3 only, and keep it.
void test_a_select_input_that_does_not_decode_its_line_is_found() {
  static const uint8_t INPUTS[] = {1, 2, 3, 4, 5, 6, 11, 12};
  for (uint8_t i = 0; i < sizeof(INPUTS); i++) {
    EiMachine machine;
    machine.board.faultPin(checkedPart(machine, "Z43"), INPUTS[i], BoardSim::PinFault::STUCK_HIGH);
    const Clock clock = clockOf(machine);
    TEST_ASSERT_TRUE_MESSAGE(clock.clears && clock.sets && clock.kept, "the clock itself");
    TEST_ASSERT_FALSE_MESSAGE(clock.decoded, "a line not decoded");
    TEST_ASSERT_FALSE(EiChecks::passed(clock));
  }
}

void test_a_divider_out_of_its_socket_is_no_clock_at_all() {
  EiMachine machine;
  machine.board.removePart(checkedPart(machine, "Z24"));  // the last /100
  const Clock clock = clockOf(machine);
  TEST_ASSERT_FALSE(clock.sets);
  TEST_ASSERT_EQUAL(EiChecks::Rate::NONE, EiChecks::rateOf(clock.ticks));
}

void test_a_ram_chip_out_of_its_socket_fails_its_bit_of_its_bank() {
  EiMachine machine;
  machine.board.removePart(checkedPart(machine, "Z13"));  // lower bank, bit 3
  machine.board.removePart(checkedPart(machine, "Z1"));   // upper bank, bit 7
  EiIo<EiMachine> io(machine);
  Probes::Findings findings;
  findings.clear();
  EiChecks::Bank lower;
  EiChecks::Bank upper;
  EiChecks::checkBank(io, 0, lower, findings);
  EiChecks::checkBank(io, 1, upper, findings);
  TEST_ASSERT_TRUE(lower.answers);
  TEST_ASSERT_EQUAL_HEX8(0x08, lower.wrong);
  TEST_ASSERT_TRUE(upper.answers);
  TEST_ASSERT_EQUAL_HEX8(0x80, upper.wrong);
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::DRAM_BIT, 8 + 3)));
  TEST_ASSERT_TRUE(findings.failed.has(Probes::id(Probes::DRAM_BIT, 16 + 7)));
  TEST_ASSERT_FALSE(findings.failed.has(Probes::id(Probes::DRAM_BIT, 8 + 7)));
}

void test_a_bank_with_no_chips_is_not_judged() {
  // An interface with 16K: the upper bank's sockets are empty.
  EiMachine machine;
  static const char* const upperChips[8] = {"Z1", "Z2", "Z3", "Z4", "Z5", "Z6", "Z7", "Z8"};
  for (uint8_t i = 0; i < 8; i++) {
    machine.board.removePart(checkedPart(machine, upperChips[i]));
  }
  EiIo<EiMachine> io(machine);
  Probes::Findings findings;
  findings.clear();
  EiChecks::Bank lower;
  EiChecks::Bank upper;
  EiChecks::checkBank(io, 0, lower, findings);
  EiChecks::checkBank(io, 1, upper, findings);
  TEST_ASSERT_TRUE(lower.answers);
  TEST_ASSERT_EQUAL_HEX8(0x00, lower.wrong);
  TEST_ASSERT_FALSE(upper.answers);
  for (uint8_t bit = 0; bit < 8; bit++) {
    TEST_ASSERT_TRUE(findings.ran.has(Probes::id(Probes::DRAM_BIT, (uint8_t)(8 + bit))));
    TEST_ASSERT_FALSE(findings.ran.has(Probes::id(Probes::DRAM_BIT, (uint8_t)(16 + bit))));
  }
  TEST_ASSERT_TRUE(findings.failed.empty());
}

void test_the_findings_are_the_probes_of_the_ledger() {
  Clock clock = {true, true, true, true, true, true, true, true, true, 40};
  Probes::Findings findings;
  findings.clear();
  EiChecks::note(clock, findings);
  TEST_ASSERT_TRUE(findings.failed.empty());
  for (uint8_t probe = 0; probe < Probes::EI_CHECK_COUNT; probe++) {
    TEST_ASSERT_TRUE(findings.ran.has(Probes::id(Probes::EI_CHECK, probe)));
  }

  // A bit that never came says nothing about what keeps it.
  clock.sets = false;
  clock.keptAsked = false;
  clock.kept = false;
  clock.decoded = false;
  clock.highLines = false;
  clock.ticks = 400;
  findings.clear();
  EiChecks::note(clock, findings);
  TEST_ASSERT_TRUE(findings.failed.has(ei(Probes::EI_TIMER_SETS)));
  TEST_ASSERT_TRUE(findings.failed.has(ei(Probes::EI_TIMER_RATE)));
  TEST_ASSERT_FALSE(findings.ran.has(ei(Probes::EI_TIMER_KEPT)));
  TEST_ASSERT_FALSE(findings.ran.has(ei(Probes::EI_TIMER_DECODED)));
  TEST_ASSERT_FALSE(findings.ran.has(ei(Probes::EI_TIMER_HIGH_LINES)));
  TEST_ASSERT_FALSE(findings.failed.has(ei(Probes::EI_TIMER_CLEARS)));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_clock_edge_during_a_read_does_not_fail_a_running_clock);
  RUN_TEST(test_a_stopped_clock_does_not_set_its_bit);
  RUN_TEST(test_int_is_read_once_it_has_had_time_to_rise);
  RUN_TEST(test_a_healthy_interface_passes_every_check_of_the_clock);
  RUN_TEST(test_the_checks_write_nothing_below_the_ram_and_fight_nobody);
  RUN_TEST(test_a_healthy_interface_alone_fails_no_probe);
  RUN_TEST(test_the_printer_status_is_four_driven_bits_and_no_printer_reads_the_four_high);
  RUN_TEST(test_a_bus_with_nothing_on_it_passes_nothing);
  RUN_TEST(test_what_the_count_says);
  RUN_TEST(test_a_dead_oscillator_stops_the_bit_and_the_interrupt);
  RUN_TEST(test_the_status_buffer_taken_out_shows_in_the_clocks_bit_and_not_on_int);
  RUN_TEST(test_a_dead_interrupt_driver_shows_on_int_and_not_in_the_bit);
  RUN_TEST(test_int_held_low_is_a_fault_of_the_line_and_not_of_the_bit);
  RUN_TEST(test_a_register_next_door_that_answers_the_clock_is_found);
  RUN_TEST(test_a_select_input_that_does_not_decode_its_line_is_found);
  RUN_TEST(test_a_divider_out_of_its_socket_is_no_clock_at_all);
  RUN_TEST(test_a_ram_chip_out_of_its_socket_fails_its_bit_of_its_bank);
  RUN_TEST(test_a_bank_with_no_chips_is_not_judged);
  RUN_TEST(test_the_findings_are_the_probes_of_the_ledger);
  return UNITY_END();
}
