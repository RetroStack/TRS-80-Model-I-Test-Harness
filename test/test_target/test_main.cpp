// Target.h: what is on the cable, from what is heard and what answers. The
// rules first, then the asking on the board models - a Model I, a Model I
// with an Expansion Interface, the interface alone, and the bare cable.
#include <stdint.h>
#include <unity.h>

#include "Target.h"
#include "boardsim/ModelIMachine.h"
#include "boardsim/OpenCable.h"

using Target::Kind;
using Target::Signs;

void setUp() {}
void tearDown() {}

namespace {

Signs nothingHeard() {
  const Signs signs = {false, false, false, false, false, false, false};
  return signs;
}

// The bus of Target.h on a board model. Time passes for the Expansion
// Interface's clock, if there is one.
struct AskingBus {
  AskingBus(BoardSim::Board& theBoard, BoardSim::SimBus& theBus, int theClock)
      : board(theBoard), bus(theBus), clock(theClock) {}
  uint8_t read(uint16_t address) {
    return bus.readMemory(address);
  }
  void pull(uint8_t value) {  // as the firmware does it, see ProbeRun.h
    bus.writeDataBus(value);
    bus.configDataBus(true);
    bus.configDataBus(false);
  }
  void pause(uint32_t ms) {
    if (clock >= 0) {
      board.run(clock, ms * 1000 * BoardSim::EI_TICKS_PER_MICROSECOND);
    }
  }
  BoardSim::Board& board;
  BoardSim::SimBus& bus;
  int clock;
};

// What the Mega's pin 17 reads with its pull-up on: pin 39 of the connector.
bool pin39Low(BoardSim::Board& board, uint8_t boardNumber, const char* connector) {
  const uint16_t net = board.connectorNet(boardNumber, connector, 39);
  if (net == 0) {
    return false;  // not connected: the pull-up wins
  }
  const int pin = board.addDriver(net);
  board.drive(pin, BoardSim::LZ, true);
  return board.level(net) == BoardSim::L0;
}

Signs askModelI(BoardSim::ModelIMachine& machine, int clock = -1) {
  Signs signs = nothingHeard();
  signs.pin39Low = pin39Low(machine.board, machine.main, "J4");
  AskingBus bus(machine.board, machine.bus, clock);
  Target::ask(bus, signs);
  return signs;
}

}  // namespace

// ---------------------------------------------------------------------------
// The rules
// ---------------------------------------------------------------------------

void test_nothing_heard_and_nothing_answering_is_nothing() {
  Signs signs = nothingHeard();
  TEST_ASSERT_EQUAL((int)Kind::NOTHING, (int)Target::classify(signs));
  signs.asked = true;
  TEST_ASSERT_EQUAL((int)Kind::NOTHING, (int)Target::classify(signs));
}

void test_any_one_sign_of_a_model_i_is_a_model_i() {
  for (uint8_t sign = 0; sign < 4; sign++) {
    Signs signs = nothingHeard();
    signs.asked = true;
    signs.rasMoves = sign == 0;
    signs.pin39Low = sign == 1;
    signs.romDrives = sign == 2;
    signs.keyboardDrives = sign == 3;
    TEST_ASSERT_EQUAL((int)Kind::MODEL_I, (int)Target::classify(signs));
    signs.timerAnswers = true;
    TEST_ASSERT_EQUAL((int)Kind::MODEL_I_WITH_EI, (int)Target::classify(signs));
  }
}

void test_a_model_i_with_a_dead_rom_is_still_a_model_i() {
  // The ROM's place is silent. The keyboard port answers: there is a main
  // board, and its fault is to be found, not hidden behind "nothing".
  Signs signs = nothingHeard();
  signs.asked = true;
  signs.keyboardDrives = true;
  TEST_ASSERT_EQUAL((int)Kind::MODEL_I, (int)Target::classify(signs));
}

void test_the_timer_alone_is_an_expansion_interface_alone_and_waits_for_a_yes() {
  Signs signs = nothingHeard();
  signs.asked = true;
  signs.timerAnswers = true;
  TEST_ASSERT_EQUAL((int)Kind::EI_ALONE, (int)Target::classify(signs));
  TEST_ASSERT_TRUE(Target::needsConfirmation(Kind::EI_ALONE));
  TEST_ASSERT_FALSE(Target::needsConfirmation(Kind::MODEL_I));
  TEST_ASSERT_FALSE(Target::needsConfirmation(Kind::MODEL_I_WITH_EI));
  TEST_ASSERT_FALSE(Target::needsConfirmation(Kind::NOTHING));
}

void test_a_model_i_that_is_off_with_an_interface_that_is_on() {
  // Its ground on pin 39 is all that is seen of it.
  Signs signs = nothingHeard();
  signs.asked = true;
  signs.pin39Low = true;
  signs.timerAnswers = true;
  TEST_ASSERT_EQUAL((int)Kind::MODEL_I_WITH_EI, (int)Target::classify(signs));
}

void test_rd_moving_without_ras_is_the_pass_through_whatever_else() {
  Signs signs = nothingHeard();
  signs.rdMoves = true;
  TEST_ASSERT_TRUE(Target::isPassThrough(signs));
  TEST_ASSERT_EQUAL((int)Kind::PASS_THROUGH, (int)Target::classify(signs));
  TEST_ASSERT_TRUE(Target::needsConfirmation(Kind::PASS_THROUGH));
  signs.pin39Low = true;  // the interface's own +5 V is not ground, but if it were
  signs.timerAnswers = true;
  TEST_ASSERT_EQUAL((int)Kind::PASS_THROUGH, (int)Target::classify(signs));

  // Both moving is a running Model I on its own connector.
  signs = nothingHeard();
  signs.rdMoves = true;
  signs.rasMoves = true;
  TEST_ASSERT_FALSE(Target::isPassThrough(signs));
  TEST_ASSERT_EQUAL((int)Kind::MODEL_I, (int)Target::classify(signs));
}

void test_which_kinds_have_which_boards() {
  TEST_ASSERT_TRUE(Target::hasModelI(Kind::MODEL_I) && Target::hasModelI(Kind::MODEL_I_WITH_EI));
  TEST_ASSERT_FALSE(Target::hasModelI(Kind::EI_ALONE) || Target::hasModelI(Kind::NOTHING) ||
                    Target::hasModelI(Kind::PASS_THROUGH) || Target::hasModelI(Kind::UNKNOWN));
  TEST_ASSERT_TRUE(Target::hasExpansionInterface(Kind::EI_ALONE) &&
                   Target::hasExpansionInterface(Kind::MODEL_I_WITH_EI));
  TEST_ASSERT_FALSE(Target::hasExpansionInterface(Kind::MODEL_I));
}

void test_the_bus_check_leaves_out_only_what_an_interface_alone_does_not_have() {
  const Kind asForAModelI[] = {Kind::UNKNOWN, Kind::NOTHING, Kind::MODEL_I, Kind::MODEL_I_WITH_EI};
  for (uint8_t i = 0; i < 4; i++) {
    const Target::BusCheckPlan plan = Target::busCheckPlan(asForAModelI[i]);
    TEST_ASSERT_TRUE(plan.listenForZ80 && plan.judgeIntAck && plan.resetButton);
    TEST_ASSERT_FALSE(plan.sharedPullUps);  // the main board's resistors do that
  }
  const Target::BusCheckPlan alone = Target::busCheckPlan(Kind::EI_ALONE);
  TEST_ASSERT_FALSE(alone.listenForZ80 || alone.judgeIntAck || alone.resetButton);
  TEST_ASSERT_TRUE(alone.sharedPullUps);
}

void test_where_the_start_goes_after_the_bus_check() {
  // A Model I, with faults or without: hardware detection.
  TEST_ASSERT_TRUE(Target::hardwareDetectionFollows(Kind::MODEL_I, false));
  TEST_ASSERT_TRUE(Target::hardwareDetectionFollows(Kind::MODEL_I, true));
  TEST_ASSERT_TRUE(Target::hardwareDetectionFollows(Kind::MODEL_I_WITH_EI, true));
  TEST_ASSERT_TRUE(Target::hardwareDetectionFollows(Kind::UNKNOWN, true));  // as before 1.2.0
  // Nothing found and nothing held: as before. Nothing found and lines
  // held: not on to a screen that drives them.
  TEST_ASSERT_TRUE(Target::hardwareDetectionFollows(Kind::NOTHING, false));
  TEST_ASSERT_FALSE(Target::hardwareDetectionFollows(Kind::NOTHING, true));
  // Hardware detection asks a Model I's questions.
  TEST_ASSERT_FALSE(Target::hardwareDetectionFollows(Kind::EI_ALONE, false));
  TEST_ASSERT_FALSE(Target::hardwareDetectionFollows(Kind::PASS_THROUGH, false));
}

// ---------------------------------------------------------------------------
// Asking, on the board models
// ---------------------------------------------------------------------------

void test_a_rev_g_model_i_answers_as_one() {
  BoardSim::RevGMachine machine;
  const Signs signs = askModelI(machine);
  TEST_ASSERT_TRUE(signs.pin39Low);  // ground on a Rev G
  TEST_ASSERT_TRUE(signs.romDrives);
  TEST_ASSERT_TRUE(signs.keyboardDrives);
  TEST_ASSERT_FALSE(signs.timerAnswers);  // nothing at 37E0
  TEST_ASSERT_EQUAL((int)Kind::MODEL_I, (int)Target::classify(signs));
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

void test_an_older_board_has_no_ground_on_pin_39_and_answers_all_the_same() {
  BoardSim::ModelIMachine machine(BoardSim::Revision::D);
  const Signs signs = askModelI(machine);
  TEST_ASSERT_FALSE(signs.pin39Low);  // +5 V there
  TEST_ASSERT_TRUE(signs.romDrives && signs.keyboardDrives);
  TEST_ASSERT_EQUAL((int)Kind::MODEL_I, (int)Target::classify(signs));
}

void test_a_model_i_with_an_expansion_interface() {
  BoardSim::ModelIMachine machine(BoardSim::Revision::G, true, true);
  const int clock = machine.board.clockOf(machine.board.part("Z19", machine.ei));
  const Signs signs = askModelI(machine, clock);
  TEST_ASSERT_TRUE(signs.romDrives && signs.keyboardDrives && signs.timerAnswers);
  TEST_ASSERT_EQUAL((int)Kind::MODEL_I_WITH_EI, (int)Target::classify(signs));
}

void test_an_expansion_interface_alone() {
  BoardSim::EiMachine machine;
  Signs signs = nothingHeard();
  signs.pin39Low = pin39Low(machine.board, machine.ei, "J2");
  AskingBus bus(machine.board, machine.bus, machine.clock);
  Target::ask(bus, signs);
  TEST_ASSERT_FALSE(signs.pin39Low);  // nothing on its pin 39
  TEST_ASSERT_FALSE(signs.romDrives);
  TEST_ASSERT_FALSE(signs.keyboardDrives);
  TEST_ASSERT_TRUE(signs.timerAnswers);
  TEST_ASSERT_EQUAL((int)Kind::EI_ALONE, (int)Target::classify(signs));
}

void test_the_bare_cable_is_nothing_where_an_open_wire_reads_low() {
  BoardSim::Board board;
  const uint8_t cable = board.add(BoardSim::OpenCable::DEF);
  board.powerUp();
  BoardSim::SimBus simBus(board, cable, "J1");
  simBus.begin();
  simBus.releaseSharedLines();
  TEST_ASSERT_TRUE(simBus.takeBus());
  Signs signs = nothingHeard();
  signs.pin39Low = pin39Low(board, cable, "J1");
  AskingBus bus(board, simBus, -1);
  Target::ask(bus, signs);
  TEST_ASSERT_FALSE(signs.pin39Low);  // the pull-up of pin 17
  TEST_ASSERT_FALSE(signs.romDrives);
  TEST_ASSERT_FALSE(signs.keyboardDrives);
  TEST_ASSERT_FALSE(signs.timerAnswers);
  TEST_ASSERT_EQUAL((int)Kind::NOTHING, (int)Target::classify(signs));
}

void test_where_an_open_wire_reads_high_the_bare_cable_looks_like_an_empty_rom_socket() {
  // The limit of asking with pull-ups. If a wire with nothing on it reads
  // high whatever the pull-up does, eight of them read FF both times, as
  // the buffers of a main board without ROMs do. It is then called a
  // Model I: the side the rule errs on. Nothing ever looks like a keyboard
  // or like the Expansion Interface's clock, which both have to read 0.
  BoardSim::Board board;
  const uint8_t cable = board.add(BoardSim::OpenCable::DEF);
  board.powerUp();
  BoardSim::SimBus simBus(board, cable, "J1");
  simBus.setFloatingReadsHigh(true);
  simBus.begin();
  simBus.releaseSharedLines();
  TEST_ASSERT_TRUE(simBus.takeBus());
  Signs signs = nothingHeard();
  AskingBus bus(board, simBus, -1);
  Target::ask(bus, signs);
  TEST_ASSERT_TRUE(signs.romDrives);
  TEST_ASSERT_FALSE(signs.keyboardDrives);
  TEST_ASSERT_FALSE(signs.timerAnswers);
  TEST_ASSERT_EQUAL((int)Kind::MODEL_I, (int)Target::classify(signs));
}

void test_a_model_i_whose_memories_are_silent_is_known_by_its_ground() {
  // The decoder out of its socket: no ROM, no keyboard port. On a Rev G the
  // ground on pin 39 still says that a main board is there.
  BoardSim::RevGMachine machine;
  machine.board.removePart(machine.part("Z21"));
  const Signs signs = askModelI(machine);
  TEST_ASSERT_FALSE(signs.romDrives);
  TEST_ASSERT_FALSE(signs.keyboardDrives);
  TEST_ASSERT_TRUE(signs.pin39Low);
  TEST_ASSERT_EQUAL((int)Kind::MODEL_I, (int)Target::classify(signs));
}

void test_an_empty_rom_socket_does_not_make_the_model_i_disappear() {
  // Without ROMs the buffers still drive the bus, with FF: that is a main
  // board answering.
  BoardSim::ModelIMachine machine(BoardSim::Revision::D);
  machine.board.removePart(machine.part("Z33"));
  machine.board.removePart(machine.part("Z34"));
  const Signs signs = askModelI(machine);
  TEST_ASSERT_TRUE(signs.romDrives);
  TEST_ASSERT_EQUAL((int)Kind::MODEL_I, (int)Target::classify(signs));
}

void test_an_interface_whose_clock_is_dead_is_not_seen() {
  // Its crystal's divider out: 37E0 is still driven, and never ticks. With
  // a Model I that is a Model I; alone it is nothing - and the operator says
  // what it is.
  BoardSim::EiMachine machine;
  machine.board.removePart(machine.part("Z19"));
  Signs signs = nothingHeard();
  AskingBus bus(machine.board, machine.bus, machine.clock);
  Target::ask(bus, signs);
  TEST_ASSERT_FALSE(signs.timerAnswers);
  TEST_ASSERT_EQUAL((int)Kind::NOTHING, (int)Target::classify(signs));
}

void test_on_the_outward_connector_the_interface_drives_what_the_harness_would() {
  // The reason for the one rule that goes the other way. On J3 of the
  // Expansion Interface its buffers put the address lines, RD* and WR* out,
  // whatever comes in on its own bus connector; RAS* is not there at all.
  BoardSim::Board board;
  const uint8_t ei = board.add(BoardEi::DEF);
  board.powerUp();
  const int rd = board.addDriver(board.connectorNet(ei, "J2", 15));
  const int a0 = board.addDriver(board.connectorNet(ei, "J2", 25));
  board.drive(rd, BoardSim::L0);
  board.drive(a0, BoardSim::L0);
  TEST_ASSERT_EQUAL(BoardSim::L0, board.level(board.connectorNet(ei, "J3", 15)));
  TEST_ASSERT_EQUAL(BoardSim::L0, board.level(board.connectorNet(ei, "J3", 25)));
  board.drive(rd, BoardSim::L1);
  board.drive(a0, BoardSim::L1);
  TEST_ASSERT_EQUAL(BoardSim::L1, board.level(board.connectorNet(ei, "J3", 15)));
  TEST_ASSERT_EQUAL(BoardSim::L1, board.level(board.connectorNet(ei, "J3", 25)));
  TEST_ASSERT_EQUAL(BoardSim::LZ, board.level(board.connectorNet(ei, "J3", 1)));  // RAS*

  // A harness that only listens there contends with nothing. One that
  // takes the bus drives its address against those buffers.
  BoardSim::SimBus harness(board, ei, "J3");
  harness.setFloatingReadsHigh(true);  // TEST* has no pull-up without a Model I
  harness.begin();
  harness.releaseSharedLines();
  board.resetContentions();
  harness.readLine(BoardSim::BusLine::RD);
  harness.readLine(BoardSim::BusLine::RAS);
  TEST_ASSERT_EQUAL_UINT32(0, board.contentions());
  TEST_ASSERT_TRUE(harness.takeBus());
  harness.readMemory(0x0000);  // address lines low, against buffers that drive A0 high
  TEST_ASSERT_TRUE(board.contentions() > 0);
}

void test_asking_writes_nothing() {
  BoardSim::RevGMachine machine;
  machine.bus.writeMemory(0x3C00, 0x21);
  machine.bus.writeMemory(0x4000, 0x91);
  askModelI(machine);
  TEST_ASSERT_EQUAL_HEX8(0x21, machine.bus.readMemory(0x3C00));
  TEST_ASSERT_EQUAL_HEX8(0x91, machine.bus.readMemory(0x4000));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_nothing_heard_and_nothing_answering_is_nothing);
  RUN_TEST(test_any_one_sign_of_a_model_i_is_a_model_i);
  RUN_TEST(test_a_model_i_with_a_dead_rom_is_still_a_model_i);
  RUN_TEST(test_the_timer_alone_is_an_expansion_interface_alone_and_waits_for_a_yes);
  RUN_TEST(test_a_model_i_that_is_off_with_an_interface_that_is_on);
  RUN_TEST(test_rd_moving_without_ras_is_the_pass_through_whatever_else);
  RUN_TEST(test_which_kinds_have_which_boards);
  RUN_TEST(test_the_bus_check_leaves_out_only_what_an_interface_alone_does_not_have);
  RUN_TEST(test_where_the_start_goes_after_the_bus_check);
  RUN_TEST(test_a_rev_g_model_i_answers_as_one);
  RUN_TEST(test_an_older_board_has_no_ground_on_pin_39_and_answers_all_the_same);
  RUN_TEST(test_a_model_i_with_an_expansion_interface);
  RUN_TEST(test_an_expansion_interface_alone);
  RUN_TEST(test_the_bare_cable_is_nothing_where_an_open_wire_reads_low);
  RUN_TEST(test_where_an_open_wire_reads_high_the_bare_cable_looks_like_an_empty_rom_socket);
  RUN_TEST(test_a_model_i_whose_memories_are_silent_is_known_by_its_ground);
  RUN_TEST(test_an_empty_rom_socket_does_not_make_the_model_i_disappear);
  RUN_TEST(test_an_interface_whose_clock_is_dead_is_not_seen);
  RUN_TEST(test_on_the_outward_connector_the_interface_drives_what_the_harness_would);
  RUN_TEST(test_asking_writes_nothing);
  return UNITY_END();
}
