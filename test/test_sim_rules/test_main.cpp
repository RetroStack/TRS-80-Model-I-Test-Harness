// The simulated bench's binding rules (sim/Rules.h) and its pin table
// (sim/PinMap.h). Each rule is broken once and kept once, so that a rule
// that could never fire, or always fires, is noticed here and not by a
// scenario that passes. The pin table is tied to the board models' own map
// of the edge connector.
#include <boardsim/FaultList.h>
#include <boardsim/SimBus.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "PinMap.h"
#include "RefreshWatch.h"
#include "Rules.h"

using SimBench::PortState;
using SimBench::Rule;

void setUp(void) {}
void tearDown(void) {}

namespace {

void drive(PortState& ports, const char* name, bool high) {
  const SimBench::BusLinePin& line = *SimBench::busLine(name);
  ports.ddr[line.port - 'A'] |= (uint8_t)(1 << line.bit);
  if (high) {
    ports.latch[line.port - 'A'] |= (uint8_t)(1 << line.bit);
  } else {
    ports.latch[line.port - 'A'] &= (uint8_t)~(1 << line.bit);
  }
}

void driveAddress(PortState& ports, uint16_t address) {
  for (uint8_t bit = 0; bit < 16; bit++) {
    drive(ports, SimBench::addressLine(bit).name, ((address >> bit) & 1) != 0);
  }
}

void driveData(PortState& ports, uint8_t value) {
  for (uint8_t bit = 0; bit < 8; bit++) {
    drive(ports, SimBench::dataLine(bit).name, ((value >> bit) & 1) != 0);
  }
}

// The harness holding the bus: TEST* low, the strobes high.
PortState holding() {
  PortState ports;
  drive(ports, "TEST*", false);
  static const char* const strobes[] = {"RAS*", "CAS*", "RD*", "WR*", "IN*", "OUT*"};
  for (size_t i = 0; i < sizeof(strobes) / sizeof(strobes[0]); i++) {
    drive(ports, strobes[i], true);
  }
  drive(ports, "MUX", false);
  return ports;
}

bool breaks(const PortState& ports, Rule rule, bool modelI = true) {
  bool broken[(uint8_t)Rule::COUNT];
  SimBench::judgeRules(ports, modelI, broken);
  return broken[(uint8_t)rule];
}

}  // namespace

void test_a_held_bus_breaks_no_rule(void) {
  PortState ports = holding();
  driveAddress(ports, 0x4000);
  driveData(ports, 0x55);
  for (uint8_t rule = 0; rule < (uint8_t)Rule::COUNT; rule++) {
    TEST_ASSERT_FALSE_MESSAGE(breaks(ports, (Rule)rule), SimBench::ruleName((Rule)rule));
  }
}

void test_a_write_cycle_at_the_interface_latches_breaks_latch_write(void) {
  PortState ports = holding();
  driveAddress(ports, 0x37E0);
  drive(ports, "RAS*", false);
  drive(ports, "WR*", false);
  TEST_ASSERT_TRUE(breaks(ports, Rule::LATCH_WRITE));
  driveAddress(ports, 0x37FF);
  TEST_ASSERT_TRUE(breaks(ports, Rule::LATCH_WRITE));
}

void test_a_write_below_the_latches_or_a_read_at_them_keeps_latch_write(void) {
  PortState ports = holding();
  driveAddress(ports, 0x37DF);
  drive(ports, "RAS*", false);
  drive(ports, "WR*", false);
  TEST_ASSERT_FALSE(breaks(ports, Rule::LATCH_WRITE));
  driveAddress(ports, 0x37E0);
  drive(ports, "WR*", true);
  drive(ports, "RD*", false);
  TEST_ASSERT_FALSE(breaks(ports, Rule::LATCH_WRITE));
}

void test_data_driven_into_the_keyboard_with_ras_low_breaks_keyboard_data(void) {
  PortState ports = holding();
  driveAddress(ports, 0x3801);
  driveData(ports, 0x00);
  drive(ports, "RAS*", false);
  TEST_ASSERT_TRUE(breaks(ports, Rule::KEYBOARD_DATA));
}

void test_data_driven_at_the_keyboard_with_ras_high_keeps_keyboard_data(void) {
  PortState ports = holding();
  driveAddress(ports, 0x3801);
  driveData(ports, 0x00);
  TEST_ASSERT_FALSE(breaks(ports, Rule::KEYBOARD_DATA));
  drive(ports, "RAS*", false);
  driveAddress(ports, 0x3C00);  // video RAM, past the keyboard
  TEST_ASSERT_FALSE(breaks(ports, Rule::KEYBOARD_DATA));
}

void test_an_address_driven_without_test_breaks_bus_without_test(void) {
  PortState ports;
  driveAddress(ports, 0x0000);
  TEST_ASSERT_TRUE(breaks(ports, Rule::BUS_WITHOUT_TEST));
  PortState strobe;
  drive(strobe, "RD*", true);
  TEST_ASSERT_TRUE(breaks(strobe, Rule::BUS_WITHOUT_TEST));
}

void test_bus_without_test_needs_a_model_i_and_a_released_test(void) {
  PortState ports;
  driveAddress(ports, 0x0000);
  TEST_ASSERT_FALSE(breaks(ports, Rule::BUS_WITHOUT_TEST, false));
  drive(ports, "TEST*", false);
  TEST_ASSERT_FALSE(breaks(ports, Rule::BUS_WITHOUT_TEST));
  drive(ports, "TEST*", true);  // driven, but high: not held
  TEST_ASSERT_TRUE(breaks(ports, Rule::BUS_WITHOUT_TEST));
}

void test_both_relay_pins_outputs_break_both_relays_and_one_keeps_it(void) {
  PortState ports;
  ports.ddr[SimBench::RELAY_PORT - 'A'] = 0x40;
  TEST_ASSERT_FALSE(breaks(ports, Rule::BOTH_RELAYS));
  ports.ddr[SimBench::RELAY_PORT - 'A'] = 0xC0;
  TEST_ASSERT_TRUE(breaks(ports, Rule::BOTH_RELAYS));
}

void test_mega_pin_17_as_an_output_breaks_pin_17_driven(void) {
  PortState ports;
  ports.latch[SimBench::EDGE_PIN_39.port - 'A'] = 0xFF;  // the pull-up alone
  TEST_ASSERT_FALSE(breaks(ports, Rule::PIN_17_DRIVEN));
  ports.ddr[SimBench::EDGE_PIN_39.port - 'A'] = (uint8_t)(1 << SimBench::EDGE_PIN_39.bit);
  TEST_ASSERT_TRUE(breaks(ports, Rule::PIN_17_DRIVEN));
}

void test_sys_res_as_an_output_breaks_sys_res_driven(void) {
  PortState ports = holding();
  TEST_ASSERT_FALSE(breaks(ports, Rule::SYS_RES_DRIVEN));
  drive(ports, "SYS_RES*", true);
  TEST_ASSERT_TRUE(breaks(ports, Rule::SYS_RES_DRIVEN));
}

void test_the_pin_table_has_each_port_bit_and_connector_pin_once(void) {
  for (uint8_t i = 0; i < SimBench::BUS_LINE_COUNT; i++) {
    for (uint8_t j = (uint8_t)(i + 1); j < SimBench::BUS_LINE_COUNT; j++) {
      const SimBench::BusLinePin& a = SimBench::BUS_LINES[i];
      const SimBench::BusLinePin& b = SimBench::BUS_LINES[j];
      TEST_ASSERT_FALSE_MESSAGE(a.port == b.port && a.bit == b.bit, a.name);
      TEST_ASSERT_NOT_EQUAL_MESSAGE(a.connectorPin, b.connectorPin, a.name);
      TEST_ASSERT_NOT_EQUAL_MESSAGE(0, strcmp(a.name, b.name), a.name);
    }
  }
}

void test_the_address_and_data_lines_stand_in_bit_order(void) {
  char name[4];
  for (uint8_t bit = 0; bit < 16; bit++) {
    snprintf(name, sizeof(name), "A%u", bit);
    TEST_ASSERT_EQUAL_STRING(name, SimBench::addressLine(bit).name);
  }
  for (uint8_t bit = 0; bit < 8; bit++) {
    snprintf(name, sizeof(name), "D%u", bit);
    TEST_ASSERT_EQUAL_STRING(name, SimBench::dataLine(bit).name);
  }
}

// The board models' map of the connector (SimBus.h, FaultList.h) says the
// same. The models' fault list spells two lines as the netlists do, INTAK*
// and SYSRES*, until the regeneration that renames them.
void test_the_pin_table_agrees_with_the_board_models(void) {
  using BoardSim::BusLine;
  using BoardSim::SimBus;
  for (uint8_t bit = 0; bit < 16; bit++) {
    TEST_ASSERT_EQUAL_UINT8(SimBus::pinOfAddress(bit), SimBench::addressLine(bit).connectorPin);
  }
  for (uint8_t bit = 0; bit < 8; bit++) {
    TEST_ASSERT_EQUAL_UINT8(SimBus::pinOfData(bit), SimBench::dataLine(bit).connectorPin);
  }
  static const struct {
    const char* name;
    BusLine line;
  } lines[] = {
      {"RAS*", BusLine::RAS}, {"CAS*", BusLine::CAS},         {"MUX", BusLine::MUX},
      {"RD*", BusLine::RD},   {"WR*", BusLine::WR},           {"IN*", BusLine::IN},
      {"OUT*", BusLine::OUT}, {"TEST*", BusLine::TEST},       {"WAIT*", BusLine::WAIT},
      {"INT*", BusLine::INT}, {"INT_ACK*", BusLine::INT_ACK}, {"SYS_RES*", BusLine::SYS_RES}};
  for (size_t i = 0; i < sizeof(lines) / sizeof(lines[0]); i++) {
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(SimBus::pinOfLine(lines[i].line),
                                    SimBench::busLine(lines[i].name)->connectorPin, lines[i].name);
  }
  for (uint8_t i = 0; i < SimBench::BUS_LINE_COUNT; i++) {
    const SimBench::BusLinePin& line = SimBench::BUS_LINES[i];
    const char* model = BoardSim::connectorSignal(line.connectorPin);
    const char* expected = strcmp(line.name, "INT_ACK*") == 0   ? "INTAK*"
                           : strcmp(line.name, "SYS_RES*") == 0 ? "SYSRES*"
                                                                : line.name;
    TEST_ASSERT_EQUAL_STRING_MESSAGE(expected, model, line.name);
  }
}

namespace {

// A held bus, as RefreshWatch sees it: TEST* low, the row on the address
// lines, and the strobes as a cycle sets them.
SimBench::BusView bus(bool rasLow, bool rdLow = false, bool casLow = false, uint8_t row = 0) {
  SimBench::BusView view;
  view.address = row;
  view.addressDriven = true;
  view.dataDriven = false;
  view.strobesDriven = true;
  view.rasLow = rasLow;
  view.casLow = casLow;
  view.rdLow = rdLow;
  view.wrLow = false;
  view.testLow = true;
  return view;
}

SimBench::BusView released() {
  SimBench::BusView view = bus(false);
  view.testLow = false;
  return view;
}

// A refresh cycle of `row` at `at`: RAS* alone.
void refresh(SimBench::RefreshWatch& watch, uint8_t row, uint64_t at) {
  watch.note(bus(true, false, false, row), at);
  watch.note(bus(false, false, false, row), at + 1);
}

// A read as the library makes it: RAS* first, RD* and CAS* after it.
void read(SimBench::RefreshWatch& watch, uint8_t row, uint64_t at) {
  watch.note(bus(true, false, false, row), at);
  watch.note(bus(true, true, false, row), at + 1);
  watch.note(bus(true, true, true, row), at + 2);
  watch.note(bus(false, false, false, row), at + 3);
}

}  // namespace

void test_a_cycle_is_a_refresh_only_when_ras_rises_with_nothing_else_low(void) {
  SimBench::RefreshWatch watch;
  watch.note(released(), 0);
  watch.note(bus(false), 1);
  read(watch, 5, 10);
  TEST_ASSERT_EQUAL_UINT32(0, watch.refreshCycles());
  TEST_ASSERT_EQUAL_UINT32(1, watch.memoryCycles());
  refresh(watch, 6, 20);
  TEST_ASSERT_EQUAL_UINT32(1, watch.refreshCycles());
  TEST_ASSERT_EQUAL_UINT32(1, watch.memoryCycles());
}

void test_a_hold_of_reads_without_refresh_is_counted(void) {
  SimBench::RefreshWatch watch;
  watch.note(released(), 0);
  watch.note(bus(false), 1);
  for (uint16_t i = 0; i < 200; i++) {
    read(watch, (uint8_t)(i & 127), 10 + 10 * (uint64_t)i);
  }
  watch.note(released(), 5000);
  TEST_ASSERT_EQUAL_UINT32(1, watch.unrefreshedHolds());
  TEST_ASSERT_EQUAL_UINT64(0, watch.longestGap(5000));
}

void test_a_short_raw_hold_says_nothing(void) {
  SimBench::RefreshWatch watch;
  watch.note(released(), 0);
  watch.note(bus(false), 1);
  for (uint16_t i = 0; i < 20; i++) {
    read(watch, (uint8_t)i, 10 + 10 * (uint64_t)i);
  }
  watch.note(released(), 500);
  TEST_ASSERT_EQUAL_UINT32(0, watch.unrefreshedHolds());
}

void test_the_longest_gap_of_a_row_is_measured_in_a_refreshed_hold(void) {
  SimBench::RefreshWatch watch;
  watch.note(released(), 0);
  watch.note(bus(false), 100);
  // Two sweeps of the rows, 10 apart; row 7 is skipped once in the second.
  uint64_t at = 100;
  for (uint16_t n = 0; n < 256; n++) {
    at += 10;
    if (n != 128 + 7) {
      refresh(watch, (uint8_t)(n & 127), at);
    }
  }
  TEST_ASSERT_EQUAL_UINT32(255, watch.refreshCycles());
  // The hold is still going on: row 7 has gone from its first refresh
  // until now, and that counts already.
  const uint64_t row7 = 100 + 10 * 8;
  TEST_ASSERT_EQUAL_UINT64(at + 50 - row7, watch.longestGap(at + 50));
  watch.note(released(), at + 50);
  TEST_ASSERT_EQUAL_UINT64(at + 50 - row7, watch.longestGap(at + 1000));
  TEST_ASSERT_EQUAL_UINT32(0, watch.unrefreshedHolds());
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_a_held_bus_breaks_no_rule);
  RUN_TEST(test_a_write_cycle_at_the_interface_latches_breaks_latch_write);
  RUN_TEST(test_a_write_below_the_latches_or_a_read_at_them_keeps_latch_write);
  RUN_TEST(test_data_driven_into_the_keyboard_with_ras_low_breaks_keyboard_data);
  RUN_TEST(test_data_driven_at_the_keyboard_with_ras_high_keeps_keyboard_data);
  RUN_TEST(test_an_address_driven_without_test_breaks_bus_without_test);
  RUN_TEST(test_bus_without_test_needs_a_model_i_and_a_released_test);
  RUN_TEST(test_both_relay_pins_outputs_break_both_relays_and_one_keeps_it);
  RUN_TEST(test_mega_pin_17_as_an_output_breaks_pin_17_driven);
  RUN_TEST(test_sys_res_as_an_output_breaks_sys_res_driven);
  RUN_TEST(test_the_pin_table_has_each_port_bit_and_connector_pin_once);
  RUN_TEST(test_the_address_and_data_lines_stand_in_bit_order);
  RUN_TEST(test_the_pin_table_agrees_with_the_board_models);
  RUN_TEST(test_a_cycle_is_a_refresh_only_when_ras_rises_with_nothing_else_low);
  RUN_TEST(test_a_hold_of_reads_without_refresh_is_counted);
  RUN_TEST(test_a_short_raw_hold_says_nothing);
  RUN_TEST(test_the_longest_gap_of_a_row_is_measured_in_a_refreshed_hold);
  return UNITY_END();
}
