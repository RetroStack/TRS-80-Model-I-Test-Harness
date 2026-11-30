// The bus check's line checks (M1TestHarness/BusLineCheck.h): the rule that
// calls a line stuck, and the checks run on the board model beside the copy
// the fault tables are computed from (probeBusLines(), boardsim/ProbeRun.h).
//
// The screen runs these templates on the Mega's pins. Here they run on the
// harness's pins of the model; for every fault of the Rev G and of an
// Expansion Interface alone they have to find what probeBusLines() finds.
// A difference means one of the two copies has drifted from the other, and
// the tables say something the bus check does not.
#include <stdint.h>
#include <stdio.h>
#include <unity.h>

#include <vector>

#include "BusLineCheck.h"
#include "ProbeEvidence.h"
#include "boardsim/FaultList.h"
#include "boardsim/ProbeRun.h"

void setUp() {}
void tearDown() {}

namespace {

// ---------------------------------------------------------------------------
// The rule, on pins that answer as they are told
// ---------------------------------------------------------------------------

// Pins whose every sample comes from a script: what the next samples of a
// line show, and how long has been waited.
struct ScriptedPins {
  const char* script;  // '1': the sample shows the fault, '0': it does not
  uint16_t at;
  uint32_t pausedMs;
  uint16_t samples;

  explicit ScriptedPins(const char* text) : script(text), at(0), pausedMs(0), samples(0) {}
  bool next() {
    samples++;
    const char c = script[at];
    if (script[at + 1] != '\0') {
      at++;  // the last answer repeats
    }
    return c == '1';
  }
  bool dataReadsHigh(uint8_t) {
    return next();
  }
  bool dataLowWhenDriven(uint8_t) {
    return false;
  }
  void floatDataBus() {}
  void pause(uint16_t ms) {
    pausedMs += ms;
  }
};

typedef BusLineCheck::Check<ScriptedPins> ScriptedCheck;

// ---------------------------------------------------------------------------
// The board model's pins
// ---------------------------------------------------------------------------

// ControlLine's order, as the model names the lines.
const BoardSim::BusLine LINE_OF[ControlLines::COUNT] = {
    BoardSim::BusLine::RAS, BoardSim::BusLine::MUX,     BoardSim::BusLine::CAS,
    BoardSim::BusLine::RD,  BoardSim::BusLine::WR,      BoardSim::BusLine::IN,
    BoardSim::BusLine::OUT, BoardSim::BusLine::SYS_RES, BoardSim::BusLine::INT_ACK,
    BoardSim::BusLine::INT, BoardSim::BusLine::TEST,    BoardSim::BusLine::WAIT,
};

// The harness's pins on the model, as MegaPins drives the Mega's: level
// before direction, direction before level, one line at a time.
struct ModelPins {
  explicit ModelPins(BoardSim::SimBus& simBus) : bus(simBus) {}

  bool dataReadsHigh(uint8_t line) {
    return ((bus.readDataBus() >> line) & 1) != 0;
  }
  bool addressReadsHigh(uint8_t line) {
    return ((bus.readAddressBus() >> line) & 1) != 0;
  }
  bool controlReadsHigh(uint8_t line) {
    return bus.readLine(LINE_OF[line]);
  }
  bool controlReadsLow(uint8_t line) {
    return !bus.readLine(LINE_OF[line]);
  }
  bool dataLowWhenDriven(uint8_t line) {
    const uint8_t mask = (uint8_t)(1 << line);
    bus.writeDataBus(mask);
    bus.configDataPins(mask);
    const bool low = (bus.readDataBus() & mask) == 0;
    floatDataBus();
    return low;
  }
  bool addressLowWhenDriven(uint8_t line) {
    const uint16_t mask = (uint16_t)(1U << line);
    bus.writeAddressBus(mask);
    bus.configAddressPins(mask);
    const bool low = (bus.readAddressBus() & mask) == 0;
    floatAddressBus();
    return low;
  }
  bool controlLowWhenDriven(uint8_t line) {
    bus.writeLine(LINE_OF[line], true);
    bus.configLine(LINE_OF[line], true);
    const bool low = !bus.readLine(LINE_OF[line]);
    release((ControlLine)line);
    return low;
  }
  void floatDataBus() {
    bus.configDataPins(0x00);
    bus.writeDataBus(0x00);
  }
  void floatAddressBus() {
    bus.configAddressPins(0x0000);
    bus.writeAddressBus(0x0000);
  }
  void release(ControlLine line) {
    bus.configLine(LINE_OF[(uint8_t)line], false);
    bus.writeLine(LINE_OF[(uint8_t)line], false);
  }
  void releaseBusControl() {
    for (uint8_t i = 0; i < ControlLines::BUS_CONTROL_COUNT; i++) {
      release((ControlLine)i);
    }
  }
  void releaseWithPullUp(ControlLine line, bool on) {
    release(line);
    if (on) {
      bus.writeLine(LINE_OF[(uint8_t)line], true);
    }
  }
  void releaseDrivenControlLines() {
    releaseBusControl();
    release(ControlLine::INT);
    release(ControlLine::WAIT);
  }
  void pause(uint16_t) {}

  BoardSim::SimBus& bus;
};

// What both copies note: the stuck-line probes and the lines the harness
// shares or only reads. TEST* at rest and SYS_RES* are asked by the screen
// before and after these checks, and are not here.
bool compared(uint8_t probe) {
  uint8_t index = 0;
  const Probes::Group group = Probes::groupOf(probe, index);
  switch (group) {
    case Probes::DATA_NOT_HIGH:
    case Probes::DATA_NOT_LOW:
    case Probes::ADDRESS_NOT_HIGH:
    case Probes::ADDRESS_NOT_LOW:
    case Probes::CONTROL_NOT_HIGH:
    case Probes::CONTROL_NOT_LOW:
      return true;
    case Probes::OTHER_LINE:
      return index == Probes::TEST_NOT_HIGH || index == Probes::INT_NOT_LOW ||
             index == Probes::WAIT_NOT_LOW || index == Probes::INT_ACK_NOT_LOW;
    default:
      return false;
  }
}

// TEST* as the screen asks it before it drives the line: read with the
// line's own pull-up (the Mega's where there is no main board), then driven
// LOW and read back.
enum class TestTaken : uint8_t { YES, LOW_AT_REST, STAYS_HIGH };

TestTaken takeTest(BoardSim::SimBus& bus, const Target::BusCheckPlan& plan) {
  bus.configLine(BoardSim::BusLine::TEST, false);
  bus.writeLine(BoardSim::BusLine::TEST, plan.sharedPullUps);
  if (!bus.readLine(BoardSim::BusLine::TEST)) {
    return TestTaken::LOW_AT_REST;
  }
  bus.writeLine(BoardSim::BusLine::TEST, false);
  bus.configLine(BoardSim::BusLine::TEST, true);
  return bus.readLine(BoardSim::BusLine::TEST) ? TestTaken::STAYS_HIGH : TestTaken::YES;
}

// The line checks of BusLineCheck.h on a machine, as the screen records them
// (BusCheckConsole::_recordEvidence).
Probes::Findings ofTheHeader(BoardSim::SimBus& bus, const Target::BusCheckPlan& plan,
                             bool intLowIsAFault) {
  Probes::Findings findings;
  findings.clear();
  bus.releaseBus();
  const TestTaken taken = takeTest(bus, plan);
  if (taken != TestTaken::YES) {
    // The run stops, and records what the screen's abort records
    // (BusCheckConsole::_abortBusTests).
    ProbeEvidence::ofTestAtRest(taken == TestTaken::LOW_AT_REST, findings);
    if (taken == TestTaken::STAYS_HIGH) {
      findings.note(Probes::id(Probes::OTHER_LINE, Probes::TEST_NOT_HIGH), false);
    }
    return findings;
  }
  ModelPins pins(bus);
  const BusLineCheck::StuckLines data = BusLineCheck::dataBus(pins);
  const BusLineCheck::StuckLines address = BusLineCheck::addressBus(pins);
  const BusLineCheck::ControlResult control = BusLineCheck::controlBus(pins, plan);
  const ProbeEvidence::BusCheck found = {
      (uint8_t)data.stuckHigh, (uint8_t)data.stuckLow,  address.stuckHigh,
      address.stuckLow,        control.lines.stuckHigh, control.lines.stuckLow,
      control.intLow,          control.intAckLow,       plan.judgeIntAck};
  ProbeEvidence::ofBusCheck(found, intLowIsAFault, findings);
  return findings;
}

// The copy the tables are computed from.
Probes::Findings ofTheTables(BoardSim::SimBus& bus, const Target::BusCheckPlan& plan,
                             bool interfaceAsks) {
  Probes::Findings findings;
  findings.clear();
  bus.releaseBus();
  BoardSim::probeBusLines(bus, findings, plan, interfaceAsks);
  return findings;
}

// The first probe the two disagree on, or -1.
int firstDifference(const Probes::Findings& a, const Probes::Findings& b) {
  for (uint8_t probe = 0; probe < Probes::COUNT; probe++) {
    if (compared(probe) &&
        (a.ran.has(probe) != b.ran.has(probe) || a.failed.has(probe) != b.failed.has(probe))) {
      return probe;
    }
  }
  return -1;
}

// Every fault of a machine, the two copies each on a fresh machine with it.
template <typename Machine>
void assertAgreeOnEveryFault(Target::Kind kind, bool intLowIsAFault, bool interfaceAsks) {
  const Target::BusCheckPlan plan = Target::busCheckPlan(kind);
  Machine first(false);
  const std::vector<BoardSim::Fault> faults = BoardSim::allFaults(first);
  TEST_ASSERT_TRUE(faults.size() > 100);
  uint16_t failing = 0;
  for (size_t index = 0; index < faults.size(); index++) {
    Machine forHeader(false);
    BoardSim::apply(forHeader, faults[index]);
    const Probes::Findings header = ofTheHeader(forHeader.bus, plan, intLowIsAFault);
    Machine forTables(false);
    BoardSim::apply(forTables, faults[index]);
    const Probes::Findings tables = ofTheTables(forTables.bus, plan, interfaceAsks);
    failing = (uint16_t)(failing + (header.failed.empty() ? 0 : 1));
    const int probe = firstDifference(header, tables);
    if (probe >= 0) {
      char board[24], part[24], value[24], what[24];
      BoardSim::describe(first, faults[index], board, part, value, what, sizeof(board));
      char message[128];
      snprintf(message, sizeof(message), "fault %u (%s %s %s): probe %d ran %d/%d failed %d/%d",
               (unsigned)index, board, part, what, probe, header.ran.has((uint8_t)probe),
               tables.ran.has((uint8_t)probe), header.failed.has((uint8_t)probe),
               tables.failed.has((uint8_t)probe));
      TEST_FAIL_MESSAGE(message);
    }
  }
  // The comparison is not empty: the bus check sees a good share of them.
  TEST_ASSERT_TRUE(failing > 50);
}

}  // namespace

// ---------------------------------------------------------------------------
// The rule
// ---------------------------------------------------------------------------

void test_a_line_that_shows_the_fault_every_time_is_stuck_after_every_sample() {
  ScriptedPins pins("1");
  ScriptedCheck check(pins);
  TEST_ASSERT_TRUE(check.isStuck(&ScriptedPins::dataReadsHigh, 0));
  TEST_ASSERT_EQUAL_UINT16(1 + BusLineCheck::CONFIRM_LOOPS, pins.samples);
  TEST_ASSERT_EQUAL_UINT32((uint32_t)BusLineCheck::CONFIRM_LOOPS * BusLineCheck::CONFIRM_MS,
                           pins.pausedMs);
}

void test_a_line_that_does_not_show_it_at_first_is_not_stuck_and_not_asked_again() {
  ScriptedPins pins("0");
  ScriptedCheck check(pins);
  TEST_ASSERT_FALSE(check.isStuck(&ScriptedPins::dataReadsHigh, 0));
  TEST_ASSERT_EQUAL_UINT16(1, pins.samples);
  TEST_ASSERT_EQUAL_UINT32(0, pins.pausedMs);
}

void test_one_clean_sample_among_the_confirmations_clears_the_line() {
  // A floating line: the fault on most samples, not on the one hundredth.
  char script[120];
  for (uint8_t i = 0; i < 100; i++) {
    script[i] = '1';
  }
  script[100] = '0';
  script[101] = '1';
  script[102] = '\0';
  ScriptedPins pins(script);
  ScriptedCheck check(pins);
  TEST_ASSERT_FALSE(check.isStuck(&ScriptedPins::dataReadsHigh, 0));
  TEST_ASSERT_EQUAL_UINT16(101, pins.samples);  // it stops at the clean one
}

void test_a_bus_is_let_go_and_settled_before_and_after_it_is_read() {
  ScriptedPins pins("0");
  ScriptedCheck check(pins);
  const BusLineCheck::StuckLines lines =
      check.bus(8, &ScriptedPins::floatDataBus, &ScriptedPins::dataReadsHigh,
                &ScriptedPins::dataLowWhenDriven);
  TEST_ASSERT_FALSE(lines.any());
  TEST_ASSERT_EQUAL_UINT32(2 * BusLineCheck::SETTLE_MS, pins.pausedMs);
  TEST_ASSERT_EQUAL_UINT16(8, pins.samples);  // each line read once for held high
}

// ---------------------------------------------------------------------------
// On the board model
// ---------------------------------------------------------------------------

void test_a_healthy_rev_g_has_no_stuck_line_and_both_copies_agree() {
  const Target::BusCheckPlan plan = Target::busCheckPlan(Target::Kind::MODEL_I);
  BoardSim::RevGMachine a(false);
  BoardSim::RevGMachine b(false);
  const Probes::Findings header = ofTheHeader(a.bus, plan, true);
  TEST_ASSERT_TRUE(header.failed.empty());
  TEST_ASSERT_TRUE(header.ran.has(Probes::id(Probes::DATA_NOT_LOW, 7)));
  TEST_ASSERT_EQUAL(-1, firstDifference(header, ofTheTables(b.bus, plan, false)));
}

void test_a_shorted_data_line_is_held_low_in_both_copies() {
  const Target::BusCheckPlan plan = Target::busCheckPlan(Target::Kind::MODEL_I);
  BoardSim::RevGMachine a(false);
  BoardSim::RevGMachine b(false);
  const BoardSim::Fault d3Low = {BoardSim::FaultKind::CONNECTOR_LOW, 26, 0, false};  // pin 26: D3
  BoardSim::apply(a, d3Low);
  BoardSim::apply(b, d3Low);
  const Probes::Findings header = ofTheHeader(a.bus, plan, true);
  TEST_ASSERT_TRUE(header.failed.has(Probes::id(Probes::DATA_NOT_LOW, 3)));
  TEST_ASSERT_EQUAL(-1, firstDifference(header, ofTheTables(b.bus, plan, false)));
}

void test_every_rev_g_fault_is_found_alike_by_both_copies() {
  assertAgreeOnEveryFault<BoardSim::RevGMachine>(Target::Kind::MODEL_I, true, false);
}

void test_every_fault_of_an_interface_alone_is_found_alike_by_both_copies() {
  assertAgreeOnEveryFault<BoardSim::EiMachine>(Target::Kind::EI_ALONE, false, true);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_line_that_shows_the_fault_every_time_is_stuck_after_every_sample);
  RUN_TEST(test_a_line_that_does_not_show_it_at_first_is_not_stuck_and_not_asked_again);
  RUN_TEST(test_one_clean_sample_among_the_confirmations_clears_the_line);
  RUN_TEST(test_a_bus_is_let_go_and_settled_before_and_after_it_is_read);
  RUN_TEST(test_a_healthy_rev_g_has_no_stuck_line_and_both_copies_agree);
  RUN_TEST(test_a_shorted_data_line_is_held_low_in_both_copies);
  RUN_TEST(test_every_rev_g_fault_is_found_alike_by_both_copies);
  RUN_TEST(test_every_fault_of_an_interface_alone_is_found_alike_by_both_copies);
  return UNITY_END();
}
