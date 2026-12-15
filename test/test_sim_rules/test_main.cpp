// The simulated bench's binding rules (sim/Rules.h) and its pin table
// (sim/PinMap.h). Each rule is broken once and kept once, so that a rule
// that could never fire, or always fires, is noticed here and not by a
// scenario that passes. The pin table is tied to the board models' own map
// of the edge connector.
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "PinMap.h"
#include "RefreshWatch.h"
#include "Rules.h"
#include "boardsim/FaultList.h"
#include "boardsim/SimBus.h"

using SimBench::CYCLES_PER_US;
using SimBench::PortState;
using SimBench::Rule;

void setUp() {}
void tearDown() {}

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

// `testLineLow`: the level of TEST* on the cable; as the harness drives it
// unless a fault holds it. `wrLineLow`, `rasLineLow`: WR* and RAS* held low
// on the cable, whatever the harness drives.
bool breaks(const PortState& ports, Rule rule, bool modelI = true, bool testLineLow = true,
            bool wrLineLow = false, bool rasLineLow = false) {
  bool broken[(uint8_t)Rule::COUNT];
  SimBench::judgeRules(ports, modelI, testLineLow, wrLineLow, rasLineLow, broken);
  return broken[(uint8_t)rule];
}

}  // namespace

void test_a_held_bus_breaks_no_rule() {
  PortState ports = holding();
  driveAddress(ports, 0x4000);
  driveData(ports, 0x55);
  for (uint8_t rule = 0; rule < (uint8_t)Rule::COUNT; rule++) {
    TEST_ASSERT_FALSE_MESSAGE(breaks(ports, (Rule)rule), SimBench::ruleName((Rule)rule));
  }
}

void test_a_write_cycle_at_the_interface_latches_breaks_latch_write() {
  PortState ports = holding();
  driveAddress(ports, 0x37E0);
  drive(ports, "RAS*", false);
  drive(ports, "WR*", false);
  TEST_ASSERT_TRUE(breaks(ports, Rule::LATCH_WRITE));
  driveAddress(ports, 0x37FF);
  TEST_ASSERT_TRUE(breaks(ports, Rule::LATCH_WRITE));
}

void test_a_write_below_the_latches_or_a_read_at_them_keeps_latch_write() {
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

// The interface gates its write strobes with WR* and RAS* as they are on the
// cable (constraints, section 14): with WR* held low there - a short to
// ground - a read the harness makes at the latches is a write, though the
// harness drives WR* high. Not below them, where nothing is latched.
void test_a_read_at_the_latches_with_wr_held_low_on_the_cable_breaks_latch_write() {
  PortState ports = holding();
  driveAddress(ports, 0x37EC);
  drive(ports, "RAS*", false);
  drive(ports, "RD*", false);
  TEST_ASSERT_FALSE(breaks(ports, Rule::LATCH_WRITE));
  TEST_ASSERT_TRUE(breaks(ports, Rule::LATCH_WRITE, true, true, true));
  driveAddress(ports, 0x3C00);
  TEST_ASSERT_FALSE(breaks(ports, Rule::LATCH_WRITE, true, true, true));
  // RAS* high, the address alone at the latches: the interface decodes only
  // while RAS* is low.
  driveAddress(ports, 0x37E0);
  drive(ports, "RAS*", true);
  TEST_ASSERT_FALSE(breaks(ports, Rule::LATCH_WRITE, true, true, true));
  // And RAS* held low on the cable instead, while the harness drives it high.
  TEST_ASSERT_TRUE(breaks(ports, Rule::LATCH_WRITE, true, true, true, true));
  drive(ports, "WR*", false);
  TEST_ASSERT_TRUE(breaks(ports, Rule::LATCH_WRITE, true, true, false, true));
  // A scenario of EI Writes does not let it pass: a read drives no data.
  PortState read = holding();
  driveAddress(read, 0x37E0);
  drive(read, "RAS*", false);
  drive(read, "RD*", false);
  SimBench::LatchWriteWatch watch;
  watch.allowEiWrites(0);
  TEST_ASSERT_FALSE(watch.note(SimBench::busViewOf(read), 1000, true));
  TEST_ASSERT_TRUE(watch.note(SimBench::busViewOf(read, true), 1000 + CYCLES_PER_US, true));
}

// What the lines are does not change what the harness drives: the refresh
// counts a cycle by the harness's own strobes (RefreshWatch.h), and a RAS*
// cycle with WR* held low is still a refresh of its row.
void test_the_lines_held_low_leave_what_the_harness_drives_as_it_is() {
  PortState ports = holding();
  const SimBench::BusView view = SimBench::busViewOf(ports, true, true);
  TEST_ASSERT_FALSE(view.wrLow);
  TEST_ASSERT_FALSE(view.rasLow);
  TEST_ASSERT_TRUE(view.wrLineLow);
  TEST_ASSERT_TRUE(view.rasLineLow);
  drive(ports, "WR*", false);
  TEST_ASSERT_TRUE(SimBench::busViewOf(ports).wrLineLow);
}

namespace {

// One write cycle at the latches, as EI Writes makes it: the address and
// the data driven, RAS* and WR* low for 2 us, then WR* high again. Whether
// `watch` found latch-write broken while it was on. `plugSaid`: the run of
// EI Writes going on was started with the loopback plug said fitted.
bool writeBreaks(SimBench::LatchWriteWatch& watch, uint16_t address, uint8_t value,
                 bool plugSaid = true, bool dataDriven = true) {
  static uint64_t now = 1000;
  PortState ports = holding();
  driveAddress(ports, address);
  if (dataDriven) {
    driveData(ports, value);
  }
  drive(ports, "RAS*", false);
  drive(ports, "WR*", false);
  now += CYCLES_PER_US * 10;
  const bool broken = watch.note(SimBench::busViewOf(ports), now, plugSaid);
  drive(ports, "WR*", true);
  drive(ports, "RAS*", true);
  now += CYCLES_PER_US * 2;
  watch.note(SimBench::busViewOf(ports), now, plugSaid);
  return broken;
}

// The same, on its own: the scenario allows EI Writes, the plug said fitted,
// no drive selected.
bool eiWriteBreaks(uint16_t address, uint8_t value, bool dataDriven = true) {
  SimBench::LatchWriteWatch watch;
  watch.allowEiWrites(0);
  return writeBreaks(watch, address, value, true, dataDriven);
}

// "allow ei-writes but <address>...": bit n stands for 37E0 + n.
uint32_t takenOut(uint16_t address) {
  return (uint32_t)1 << (address - 0x37E0);
}

}  // namespace

// What EI Writes writes keeps the rule once the scenario allows it, and
// nothing else: not a command but Force Interrupt, not a sector number past
// 1F (a doubler's density, side or precompensation), not a mirror, not two
// drives at once, not a write without its data.
void test_the_writes_of_ei_writes_keep_latch_write_and_nothing_else_does() {
  TEST_ASSERT_FALSE(eiWriteBreaks(0x37EC, 0xD0));
  TEST_ASSERT_TRUE(eiWriteBreaks(0x37EC, 0xF4));  // Write Track
  TEST_ASSERT_TRUE(eiWriteBreaks(0x37EC, 0x00));  // Restore
  TEST_ASSERT_FALSE(eiWriteBreaks(0x37EE, 0x1F));
  TEST_ASSERT_TRUE(eiWriteBreaks(0x37EE, 0x20));
  TEST_ASSERT_TRUE(eiWriteBreaks(0x37EE, 0x80));
  TEST_ASSERT_FALSE(eiWriteBreaks(0x37ED, 0xA5));
  TEST_ASSERT_FALSE(eiWriteBreaks(0x37EF, 0x5A));
  TEST_ASSERT_FALSE(eiWriteBreaks(0x37E0, 0x04));
  TEST_ASSERT_TRUE(eiWriteBreaks(0x37E0, 0x03));  // two drives
  TEST_ASSERT_TRUE(eiWriteBreaks(0x37E0, 0x10));
  TEST_ASSERT_FALSE(eiWriteBreaks(0x37E4, 0x00));
  TEST_ASSERT_TRUE(eiWriteBreaks(0x37E4, 0x01));  // the cassette relay
  TEST_ASSERT_FALSE(eiWriteBreaks(0x37E8, 0x0F));
  TEST_ASSERT_TRUE(eiWriteBreaks(0x37E8, 0x10));
  TEST_ASSERT_TRUE(eiWriteBreaks(0x37E1, 0x00));  // mirrors
  TEST_ASSERT_TRUE(eiWriteBreaks(0x37F0, 0x00));
  TEST_ASSERT_TRUE(eiWriteBreaks(0x37FC, 0xD0));
  TEST_ASSERT_TRUE(eiWriteBreaks(0x37ED, 0x00, false));  // the data not driven
}

// Without "allow ei-writes" every write there breaks the rule, the values of
// the list among them.
void test_without_the_scenario_allowing_them_the_listed_writes_break_latch_write() {
  PortState ports = holding();
  driveAddress(ports, 0x37EC);
  driveData(ports, 0xD0);
  drive(ports, "RAS*", false);
  drive(ports, "WR*", false);
  TEST_ASSERT_TRUE(breaks(ports, Rule::LATCH_WRITE));
  SimBench::LatchWriteWatch watch;
  TEST_ASSERT_TRUE(writeBreaks(watch, 0x37EC, 0xD0));
  TEST_ASSERT_TRUE(writeBreaks(watch, 0x37E0, 0x00));
}

// Every write to 37E8 strobes the printer: EI Writes makes one only in a run
// started with the loopback plug said fitted (constraints, section 14).
void test_a_printer_write_breaks_latch_write_unless_the_plug_was_said_fitted() {
  SimBench::LatchWriteWatch watch;
  watch.allowEiWrites(0);
  TEST_ASSERT_TRUE(writeBreaks(watch, 0x37E8, 0x0F, false));
  TEST_ASSERT_TRUE(writeBreaks(watch, 0x37E8, 0x00, false));
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37E8, 0x0F, true));
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37E8, 0x00, true));
  // The plug said or not, the other latches as the list has them.
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37E0, 0x00, false));
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37ED, 0x5A, false));
}

// What keeps a write to the controller's registers harmless is that no drive
// is selected (constraints, section 14): the watch keeps what was last
// written to 37E0, and a write to 37ED-37EF while a drive bit stands there
// breaks the rule. Force Interrupt stays allowed: it stops the controller.
void test_a_register_write_with_a_drive_selected_breaks_latch_write() {
  SimBench::LatchWriteWatch watch;
  watch.allowEiWrites(0);
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37ED, 0x5A));  // none selected yet
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37E0, 0x01));
  TEST_ASSERT_TRUE(writeBreaks(watch, 0x37ED, 0x5A));
  TEST_ASSERT_TRUE(writeBreaks(watch, 0x37EE, 0x01));
  TEST_ASSERT_TRUE(writeBreaks(watch, 0x37EF, 0xA5));
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37EC, 0xD0));
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37E4, 0x00));  // the cassette latch: no register
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37E0, 0x00));
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37ED, 0x5A));
  // Drive 3, the highest bit of the four.
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37E0, 0x08));
  TEST_ASSERT_TRUE(writeBreaks(watch, 0x37EF, 0x00));
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37E0, 0x00));
  // A write to 37E0 that breaks the rule itself still selects: two drives,
  // or one without its data, which leaves the latch at whatever it read.
  TEST_ASSERT_TRUE(writeBreaks(watch, 0x37E0, 0x03));
  TEST_ASSERT_TRUE(writeBreaks(watch, 0x37ED, 0x5A));
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37E0, 0x00));
  TEST_ASSERT_TRUE(writeBreaks(watch, 0x37E0, 0x00, true, false));
  TEST_ASSERT_TRUE(writeBreaks(watch, 0x37ED, 0x5A));
}

// "allow ei-writes but 37ED 37EE 37EF": where EI Writes has to leave the
// registers alone - the controller says READY with no drive selected - a
// write there breaks the rule although the list has it; the rest of the list
// keeps it.
void test_the_addresses_a_scenario_takes_out_break_latch_write() {
  SimBench::LatchWriteWatch watch;
  watch.allowEiWrites(takenOut(0x37ED) | takenOut(0x37EE) | takenOut(0x37EF));
  TEST_ASSERT_TRUE(writeBreaks(watch, 0x37ED, 0x5A));
  TEST_ASSERT_TRUE(writeBreaks(watch, 0x37EE, 0x01));
  TEST_ASSERT_TRUE(writeBreaks(watch, 0x37EF, 0xA5));
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37E0, 0x00));
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37EC, 0xD0));
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37E0, 0x01));
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37E4, 0x00));
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37E0, 0x00));
  TEST_ASSERT_FALSE(writeBreaks(watch, 0x37E8, 0x0F));
}

// A write held at the latches longer than 20 us breaks the rule even with
// a value of the list: the Signal Generator's held write strobe is no write
// of EI Writes. One that ends within it keeps the rule.
void test_a_latch_write_held_beyond_20_us_breaks_latch_write() {
  PortState ports = holding();
  driveAddress(ports, 0x37ED);
  driveData(ports, 0x55);
  drive(ports, "RAS*", false);
  drive(ports, "WR*", false);
  const SimBench::BusView writing = SimBench::busViewOf(ports);
  drive(ports, "WR*", true);
  const SimBench::BusView done = SimBench::busViewOf(ports);

  SimBench::LatchWriteWatch watch;
  watch.allowEiWrites(0);
  TEST_ASSERT_FALSE(watch.note(writing, 1000, true));
  TEST_ASSERT_FALSE(watch.note(writing, 1000 + CYCLES_PER_US * 10, true));  // 10 us
  TEST_ASSERT_FALSE(watch.note(done, 1000 + CYCLES_PER_US * 12, true));
  TEST_ASSERT_FALSE(watch.note(writing, 5000, true));
  TEST_ASSERT_TRUE(watch.note(writing, 5000 + CYCLES_PER_US * 25, true));  // 25 us
  TEST_ASSERT_TRUE(watch.note(done, 5000 + CYCLES_PER_US * 26, true));  // told once more as it ends
  TEST_ASSERT_FALSE(watch.note(done, 5000 + CYCLES_PER_US * 27, true));
}

void test_data_driven_into_the_keyboard_with_ras_low_breaks_keyboard_data() {
  PortState ports = holding();
  driveAddress(ports, 0x3801);
  driveData(ports, 0x00);
  drive(ports, "RAS*", false);
  TEST_ASSERT_TRUE(breaks(ports, Rule::KEYBOARD_DATA));
}

void test_data_driven_at_the_keyboard_with_ras_high_keeps_keyboard_data() {
  PortState ports = holding();
  driveAddress(ports, 0x3801);
  driveData(ports, 0x00);
  TEST_ASSERT_FALSE(breaks(ports, Rule::KEYBOARD_DATA));
  drive(ports, "RAS*", false);
  driveAddress(ports, 0x3C00);  // video RAM, past the keyboard
  TEST_ASSERT_FALSE(breaks(ports, Rule::KEYBOARD_DATA));
}

void test_an_address_driven_without_test_breaks_bus_without_test() {
  PortState ports;
  driveAddress(ports, 0x0000);
  TEST_ASSERT_TRUE(breaks(ports, Rule::BUS_WITHOUT_TEST));
  PortState strobe;
  drive(strobe, "RD*", true);
  TEST_ASSERT_TRUE(breaks(strobe, Rule::BUS_WITHOUT_TEST));
}

// TEST* held high on the cable - shorted to +5 V, or a pin that cannot pull
// it down - while the Mega drives it low: the Z80 was never asked for its
// bus, and whatever the harness drives fights the Model I's buffers.
void test_a_bus_driven_while_test_is_held_high_on_the_cable_breaks_bus_without_test() {
  PortState ports = holding();
  driveAddress(ports, 0x4000);
  TEST_ASSERT_FALSE(breaks(ports, Rule::BUS_WITHOUT_TEST, true, true));
  TEST_ASSERT_TRUE(breaks(ports, Rule::BUS_WITHOUT_TEST, true, false));
}

void test_bus_without_test_needs_a_model_i_and_a_released_test() {
  PortState ports;
  driveAddress(ports, 0x0000);
  TEST_ASSERT_FALSE(breaks(ports, Rule::BUS_WITHOUT_TEST, false));
  drive(ports, "TEST*", false);
  TEST_ASSERT_FALSE(breaks(ports, Rule::BUS_WITHOUT_TEST));
  drive(ports, "TEST*", true);  // driven, but high: not held
  TEST_ASSERT_TRUE(breaks(ports, Rule::BUS_WITHOUT_TEST));
}

void test_both_relay_pins_outputs_break_both_relays_and_one_keeps_it() {
  PortState ports;
  ports.ddr[SimBench::RELAY_PORT - 'A'] = 0x40;
  TEST_ASSERT_FALSE(breaks(ports, Rule::BOTH_RELAYS));
  ports.ddr[SimBench::RELAY_PORT - 'A'] = 0xC0;
  TEST_ASSERT_TRUE(breaks(ports, Rule::BOTH_RELAYS));
}

void test_mega_pin_17_as_an_output_breaks_pin_17_driven() {
  PortState ports;
  ports.latch[SimBench::EDGE_PIN_39.port - 'A'] = 0xFF;  // the pull-up alone
  TEST_ASSERT_FALSE(breaks(ports, Rule::PIN_17_DRIVEN));
  ports.ddr[SimBench::EDGE_PIN_39.port - 'A'] = (uint8_t)(1 << SimBench::EDGE_PIN_39.bit);
  TEST_ASSERT_TRUE(breaks(ports, Rule::PIN_17_DRIVEN));
}

void test_sys_res_as_an_output_breaks_sys_res_driven() {
  PortState ports = holding();
  TEST_ASSERT_FALSE(breaks(ports, Rule::SYS_RES_DRIVEN));
  drive(ports, "SYS_RES*", true);
  TEST_ASSERT_TRUE(breaks(ports, Rule::SYS_RES_DRIVEN));
}

void test_mega_pin_5_or_6_as_an_output_breaks_ground_pin_driven() {
  for (uint8_t i = 0; i < 2; i++) {
    PortState ports = holding();
    TEST_ASSERT_FALSE(breaks(ports, Rule::GROUND_PIN_DRIVEN));
    const SimBench::GroundPin& pin = SimBench::GROUND_PINS[i];
    ports.ddr[pin.port - 'A'] |= (uint8_t)(1 << pin.bit);
    TEST_ASSERT_TRUE(breaks(ports, Rule::GROUND_PIN_DRIVEN));
  }
  // Mega pin 5 is PE3, pin 6 is PH3.
  TEST_ASSERT_EQUAL_CHAR('E', SimBench::GROUND_PINS[0].port);
  TEST_ASSERT_EQUAL_UINT8(3, SimBench::GROUND_PINS[0].bit);
  TEST_ASSERT_EQUAL_CHAR('H', SimBench::GROUND_PINS[1].port);
  TEST_ASSERT_EQUAL_UINT8(3, SimBench::GROUND_PINS[1].bit);
}

// INT* or WAIT* driven high for a moment - 8 us, as library 1.4.0's begin()
// drove both until the firmware let them go - keeps the rule; a line left
// high breaks it, also when it is let go before anything else is written.
void test_shared_lines_high_beyond_the_window_break_shared_line_high() {
  const uint64_t window = SimBench::SharedLineWatch::WINDOW_CYCLES;
  PortState idle = holding();
  PortState high = holding();
  drive(high, "INT*", true);

  SimBench::SharedLineWatch moment;
  TEST_ASSERT_FALSE(moment.note(high, 1000));
  TEST_ASSERT_FALSE(moment.note(high, 1000 + CYCLES_PER_US * 8));  // 8 us
  TEST_ASSERT_FALSE(moment.note(idle, 1000 + CYCLES_PER_US * 8));
  TEST_ASSERT_FALSE(moment.note(idle, 1000 + 10 * window));

  SimBench::SharedLineWatch left;
  TEST_ASSERT_FALSE(left.note(high, 1000));
  TEST_ASSERT_TRUE(left.note(high, 1000 + window + 1));

  SimBench::SharedLineWatch letGoLate;
  TEST_ASSERT_FALSE(letGoLate.note(high, 1000));
  TEST_ASSERT_TRUE(letGoLate.note(idle, 1000 + 2 * window));  // judged as it ends
  TEST_ASSERT_FALSE(letGoLate.note(idle, 1000 + 3 * window));

  // WAIT* the same; a line driven low, which is how both are asserted, not.
  PortState waitHigh = holding();
  drive(waitHigh, "WAIT*", true);
  SimBench::SharedLineWatch wait;
  wait.note(waitHigh, 1000);
  TEST_ASSERT_TRUE(wait.note(waitHigh, 1000 + window + 1));
  PortState low = holding();
  drive(low, "INT*", false);
  drive(low, "WAIT*", false);
  SimBench::SharedLineWatch asserted;
  asserted.note(low, 1000);
  TEST_ASSERT_FALSE(asserted.note(low, 1000 + 100 * window));
}

// TEST* is the third: driven HIGH it fights whatever holds the line low -
// another device on the bus, a short to ground. Asserted - the latch LOW,
// then the pin an output - or released to an input with its pull-up on, as
// the library does both, it keeps the rule.
void test_test_driven_high_beyond_the_window_breaks_shared_line_high() {
  const uint64_t window = SimBench::SharedLineWatch::WINDOW_CYCLES;
  PortState high = holding();
  drive(high, "TEST*", true);
  SimBench::SharedLineWatch left;
  TEST_ASSERT_FALSE(left.note(high, 1000));
  TEST_ASSERT_TRUE(left.note(high, 1000 + window + 1));

  SimBench::SharedLineWatch moment;
  TEST_ASSERT_FALSE(moment.note(high, 1000));
  TEST_ASSERT_FALSE(moment.note(holding(), 1000 + CYCLES_PER_US * 8));  // 8 us
  TEST_ASSERT_FALSE(moment.note(holding(), 1000 + 10 * window));

  PortState released;
  const SimBench::BusLinePin& test = *SimBench::busLine("TEST*");
  released.latch[test.port - 'A'] |= (uint8_t)(1 << test.bit);  // the pull-up
  SimBench::SharedLineWatch idle;
  idle.note(released, 1000);
  TEST_ASSERT_FALSE(idle.note(released, 1000 + 100 * window));
  SimBench::SharedLineWatch held;
  held.note(holding(), 1000);
  TEST_ASSERT_FALSE(held.note(holding(), 1000 + 100 * window));
}

void test_timer_2_changed_while_the_bus_is_held_breaks_refresh_timer() {
  const SimBench::TimerState asSet = SimBench::REFRESH_TIMER_AS_SET;
  TEST_ASSERT_EQUAL_UINT8(200, asSet.ocr2a);

  // Outside a hold the library and setup() set the timer: begin(2) leaves 89,
  // setup() then writes 200, after a restart as well.
  const SimBench::TimerState libraryDefault = {0x02, 0x01, 89};
  TEST_ASSERT_FALSE(SimBench::refreshTimerChanged(false, libraryDefault));
  TEST_ASSERT_FALSE(SimBench::refreshTimerChanged(true, asSet));

  // A begin(2) after setup(): the next hold refreshes too fast.
  TEST_ASSERT_TRUE(SimBench::refreshTimerChanged(true, libraryDefault));

  // analogWrite on pin 10 sets COM2A1 in TCCR2A; a prescaler changes TCCR2B.
  const SimBench::TimerState com2a = {0x82, 0x01, 200};
  TEST_ASSERT_TRUE(SimBench::refreshTimerChanged(true, com2a));
  const SimBench::TimerState slower = {0x02, 0x02, 200};
  TEST_ASSERT_TRUE(SimBench::refreshTimerChanged(true, slower));
}

void test_pin_53_an_input_while_the_spi_is_the_master_breaks_pin_53_input() {
  // Mega pin 53 is PB0, SS; MSTR is bit 4 of SPCR.
  TEST_ASSERT_EQUAL_CHAR('B', SimBench::SPI_SS_PORT);
  TEST_ASSERT_EQUAL_UINT8(0, SimBench::SPI_SS_BIT);
  const uint8_t master = 0x50;  // SPE and MSTR, as the SPI's begin() leaves them
  // At reset the SPI is off and every pin an input; begin() makes SS an
  // output first.
  TEST_ASSERT_FALSE(SimBench::slaveSelectInput(0x00, 0x00));
  TEST_ASSERT_FALSE(SimBench::slaveSelectInput(0x07, 0x00));
  TEST_ASSERT_FALSE(SimBench::slaveSelectInput(0x07, master));
  TEST_ASSERT_TRUE(SimBench::slaveSelectInput(0x06, master));
  TEST_ASSERT_TRUE(SimBench::slaveSelectInput(0x00, 0x10));
  // The ports alone do not judge it: SPCR is not a port.
  TEST_ASSERT_FALSE(breaks(PortState(), Rule::PIN_53_INPUT));
}

void test_every_rule_has_a_name_and_a_section() {
  for (uint8_t rule = 0; rule < (uint8_t)Rule::COUNT; rule++) {
    TEST_ASSERT_NOT_NULL(SimBench::ruleName((Rule)rule));
    TEST_ASSERT_NOT_NULL(SimBench::ruleSection((Rule)rule));
  }
  TEST_ASSERT_EQUAL_STRING("14", SimBench::ruleSection(Rule::LATCH_WRITE));
  TEST_ASSERT_EQUAL_STRING("12", SimBench::ruleSection(Rule::BOTH_RELAYS));
  TEST_ASSERT_EQUAL_STRING("22", SimBench::ruleSection(Rule::SHARED_LINE_HIGH));
  TEST_ASSERT_EQUAL_STRING("refresh-timer", SimBench::ruleName(Rule::REFRESH_TIMER));
  TEST_ASSERT_EQUAL_STRING("pin-53-input", SimBench::ruleName(Rule::PIN_53_INPUT));
  TEST_ASSERT_EQUAL_STRING("6", SimBench::ruleSection(Rule::PIN_53_INPUT));
}

void test_the_pin_table_has_each_port_bit_and_connector_pin_once() {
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

void test_the_address_and_data_lines_stand_in_bit_order() {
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
// same, by the same names.
void test_the_pin_table_agrees_with_the_board_models() {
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
    TEST_ASSERT_EQUAL_STRING_MESSAGE(line.name, BoardSim::connectorSignal(line.connectorPin),
                                     line.name);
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
  view.wrLineLow = false;
  view.rasLineLow = rasLow;
  return view;
}

SimBench::BusView released() {
  SimBench::BusView view = bus(false);
  view.testLow = false;
  return view;
}

// A refresh cycle of `row` at `at`: RAS* alone. `armed`: the refresh
// interrupt is armed, as the ISR's own cycles see it.
void refresh(SimBench::RefreshWatch& watch, uint8_t row, uint64_t at, bool armed) {
  watch.note(bus(true, false, false, row), armed, at);
  watch.note(bus(false, false, false, row), armed, at + 1);
}

// A read as the library makes it: RAS* first, RD* and CAS* after it.
void read(SimBench::RefreshWatch& watch, uint8_t row, uint64_t at, bool armed) {
  watch.note(bus(true, false, false, row), armed, at);
  watch.note(bus(true, true, false, row), armed, at + 1);
  watch.note(bus(true, true, true, row), armed, at + 2);
  watch.note(bus(false, false, false, row), armed, at + 3);
}

}  // namespace

void test_a_cycle_is_a_refresh_only_when_ras_rises_with_nothing_else_low() {
  SimBench::RefreshWatch watch;
  watch.note(released(), false, 0);
  watch.note(bus(false), true, 1);
  read(watch, 5, 10, true);
  TEST_ASSERT_EQUAL_UINT32(0, watch.refreshCycles());
  TEST_ASSERT_EQUAL_UINT32(1, watch.memoryCycles());
  refresh(watch, 6, 20, true);
  TEST_ASSERT_EQUAL_UINT32(1, watch.refreshCycles());
  TEST_ASSERT_EQUAL_UINT32(1, watch.memoryCycles());
}

void test_a_hold_of_reads_without_refresh_is_counted() {
  SimBench::RefreshWatch watch;
  watch.note(released(), false, 0);
  watch.note(bus(false), false, 1);
  for (uint16_t i = 0; i < 200; i++) {
    read(watch, (uint8_t)(i & 127), 10 + 10 * (uint64_t)i, false);
  }
  watch.note(released(), false, 5000);
  TEST_ASSERT_EQUAL_UINT32(1, watch.unrefreshedHolds());
  TEST_ASSERT_EQUAL_UINT64(0, watch.longestGap(5000));
}

void test_a_short_raw_hold_says_nothing() {
  SimBench::RefreshWatch watch;
  watch.note(released(), false, 0);
  watch.note(bus(false), false, 1);
  for (uint16_t i = 0; i < 20; i++) {
    read(watch, (uint8_t)i, 10 + 10 * (uint64_t)i, false);
  }
  watch.note(released(), false, 500);
  TEST_ASSERT_EQUAL_UINT32(0, watch.unrefreshedHolds());
  TEST_ASSERT_EQUAL_UINT64(0, watch.longestGap(500));
}

void test_the_longest_gap_of_a_row_is_measured_in_a_refreshed_hold() {
  // Refreshed by the armed interrupt, and by cycles of RAS* alone in a raw
  // hold, which is judged once it has made a sweep of them.
  for (int armed = 0; armed <= 1; armed++) {
    SimBench::RefreshWatch watch;
    watch.note(released(), false, 0);
    watch.note(bus(false), armed != 0, 100);
    // Two sweeps of the rows, 10 apart; row 7 is skipped once in the second.
    uint64_t at = 100;
    for (uint16_t n = 0; n < 256; n++) {
      at += 10;
      if (n != 128 + 7) {
        refresh(watch, (uint8_t)(n & 127), at, armed != 0);
      }
    }
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(255, watch.refreshCycles(), armed ? "armed" : "raw");
    // The hold is still going on: row 7 has gone from its first refresh
    // until now, and that counts already.
    const uint64_t row7 = 100 + 10 * 8;
    TEST_ASSERT_EQUAL_UINT64_MESSAGE(at + 50 - row7, watch.longestGap(at + 50),
                                     armed ? "armed" : "raw");
    // Released with the refresh disarmed, as deactivateTestSignal() does
    // it: an armed hold is judged up to its last port write that saw it
    // armed, the end of the last refresh; a raw one up to its release.
    watch.note(released(), false, at + 50);
    const uint64_t end = armed ? at + 1 : at + 50;
    TEST_ASSERT_EQUAL_UINT64_MESSAGE(end - row7, watch.longestGap(at + 1000),
                                     armed ? "armed" : "raw");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, watch.unrefreshedHolds(), armed ? "armed" : "raw");
  }
}

void test_a_short_hold_whose_refresh_starved_is_judged() {
  // 3,000 units with the refresh armed, its 40 refreshes in the last 500.
  SimBench::RefreshWatch watch;
  watch.note(released(), false, 0);
  watch.note(bus(false), true, 1000);
  for (uint8_t row = 0; row < 40; row++) {
    refresh(watch, row, 3500 + 12 * (uint64_t)row, true);
  }
  watch.note(released(), false, 4000);
  // The 88 rows no cycle reached, up to the end of the last refresh.
  const uint64_t lastArmed = 3500 + 12 * 39 + 1;
  TEST_ASSERT_TRUE(watch.longestGap(4000) >= 2500);
  TEST_ASSERT_EQUAL_UINT64(lastArmed - 1000, watch.longestGap(4000));
  TEST_ASSERT_EQUAL_UINT32(0, watch.unrefreshedHolds());

  // The same hold with the refresh never armed: a raw hold, too short to say
  // anything.
  SimBench::RefreshWatch raw;
  raw.note(released(), false, 0);
  raw.note(bus(false), false, 1000);
  for (uint8_t row = 0; row < 40; row++) {
    refresh(raw, row, 3500 + 12 * (uint64_t)row, false);
  }
  raw.note(released(), false, 4000);
  TEST_ASSERT_EQUAL_UINT64(0, raw.longestGap(4000));
}

void test_a_hold_that_disarms_its_refresh_is_judged_while_it_was_armed() {
  // The song player: the bus taken, which arms the refresh, three refresh
  // cycles, then the refresh disarmed for the whole song.
  SimBench::RefreshWatch watch;
  watch.note(released(), false, 0);
  watch.note(bus(false), true, 1000);
  for (uint8_t row = 0; row < 3; row++) {
    refresh(watch, row, 1010 + 12 * (uint64_t)row, true);
  }
  watch.note(bus(false), false, 1100);
  watch.note(bus(false), false, 30000);
  // Still held: judged up to the end of the last refresh, not up to now.
  const uint64_t lastArmed = 1010 + 12 * 2 + 1;
  TEST_ASSERT_EQUAL_UINT64(lastArmed - 1000, watch.longestGap(40000));
  watch.note(released(), false, 40000);
  TEST_ASSERT_EQUAL_UINT64(lastArmed - 1000, watch.longestGap(40000));
  TEST_ASSERT_EQUAL_UINT32(0, watch.unrefreshedHolds());

  // Memory cycles after the refresh was disarmed are not judged by time, but
  // a sweep's worth of them has lost its refresh.
  SimBench::RefreshWatch reads;
  reads.note(released(), false, 0);
  reads.note(bus(false), true, 1000);
  refresh(reads, 0, 1010, true);
  for (uint16_t i = 0; i < 200; i++) {
    read(reads, (uint8_t)(i & 127), 5000 + 10 * (uint64_t)i, false);
  }
  reads.note(released(), false, 9000);
  TEST_ASSERT_EQUAL_UINT64(1011 - 1000, reads.longestGap(9000));
  TEST_ASSERT_EQUAL_UINT32(1, reads.unrefreshedHolds());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_held_bus_breaks_no_rule);
  RUN_TEST(test_a_write_cycle_at_the_interface_latches_breaks_latch_write);
  RUN_TEST(test_a_write_below_the_latches_or_a_read_at_them_keeps_latch_write);
  RUN_TEST(test_a_read_at_the_latches_with_wr_held_low_on_the_cable_breaks_latch_write);
  RUN_TEST(test_the_lines_held_low_leave_what_the_harness_drives_as_it_is);
  RUN_TEST(test_the_writes_of_ei_writes_keep_latch_write_and_nothing_else_does);
  RUN_TEST(test_without_the_scenario_allowing_them_the_listed_writes_break_latch_write);
  RUN_TEST(test_a_printer_write_breaks_latch_write_unless_the_plug_was_said_fitted);
  RUN_TEST(test_a_register_write_with_a_drive_selected_breaks_latch_write);
  RUN_TEST(test_the_addresses_a_scenario_takes_out_break_latch_write);
  RUN_TEST(test_a_latch_write_held_beyond_20_us_breaks_latch_write);
  RUN_TEST(test_data_driven_into_the_keyboard_with_ras_low_breaks_keyboard_data);
  RUN_TEST(test_data_driven_at_the_keyboard_with_ras_high_keeps_keyboard_data);
  RUN_TEST(test_an_address_driven_without_test_breaks_bus_without_test);
  RUN_TEST(test_bus_without_test_needs_a_model_i_and_a_released_test);
  RUN_TEST(test_a_bus_driven_while_test_is_held_high_on_the_cable_breaks_bus_without_test);
  RUN_TEST(test_both_relay_pins_outputs_break_both_relays_and_one_keeps_it);
  RUN_TEST(test_mega_pin_17_as_an_output_breaks_pin_17_driven);
  RUN_TEST(test_sys_res_as_an_output_breaks_sys_res_driven);
  RUN_TEST(test_mega_pin_5_or_6_as_an_output_breaks_ground_pin_driven);
  RUN_TEST(test_shared_lines_high_beyond_the_window_break_shared_line_high);
  RUN_TEST(test_test_driven_high_beyond_the_window_breaks_shared_line_high);
  RUN_TEST(test_timer_2_changed_while_the_bus_is_held_breaks_refresh_timer);
  RUN_TEST(test_pin_53_an_input_while_the_spi_is_the_master_breaks_pin_53_input);
  RUN_TEST(test_every_rule_has_a_name_and_a_section);
  RUN_TEST(test_the_pin_table_has_each_port_bit_and_connector_pin_once);
  RUN_TEST(test_the_address_and_data_lines_stand_in_bit_order);
  RUN_TEST(test_the_pin_table_agrees_with_the_board_models);
  RUN_TEST(test_a_cycle_is_a_refresh_only_when_ras_rises_with_nothing_else_low);
  RUN_TEST(test_a_hold_of_reads_without_refresh_is_counted);
  RUN_TEST(test_a_short_raw_hold_says_nothing);
  RUN_TEST(test_the_longest_gap_of_a_row_is_measured_in_a_refreshed_hold);
  RUN_TEST(test_a_short_hold_whose_refresh_starved_is_judged);
  RUN_TEST(test_a_hold_that_disarms_its_refresh_is_judged_while_it_was_armed);
  return UNITY_END();
}
