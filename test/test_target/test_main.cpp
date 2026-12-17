// Target.h: what is on the cable, from what is heard and what answers. The
// rules first, then the asking on the board models - a Model I, a Model I
// with an Expansion Interface, the interface alone, and the bare cable.
// Then TargetMemory.h: the one question that writes, and where it is asked.
#include <stdint.h>
#include <stdio.h>
#include <unity.h>

#include "PartLookup.h"
#include "Target.h"
#include "TargetMemory.h"
#include "boardsim/BareCable.h"
#include "boardsim/ModelIMachine.h"
#include "boardsim/OpenCable.h"

using PartLookup::checkedEiPart;
using PartLookup::checkedPart;
using Target::Kind;
using Target::Memory;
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
  void pull(uint8_t value) {
    bus.pull(value);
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

// The same bus with the write that asking for memory needs. Every write is
// counted, and whether one went anywhere but the six cells that are asked.
struct WritingBus : AskingBus {
  WritingBus(BoardSim::Board& theBoard, BoardSim::SimBus& theBus, int theClock)
      : AskingBus(theBoard, theBus, theClock), writes(0), elsewhere(0) {}
  void write(uint16_t address, uint8_t value) {
    bus.writeMemory(address, value);
    writes++;
    const uint16_t cell = (uint16_t)(address & 0x3FFF);
    if (address < 0x4000 || cell > 1) {
      elsewhere++;
    }
  }
  uint16_t writes;
  uint16_t elsewhere;
};

// What the Target screen does with a bus: the reading, and where that has
// come to nothing, the memory. `signs` is left as the reading found them.
Kind proposalAsking(WritingBus& bus, Signs& signs, Memory& memory) {
  Target::ask(bus, signs);
  const Memory none = {false, false, false};
  memory = none;
  if (Target::worthAskingMemory(signs)) {
    Target::askMemory(bus, memory);
  }
  return Target::propose(signs, memory);
}

// The same, for a test that wants only the proposal.
Kind proposalOn(WritingBus& bus, Signs signs, Memory& memory) {
  return proposalAsking(bus, signs, memory);
}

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
  const int clock = machine.board.clockOf(checkedPart(machine.board, "Z19", machine.ei));
  const Signs signs = askModelI(machine, clock);
  TEST_ASSERT_TRUE(signs.romDrives && signs.keyboardDrives && signs.timerAnswers);
  TEST_ASSERT_EQUAL((int)Kind::MODEL_I_WITH_EI, (int)Target::classify(signs));
}

void test_an_expansion_interface_alone() {
  BoardSim::EiMachine machine;
  Signs signs = nothingHeard();
  signs.pin39Low = pin39Low(machine.board, machine.ei, "J2");
  AskingBus bus(machine.board, machine.bus, machine.eiClock);
  Target::ask(bus, signs);
  TEST_ASSERT_FALSE(signs.pin39Low);  // nothing on its pin 39
  TEST_ASSERT_FALSE(signs.romDrives);
  TEST_ASSERT_FALSE(signs.keyboardDrives);
  TEST_ASSERT_TRUE(signs.timerAnswers);
  TEST_ASSERT_EQUAL((int)Kind::EI_ALONE, (int)Target::classify(signs));
}

void test_the_bare_cable_is_nothing_where_an_open_wire_reads_low() {
  BoardSim::BareCableMachine cable;
  TEST_ASSERT_TRUE(cable.taken);
  Signs signs = nothingHeard();
  signs.pin39Low = pin39Low(cable.board, cable.cable, "J1");
  AskingBus bus(cable.board, cable.bus, -1);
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
  BoardSim::BareCableMachine cable(true);
  TEST_ASSERT_TRUE(cable.taken);
  Signs signs = nothingHeard();
  AskingBus bus(cable.board, cable.bus, -1);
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
  machine.board.removePart(checkedPart(machine, "Z21"));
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
  machine.board.removePart(checkedPart(machine, "Z33"));
  machine.board.removePart(checkedPart(machine, "Z34"));
  const Signs signs = askModelI(machine);
  TEST_ASSERT_TRUE(signs.romDrives);
  TEST_ASSERT_EQUAL((int)Kind::MODEL_I, (int)Target::classify(signs));
}

void test_an_interface_whose_clock_is_dead_gives_no_sign_to_the_reading() {
  // Its oscillator out: 37E0 is still driven, and never ticks. To what is
  // read it is nothing. What is written says more: see below.
  BoardSim::EiMachine machine;
  machine.board.removePart(checkedEiPart(machine, "Z19"));
  Signs signs = nothingHeard();
  AskingBus bus(machine.board, machine.bus, machine.eiClock);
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

// ---------------------------------------------------------------------------
// TargetMemory.h: the rule
// ---------------------------------------------------------------------------

void test_memory_is_asked_only_where_the_reading_has_come_to_nothing() {
  Signs signs = nothingHeard();
  TEST_ASSERT_FALSE(Target::worthAskingMemory(signs));  // the bus was not taken
  signs.asked = true;
  TEST_ASSERT_TRUE(Target::worthAskingMemory(signs));

  // Any sign of a Model I, and the clock of an interface: not asked.
  for (uint8_t sign = 0; sign < 5; sign++) {
    signs = nothingHeard();
    signs.asked = true;
    signs.rasMoves = sign == 0;
    signs.pin39Low = sign == 1;
    signs.romDrives = sign == 2;
    signs.keyboardDrives = sign == 3;
    signs.timerAnswers = sign == 4;
    TEST_ASSERT_FALSE(Target::worthAskingMemory(signs));
  }
  // Nor on the outward connector, where nothing is asked at all.
  signs = nothingHeard();
  signs.asked = true;
  signs.rdMoves = true;
  TEST_ASSERT_FALSE(Target::worthAskingMemory(signs));
}

void test_memory_only_an_interface_has_is_an_interface_alone_and_waits_for_a_yes() {
  Signs signs = nothingHeard();
  signs.asked = true;
  const Memory interfaceOnly = {true, true, false};
  TEST_ASSERT_EQUAL((int)Kind::EI_ALONE, (int)Target::propose(signs, interfaceOnly));
  TEST_ASSERT_TRUE(Target::needsConfirmation(Target::propose(signs, interfaceOnly)));
  const Memory silent = {true, false, false};
  TEST_ASSERT_EQUAL((int)Kind::NOTHING, (int)Target::propose(signs, silent));
}

void test_memory_where_a_main_board_has_it_is_a_model_i() {
  // One sign of a Model I gives a Model I, and this is one: an Expansion
  // Interface has nothing at 4000. No interface is claimed with it - there
  // are main boards with 48K on them.
  Signs signs = nothingHeard();
  signs.asked = true;
  const Memory both = {true, true, true};
  TEST_ASSERT_EQUAL((int)Kind::MODEL_I, (int)Target::propose(signs, both));
}

void test_memory_changes_nothing_that_the_signs_have_said() {
  const Memory answers[] = {{true, true, false}, {true, true, true}, {true, false, false}};
  for (uint8_t sign = 0; sign < 6; sign++) {
    Signs signs = nothingHeard();
    signs.asked = true;
    signs.rasMoves = sign == 0;
    signs.pin39Low = sign == 1;
    signs.romDrives = sign == 2;
    signs.keyboardDrives = sign == 3;
    signs.timerAnswers = sign == 4;
    signs.rdMoves = sign == 5;
    for (uint8_t i = 0; i < 3; i++) {
      TEST_ASSERT_EQUAL((int)Target::classify(signs), (int)Target::propose(signs, answers[i]));
    }
  }
  // And memory that was not asked says nothing, whatever is in it.
  Signs signs = nothingHeard();
  signs.asked = true;
  const Memory notAsked = {false, true, false};
  TEST_ASSERT_EQUAL((int)Kind::NOTHING, (int)Target::propose(signs, notAsked));
}

// Memory above 16K is judged by a board-alone table where the target is a
// Model I or not set (LedgerTables.h takes that for one): there it is said.
// Not with an interface in the target, whose table knows its memory, and
// not at 16K or less, which a main board alone has.
void test_memory_above_16k_is_said_where_the_table_is_a_board_alone() {
  TEST_ASSERT_TRUE(Target::boardAloneAbove16K(Kind::MODEL_I, 48));
  TEST_ASSERT_TRUE(Target::boardAloneAbove16K(Kind::MODEL_I, 32));
  TEST_ASSERT_TRUE_MESSAGE(Target::boardAloneAbove16K(Kind::UNKNOWN, 48), "not set");
  TEST_ASSERT_TRUE_MESSAGE(Target::boardAloneAbove16K(Kind::MODEL_I, 17),
                           "a size that is not standard, above 16K");
  TEST_ASSERT_FALSE(Target::boardAloneAbove16K(Kind::MODEL_I, 16));
  TEST_ASSERT_FALSE(Target::boardAloneAbove16K(Kind::MODEL_I, 4));
  TEST_ASSERT_FALSE_MESSAGE(Target::boardAloneAbove16K(Kind::MODEL_I, 0), "nothing answered");
  TEST_ASSERT_FALSE(Target::boardAloneAbove16K(Kind::MODEL_I_WITH_EI, 48));
  TEST_ASSERT_FALSE(Target::boardAloneAbove16K(Kind::EI_ALONE, 48));
  TEST_ASSERT_FALSE(Target::boardAloneAbove16K(Kind::NOTHING, 48));
  TEST_ASSERT_FALSE(Target::boardAloneAbove16K(Kind::PASS_THROUGH, 48));
}

// ---------------------------------------------------------------------------
// TargetMemory.h: asking, on the board models
// ---------------------------------------------------------------------------

void test_an_interface_whose_clock_is_dead_is_known_by_its_memory() {
  BoardSim::EiMachine machine;
  machine.board.removePart(checkedEiPart(machine, "Z19"));
  machine.bus.writeMemory(0x8000, 0x12);
  machine.bus.writeMemory(0x8001, 0x34);
  WritingBus bus(machine.board, machine.bus, machine.eiClock);
  Memory memory;
  const Kind proposed = proposalOn(bus, nothingHeard(), memory);
  TEST_ASSERT_TRUE(memory.asked && memory.high);
  TEST_ASSERT_FALSE(memory.low);
  TEST_ASSERT_EQUAL((int)Kind::EI_ALONE, (int)proposed);
  // 8000 answered, so C000 was left alone; then 4000, where nothing is.
  // Two cells each, written and put back.
  TEST_ASSERT_EQUAL_UINT16(8, bus.writes);
  TEST_ASSERT_EQUAL_UINT16(0, bus.elsewhere);
  TEST_ASSERT_EQUAL_HEX8(0x12, machine.bus.readMemory(0x8000));
  TEST_ASSERT_EQUAL_HEX8(0x34, machine.bus.readMemory(0x8001));
  TEST_ASSERT_EQUAL_UINT32(0, machine.board.contentions());
}

void test_an_interface_whose_status_buffer_is_dead_is_known_by_its_memory() {
  // The channel that puts the clock's bit on D7: the bit follows the
  // pull-ups, and the clock is not seen.
  BoardSim::EiMachine machine;
  machine.board.faultPin(checkedEiPart(machine, "Z49"), 11, BoardSim::PinFault::OPEN);
  WritingBus bus(machine.board, machine.bus, machine.eiClock);
  Memory memory;
  TEST_ASSERT_EQUAL((int)Kind::EI_ALONE, (int)proposalOn(bus, nothingHeard(), memory));
  TEST_ASSERT_TRUE(memory.high);
}

void test_memory_in_the_second_bank_alone_is_a_sign_as_well() {
  // The bank at 8000 is empty: four of its eight chips out is enough for
  // nothing to answer there.
  BoardSim::EiMachine machine;
  machine.board.removePart(checkedEiPart(machine, "Z19"));
  static const char* const lower[] = {"Z9", "Z10", "Z11", "Z12", "Z13", "Z14", "Z15", "Z16"};
  for (uint8_t i = 0; i < 8; i++) {
    machine.board.removePart(checkedEiPart(machine, lower[i]));
  }
  WritingBus bus(machine.board, machine.bus, machine.eiClock);
  Memory memory;
  TEST_ASSERT_EQUAL((int)Kind::EI_ALONE, (int)proposalOn(bus, nothingHeard(), memory));
  TEST_ASSERT_EQUAL_UINT16(12, bus.writes);  // 8000, C000, 4000
  TEST_ASSERT_EQUAL_UINT16(0, bus.elsewhere);
}

void test_an_interface_without_memory_and_without_a_clock_is_nothing() {
  BoardSim::EiMachine machine;
  machine.board.removePart(checkedEiPart(machine, "Z19"));
  char ref[4];
  for (uint8_t chip = 1; chip <= 16; chip++) {
    snprintf(ref, sizeof(ref), "Z%u", (unsigned)chip);
    machine.board.removePart(checkedEiPart(machine, ref));
  }
  WritingBus bus(machine.board, machine.bus, machine.eiClock);
  Memory memory;
  TEST_ASSERT_EQUAL((int)Kind::NOTHING, (int)proposalOn(bus, nothingHeard(), memory));
  TEST_ASSERT_TRUE(memory.asked);
  TEST_ASSERT_FALSE(memory.high);
  TEST_ASSERT_EQUAL_UINT16(8, bus.writes);  // 8000 and C000; 4000 is not asked
}

void test_an_interface_that_shows_its_clock_is_not_written_to() {
  BoardSim::EiMachine machine;
  WritingBus bus(machine.board, machine.bus, machine.eiClock);
  Memory memory;
  TEST_ASSERT_EQUAL((int)Kind::EI_ALONE, (int)proposalOn(bus, nothingHeard(), memory));
  TEST_ASSERT_FALSE(memory.asked);
  TEST_ASSERT_EQUAL_UINT16(0, bus.writes);
}

void test_no_model_i_is_written_to() {
  // Whatever answers of it: its ROM, its keyboard, or only its ground on
  // pin 39 when the decoder is out.
  const BoardSim::Revision revisions[] = {BoardSim::Revision::A, BoardSim::Revision::D,
                                          BoardSim::Revision::E, BoardSim::Revision::G};
  for (uint8_t i = 0; i < 4; i++) {
    BoardSim::ModelIMachine machine(revisions[i]);
    Signs signs = nothingHeard();
    signs.pin39Low = pin39Low(machine.board, machine.main, "J4");
    WritingBus bus(machine.board, machine.bus, -1);
    Memory memory;
    TEST_ASSERT_EQUAL((int)Kind::MODEL_I, (int)proposalOn(bus, signs, memory));
    TEST_ASSERT_EQUAL_UINT16(0, bus.writes);
  }
  {
    BoardSim::RevGWithEiMachine machine;
    Signs signs = nothingHeard();
    signs.pin39Low = pin39Low(machine.board, machine.main, "J4");
    WritingBus bus(machine.board, machine.bus, machine.eiClock);
    Memory memory;
    TEST_ASSERT_EQUAL((int)Kind::MODEL_I_WITH_EI, (int)proposalOn(bus, signs, memory));
    TEST_ASSERT_EQUAL_UINT16(0, bus.writes);
  }
  {
    BoardSim::RevGMachine machine;
    machine.board.removePart(checkedPart(machine, "Z21"));
    Signs signs = nothingHeard();
    signs.pin39Low = pin39Low(machine.board, machine.main, "J4");
    WritingBus bus(machine.board, machine.bus, -1);
    Memory memory;
    TEST_ASSERT_EQUAL((int)Kind::MODEL_I, (int)proposalOn(bus, signs, memory));
    TEST_ASSERT_EQUAL_UINT16(0, bus.writes);
  }
}

void test_a_main_board_that_only_its_memory_shows_is_a_model_i() {
  // An older board - no ground on pin 39 - with one input of its address
  // decoder held high: no ROM, no keyboard port. Its memory at 4000 still
  // answers, and with an interface on its connector so does memory at 8000.
  // That is not an interface alone.
  BoardSim::ModelIMachine machine(BoardSim::Revision::D, true, true);
  machine.board.faultPin(checkedPart(machine, "Z21"), 14, BoardSim::PinFault::STUCK_HIGH);
  machine.board.removePart(checkedEiPart(machine, "Z19"));
  Signs signs = nothingHeard();
  signs.pin39Low = pin39Low(machine.board, machine.main, "J4");
  machine.bus.writeMemory(0x4000, 0x56);
  machine.bus.writeMemory(0x4001, 0x78);
  WritingBus bus(machine.board, machine.bus, machine.eiClock);
  Memory memory;
  const Kind proposed = proposalAsking(bus, signs, memory);
  TEST_ASSERT_FALSE(signs.pin39Low);
  TEST_ASSERT_FALSE(signs.romDrives || signs.keyboardDrives);
  TEST_ASSERT_TRUE(memory.asked && memory.high && memory.low);
  TEST_ASSERT_EQUAL((int)Kind::MODEL_I, (int)proposed);
  TEST_ASSERT_EQUAL_HEX8(0x56, machine.bus.readMemory(0x4000));
  TEST_ASSERT_EQUAL_HEX8(0x78, machine.bus.readMemory(0x4001));
}

void test_what_the_memory_cannot_tell() {
  // The same board with its whole decoder out: its memory at 4000 is silent
  // too. If its Z80 does not run either - RAS* still - and the interface
  // behind it has no clock, all that answers is the interface's memory, and
  // the proposal is an interface alone. It waits for a yes, and the operator
  // sees where the cable goes.
  BoardSim::ModelIMachine machine(BoardSim::Revision::D, true, true);
  machine.board.removePart(checkedPart(machine, "Z21"));
  machine.board.removePart(checkedEiPart(machine, "Z19"));
  WritingBus bus(machine.board, machine.bus, machine.eiClock);
  Memory memory;
  const Kind proposed = proposalOn(bus, nothingHeard(), memory);
  TEST_ASSERT_TRUE(memory.high);
  TEST_ASSERT_FALSE(memory.low);
  TEST_ASSERT_EQUAL((int)Kind::EI_ALONE, (int)proposed);
  TEST_ASSERT_TRUE(Target::needsConfirmation(proposed));
}

namespace {

// The bare cable, with the harness holding its bus (BareCable.h).
typedef BoardSim::BareCableMachine BareCable;

}  // namespace

void test_the_bare_cable_is_asked_and_stays_nothing() {
  // What is written there goes into nothing: a bus that nobody drives gives
  // the last byte back for both cells, and that is not memory.
  BareCable bare(false);
  WritingBus bus(bare.board, bare.bus, -1);
  Memory memory;
  TEST_ASSERT_EQUAL((int)Kind::NOTHING, (int)proposalOn(bus, nothingHeard(), memory));
  TEST_ASSERT_TRUE(memory.asked);
  TEST_ASSERT_FALSE(memory.high || memory.low);
  TEST_ASSERT_EQUAL_UINT16(8, bus.writes);
  TEST_ASSERT_EQUAL_UINT16(0, bus.elsewhere);
}

void test_a_cable_with_a_data_line_held_is_not_written_to() {
  // Nothing answers, and something holds D3: whatever it is, it is not
  // something to drive against.
  for (uint8_t level = 0; level < 2; level++) {
    BareCable bare(false);
    bare.board.stickNet(bare.board.connectorNet(bare.cable, "J1", BoardSim::SimBus::pinOfData(3)),
                        level == 0 ? BoardSim::L0 : BoardSim::L1);
    WritingBus bus(bare.board, bare.bus, -1);
    Memory memory;
    TEST_ASSERT_EQUAL((int)Kind::NOTHING, (int)proposalOn(bus, nothingHeard(), memory));
    TEST_ASSERT_FALSE(memory.asked);
    TEST_ASSERT_EQUAL_UINT16(0, bus.writes);
  }
}

void test_where_an_open_wire_reads_high_nothing_is_written() {
  // That cable looks like a main board without ROMs (above): a Model I,
  // and no Model I is written to.
  BareCable bare(true);
  WritingBus bus(bare.board, bare.bus, -1);
  Memory memory;
  TEST_ASSERT_EQUAL((int)Kind::MODEL_I, (int)proposalOn(bus, nothingHeard(), memory));
  TEST_ASSERT_EQUAL_UINT16(0, bus.writes);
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
  RUN_TEST(test_an_interface_whose_clock_is_dead_gives_no_sign_to_the_reading);
  RUN_TEST(test_on_the_outward_connector_the_interface_drives_what_the_harness_would);
  RUN_TEST(test_asking_writes_nothing);
  RUN_TEST(test_memory_is_asked_only_where_the_reading_has_come_to_nothing);
  RUN_TEST(test_memory_only_an_interface_has_is_an_interface_alone_and_waits_for_a_yes);
  RUN_TEST(test_memory_where_a_main_board_has_it_is_a_model_i);
  RUN_TEST(test_memory_changes_nothing_that_the_signs_have_said);
  RUN_TEST(test_memory_above_16k_is_said_where_the_table_is_a_board_alone);
  RUN_TEST(test_an_interface_whose_clock_is_dead_is_known_by_its_memory);
  RUN_TEST(test_an_interface_whose_status_buffer_is_dead_is_known_by_its_memory);
  RUN_TEST(test_memory_in_the_second_bank_alone_is_a_sign_as_well);
  RUN_TEST(test_an_interface_without_memory_and_without_a_clock_is_nothing);
  RUN_TEST(test_an_interface_that_shows_its_clock_is_not_written_to);
  RUN_TEST(test_no_model_i_is_written_to);
  RUN_TEST(test_a_main_board_that_only_its_memory_shows_is_a_model_i);
  RUN_TEST(test_what_the_memory_cannot_tell);
  RUN_TEST(test_the_bare_cable_is_asked_and_stays_nothing);
  RUN_TEST(test_a_cable_with_a_data_line_held_is_not_written_to);
  RUN_TEST(test_where_an_open_wire_reads_high_nothing_is_written);
  return UNITY_END();
}
